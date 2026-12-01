#include "Rack.h"

namespace takeform
{
namespace
{
class PluginWindow final : public juce::DocumentWindow
{
public:
    PluginWindow(const juce::String& name, juce::AudioProcessorEditor* editor)
        : juce::DocumentWindow(name, juce::Colour(0xff21152b), closeButton)
    {
        setUsingNativeTitleBar(true);
        setResizable(editor->isResizable(), false);
        setContentOwned(editor, true);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }
    void closeButtonPressed() override { setVisible(false); }
};

juce::String normalised(juce::String value)
{
    return value.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789#");
}

bool setChoice(juce::AudioProcessorParameter& parameter, const juce::StringArray& candidates)
{
    const auto apply = [&] (float value)
    {
        if (!juce::approximatelyEqual(value, parameter.getValue()))
            parameter.setValueNotifyingHost(value);
        return true;
    };
    for (const auto& candidate : candidates)
    {
        const auto value = parameter.getValueForText(candidate);
        if (std::isfinite(value) && juce::isPositiveAndNotGreaterThan(value, 1.0f)
            && normalised(parameter.getText(value, 128)) == candidate)
            return apply(value);
    }
    const auto steps = parameter.getNumSteps();
    if (steps < 2 || steps > 256)
        return false;
    for (int i = 0; i < steps; ++i)
    {
        const auto value = static_cast<float>(i) / static_cast<float>(steps - 1);
        for (const auto& candidate : candidates)
            if (normalised(parameter.getText(value, 128)) == candidate)
                return apply(value);
    }
    return false;
}

void setRetune(juce::AudioProcessorParameter& parameter, float ms)
{
    const auto text = juce::String(ms, 0);
    const auto value = parameter.getValueForText(text);
    const auto shown = parameter.getText(value, 128).trim();
    if (shown.getCharPointer().isDigit() && std::abs(shown.getFloatValue() - ms) <= 1.1f
        && !juce::approximatelyEqual(value, parameter.getValue()))
        parameter.setValueNotifyingHost(value);
}

void discover(const juce::File& folder, juce::Array<juce::File>& list, int depth)
{
    if (!folder.isDirectory() || depth > 5) return;
    for (const auto& entry : juce::RangedDirectoryIterator(folder, false, "*",
             juce::File::findFilesAndDirectories | juce::File::ignoreHiddenFiles))
    {
        const auto file = entry.getFile();
        const auto stem = file.getFileNameWithoutExtension();
        if (file.hasFileExtension(".vst3"))
        {
            if (!stem.equalsIgnoreCase("tijawisounds") && !stem.equalsIgnoreCase("Takeform Vocal"))
                list.addIfNotAlreadyThere(file);
        }
        else if (file.isDirectory())
            discover(file, list, depth + 1);
    }
}
}

struct Rack::Slot
{
    juce::PluginDescription description;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::unique_ptr<PluginWindow> window;
    juce::MemoryBlock cachedState;
    std::array<DelayLine, 2> bypassDelay;
    bool enabled = true;
    bool ready = false;
    int silentSamples = 0;
};

Rack::Rack()
{
    auto format = std::make_unique<juce::VST3PluginFormat>();
    vst = format.get();
    formats.addFormat(std::move(format));
}

Rack::~Rack() = default;

juce::Array<juce::File> Rack::installedEffects()
{
    juce::VST3PluginFormat scanner;
    const auto paths = scanner.getDefaultLocationsToSearch();
    juce::Array<juce::File> found;
    for (int i = 0; i < paths.getNumPaths(); ++i)
        discover(paths[i], found, 0);
    struct Sort {
        static int compareElements(const juce::File& a, const juce::File& b)
        {
            return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension());
        }
    } sort;
    found.sort(sort);
    return found;
}

juce::Result Rack::configure(Slot& slot)
{
    if (slot.plugin == nullptr)
        return juce::Result::fail("VST3 could not be opened.");
    auto& plugin = *slot.plugin;
    slot.ready = false;
    if (plugin.getBusCount(true) < 1 || plugin.getBusCount(false) < 1 || plugin.getMainBusNumInputChannels() < 1)
        return juce::Result::fail("Choose an audio effect with an input and output.");
    auto layout = plugin.getBusesLayout();
    const auto set = juce::AudioChannelSet::canonicalChannelSet(channelCount);
    for (int i = 0; i < layout.inputBuses.size(); ++i)
        layout.inputBuses.set(i, i == 0 ? set : juce::AudioChannelSet::disabled());
    for (int i = 0; i < layout.outputBuses.size(); ++i)
        layout.outputBuses.set(i, i == 0 ? set : juce::AudioChannelSet::disabled());
    if (!plugin.setBusesLayout(layout))
        return juce::Result::fail("This VST3 does not support the current channel layout.");
    if (prepared)
    {
        plugin.setRateAndBufferSizeDetails(rate, blockSize);
        plugin.prepareToPlay(rate, blockSize);
        for (auto& line : slot.bypassDelay) line.prepare(maxSlotLatency + 8);
        slot.ready = true;
    }
    return juce::Result::ok();
}

juce::Result Rack::insert(size_t index, const juce::PluginDescription& description,
                         const juce::MemoryBlock& state, bool enabled)
{
    if (index >= count || description.isInstrument || description.name.equalsIgnoreCase("tijawisounds")
        || description.name.equalsIgnoreCase("Takeform Vocal"))
        return juce::Result::fail("Choose another VST3 audio effect.");
    auto next = std::make_unique<Slot>();
    next->description = description;
    next->enabled = enabled;
    if (state.getSize() > 0)
        next->cachedState = state;
    juce::String error;
    {
        const juce::ScopedLock guard(lock);
        next->plugin = formats.createPluginInstance(description, rate, blockSize, error);
        if (next->plugin == nullptr)
            return juce::Result::fail(error.isNotEmpty() ? error : "Could not open that VST3.");
        if (state.getSize() > 0)
            next->plugin->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        if (const auto result = configure(*next); result.failed())
            return result;
        std::swap(next, slots[index]);
    }
    if (next != nullptr)
    {
        next->window.reset();
        if (next->ready) next->plugin->releaseResources();
    }
    return juce::Result::ok();
}

juce::Result Rack::load(size_t index, const juce::File& bundle, const Values& values)
{
    const auto stem = bundle.getFileNameWithoutExtension();
    if (!bundle.hasFileExtension(".vst3") || !bundle.exists() || stem.equalsIgnoreCase("tijawisounds")
        || stem.equalsIgnoreCase("Takeform Vocal"))
        return juce::Result::fail("Choose the installed VST3 file or bundle for an audio effect.");
    juce::OwnedArray<juce::PluginDescription> types;
    vst->findAllTypesForFile(types, bundle.getFullPathName());
    for (const auto* description : types)
    {
        if (description->isInstrument) continue;
        const auto result = insert(index, *description, {}, true);
        if (result.wasOk() && index == tuner)
            updateTuner(values);
        return result;
    }
    return juce::Result::fail("That VST3 did not expose an audio effect.");
}

void Rack::remove(size_t index)
{
    std::unique_ptr<Slot> old;
    {
        const juce::ScopedLock guard(lock);
        old = std::move(slots[index]);
    }
    if (old != nullptr)
    {
        old->window.reset();
        if (old->ready) old->plugin->releaseResources();
    }
}

void Rack::setEnabled(size_t index, bool enabled)
{
    const juce::ScopedLock guard(lock);
    if (auto& slot = slots[index]; slot != nullptr)
    {
        slot->enabled = enabled;
        slot->silentSamples = 0;
    }
}

Rack::Info Rack::info(size_t index) const
{
    const juce::ScopedLock guard(lock);
    if (const auto& slot = slots[index]; slot != nullptr)
        return { slot->description.name, slot->enabled, slot->plugin != nullptr,
                 slot->silentSamples >= static_cast<int>(rate * .75) };
    return {};
}

bool Rack::showEditor(size_t index)
{
    const juce::ScopedLock guard(lock);
    if (auto& slot = slots[index]; slot != nullptr && slot->plugin != nullptr && slot->plugin->hasEditor())
    {
        if (slot->window == nullptr)
            if (auto* editor = slot->plugin->createEditorIfNeeded())
                slot->window = std::make_unique<PluginWindow>(slot->description.name, editor);
        if (slot->window != nullptr)
        {
            slot->window->setVisible(true);
            slot->window->toFront(true);
            return true;
        }
    }
    return false;
}

void Rack::closeEditors()
{
    const juce::ScopedLock guard(lock);
    for (auto& slot : slots)
        if (slot != nullptr) slot->window.reset();
}

void Rack::updateTuner(const Values& values)
{
    const juce::ScopedLock guard(lock);
    const auto& slot = slots[tuner];
    if (slot == nullptr || slot->plugin == nullptr
        || !normalised(slot->description.name).contains("autotune"))
        return;
    static const juce::StringArray enharmonic { "c", "db", "d", "eb", "e", "f", "gb", "g", "ab", "a", "bb", "b" };
    const auto root = juce::jlimit(0, 11, juce::roundToInt(values[key]));
    const auto mode = juce::roundToInt(values[scale]);
    for (auto* parameter : slot->plugin->getParameters())
    {
        const auto name = normalised(parameter->getName(128));
        if (name == "key")
            setChoice(*parameter, { normalised(keys[root]), enharmonic[root] });
        else if (name == "scale")
        {
            if (mode == 0) setChoice(*parameter, { "chromatic" });
            if (mode == 1) setChoice(*parameter, { "major" });
            if (mode == 2) setChoice(*parameter, { "minor", "naturalminor" });
            if (mode == 3) setChoice(*parameter, { "harmonicminor" });
        }
        else if (name == "retune" || name == "retunespeed")
            setRetune(*parameter, values[speed]);
    }
}

void Rack::prepare(double nextRate, int nextBlock, int channels)
{
    const juce::ScopedLock guard(lock);
    rate = nextRate;
    blockSize = std::max(1, nextBlock);
    channelCount = channels;
    prepared = true;
    for (auto& slot : slots)
    {
        if (slot == nullptr || slot->plugin == nullptr) continue;
        if (slot->ready) slot->plugin->releaseResources();
        configure(*slot);
    }
}

void Rack::release()
{
    const juce::ScopedLock guard(lock);
    prepared = false;
    for (auto& slot : slots)
    {
        if (slot == nullptr || !slot->ready) continue;
        slot->plugin->releaseResources();
        slot->ready = false;
    }
}

void Rack::reset()
{
    const juce::ScopedLock guard(lock);
    for (auto& slot : slots)
        if (slot != nullptr && slot->ready)
        {
            slot->plugin->reset();
            for (auto& line : slot->bypassDelay) line.reset();
        }
}

bool Rack::tunerActive(const Values& values) const
{
    const auto& slot = slots[tuner];
    return slot != nullptr && slot->ready && slot->enabled && values[tuneEnabled] > .5f && values[tune] > .0f;
}

int Rack::latency() const
{
    int total = 0;
    for (const auto& slot : slots)
        if (slot != nullptr && slot->ready)
            total += juce::jlimit(0, maxSlotLatency, slot->plugin->getLatencySamples());
    return total;
}

double Rack::tailSeconds() const
{
    const juce::ScopedLock guard(lock);
    double tail = 0;
    for (const auto& slot : slots)
        if (slot != nullptr && slot->ready && slot->enabled)
            tail += juce::jlimit(0.0, 100.0, slot->plugin->getTailLengthSeconds());
    return tail;
}

void Rack::process(juce::AudioBuffer<float>& audio, juce::AudioPlayHead* playHead, bool before, const Values& values)
{
    juce::MidiBuffer midi;
    for (auto i = before ? size_t { 0 } : beforeCount; i < (before ? beforeCount : count); ++i)
    {
        auto& slot = slots[i];
        if (slot == nullptr || !slot->ready) continue;
        auto& plugin = *slot->plugin;
        plugin.setPlayHead(playHead);
        const auto enabled = i == tuner ? tunerActive(values) : slot->enabled;
        const auto delay = juce::jlimit(0, maxSlotLatency, plugin.getLatencySamples());
        float peak = 0;
        for (int c = 0; c < audio.getNumChannels(); ++c)
        {
            auto& line = slot->bypassDelay[static_cast<size_t>(c)];
            auto* samples = audio.getWritePointer(c);
            for (int n = 0; n < audio.getNumSamples(); ++n)
            {
                const auto x = samples[n];
                peak = std::max(peak, std::abs(x));
                if (!enabled && delay > 0) samples[n] = line.read(static_cast<float>(delay));
                line.write(x);
            }
        }
        if (enabled)
        {
            plugin.processBlock(audio, midi);
            if (audio.getMagnitude(0, audio.getNumSamples()) > 1.0e-7f)
                slot->silentSamples = 0;
            else if (peak > .008f)
                slot->silentSamples = std::min(slot->silentSamples + audio.getNumSamples(), static_cast<int>(rate * 2));
        }
        else
            slot->silentSamples = 0;
        midi.clear();
    }
}

juce::ValueTree Rack::snapshot()
{
    const juce::ScopedLock guard(lock);
    juce::ValueTree tree("RACK");
    for (size_t i = 0; i < slots.size(); ++i)
    {
        const auto& slot = slots[i];
        if (slot == nullptr) continue;
        if (slot->plugin != nullptr)
            slot->plugin->getStateInformation(slot->cachedState);
        juce::ValueTree row("SLOT");
        row.setProperty("index", static_cast<int>(i), nullptr);
        row.setProperty("enabled", slot->enabled, nullptr);
        if (slot->cachedState.getSize() > 0)
            row.setProperty("state", slot->cachedState.toBase64Encoding(), nullptr);
        if (const auto xml = slot->description.createXml())
            row.appendChild(juce::ValueTree::fromXml(*xml), nullptr);
        tree.appendChild(row, nullptr);
    }
    return tree;
}

juce::String Rack::restore(const juce::ValueTree& tree)
{
    juce::StringArray missing;
    for (size_t i = 0; i < slots.size(); ++i) remove(i);
    for (const auto& row : tree)
    {
        const auto index = static_cast<int>(row.getProperty("index", -1));
        if (!row.hasType("SLOT") || !juce::isPositiveAndBelow(index, static_cast<int>(count))) continue;
        const auto xml = row.getChildWithName("PLUGIN").createXml();
        juce::PluginDescription description;
        if (xml == nullptr || !description.loadFromXml(*xml) || description.pluginFormatName != "VST3") continue;
        const juce::File bundle(description.fileOrIdentifier);
        juce::MemoryBlock state;
        const auto encoded = row.getProperty("state").toString();
        if (encoded.length() <= 12 * 1024 * 1024)
            state.fromBase64Encoding(encoded);
        const auto enabled = static_cast<bool>(row.getProperty("enabled", true));
        const auto i = static_cast<size_t>(index);
        if (bundle.hasFileExtension(".vst3") && bundle.exists())
            if (insert(i, description, state, enabled).wasOk())
                continue;
        auto placeholder = std::make_unique<Slot>();
        placeholder->description = description;
        placeholder->enabled = enabled;
        placeholder->cachedState = std::move(state);
        {
            const juce::ScopedLock guard(lock);
            slots[i] = std::move(placeholder);
        }
        missing.add(description.name);
    }
    return missing.joinIntoString(", ");
}
}
