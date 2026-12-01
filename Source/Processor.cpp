#include "Processor.h"
#include "Editor.h"

namespace takeform
{
Processor::Processor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "TakeformVocal", makeLayout())
{
    for (size_t i = 0; i < controls.size(); ++i)
        parameters[i] = state.getRawParameterValue(controls[i].id);
    for (const auto i : { key, scale, speed }) state.addParameterListener(controls[i].id, this);
    setCurrentProgram(0);
}

Processor::~Processor()
{
    for (const auto i : { key, scale, speed }) state.removeParameterListener(controls[i].id, this);
    cancelPendingUpdate();
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto outputSet = layout.getMainOutputChannelSet();
    return (outputSet == juce::AudioChannelSet::mono() || outputSet == juce::AudioChannelSet::stereo())
           && layout.getMainInputChannelSet() == outputSet;
}

void Processor::prepareToPlay(double sampleRate, int block)
{
    const auto v = getValues();
    processingRate = sampleRate;
    chain.prepare(sampleRate, v);
    rack.prepare(sampleRate, block, getMainBusNumOutputChannels());
    dryWork.setSize(2, std::max(1, block));
    for (auto& line : dryDelay) line.prepare(chain.latency() + Rack::maxSlotLatency * static_cast<int>(Rack::count) + 8);
    const float values[] { juce::Decibels::decibelsToGain(v[input]), juce::Decibels::decibelsToGain(v[output]),
                           v[mix] * .01f, v[bypass] > .5f ? 0.0f : 1.0f };
    for (size_t i = 0; i < trims.size(); ++i)
    {
        trims[i].reset(sampleRate, .02);
        trims[i].setCurrentAndTargetValue(values[i]);
    }
    limitGain = 1;
    limitRelease = static_cast<float>(std::exp(-1000.0 / (sampleRate * 85)));
    refreshLatency();
}

void Processor::releaseResources() { rack.release(); }

void Processor::reset()
{
    chain.reset();
    rack.reset();
    for (auto& line : dryDelay) line.reset();
    limitGain = 1;
}

Values Processor::getValues() const
{
    Values result {};
    for (size_t i = 0; i < parameters.size(); ++i)
        result[i] = parameters[i]->load(std::memory_order_relaxed);
    for (size_t i = tuneEnabled; i < parameters.size(); ++i)
        result[i] = result[i] >= .5f ? 1.0f : 0.0f;
    return result;
}

void Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) { process(audio, false); }
void Processor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) { process(audio, true); }

void Processor::process(juce::AudioBuffer<float>& audio, bool forceDry)
{
    juce::ScopedNoDenormals guard;
    auto bpm = 120.0;
    if (const auto* host = getPlayHead())
        if (auto position = host->getPosition())
            if (auto tempo = position->getBpm(); tempo && std::isfinite(*tempo))
                bpm = *tempo;

    const auto capacity = dryWork.getNumSamples();
    if (capacity == 0 || audio.getNumChannels() < 1 || audio.getNumChannels() > 2) return;
    MeterValues meters;
    const auto values = getValues();
    for (int offset = 0; offset < audio.getNumSamples(); offset += capacity)
    {
        const auto size = std::min(capacity, audio.getNumSamples() - offset);
        juce::AudioBuffer<float> section(audio.getArrayOfWritePointers(), audio.getNumChannels(), offset, size);
        const auto result = processSection(section, values, bpm, forceDry);
        meters.inputPeak = std::max(meters.inputPeak, result.inputPeak);
        meters.outputPeak = std::max(meters.outputPeak, result.outputPeak);
        meters.reduction = std::max(meters.reduction, result.reduction);
        meters.detectedNote = result.detectedNote;
    }
    const auto decay = static_cast<float>(std::exp(-audio.getNumSamples() / (processingRate * .30)));
    const auto publish = [decay] (std::atomic<float>& meter, float next)
    {
        meter.store(std::max(next, decay * meter.load(std::memory_order_relaxed)), std::memory_order_relaxed);
    };
    publish(inMeter, meters.inputPeak);
    publish(outMeter, meters.outputPeak);
    publish(gainMeter, meters.reduction);
    noteMeter.store(meters.detectedNote, std::memory_order_relaxed);
}

MeterValues Processor::processSection(juce::AudioBuffer<float>& audio, Values values, double bpm, bool forceDry)
{
    const juce::ScopedTryLock rackGuard(rack.lock);
    const auto rackAvailable = rackGuard.isLocked();
    const auto rackLatency = rackAvailable ? rack.latency() : measuredLatency.load(std::memory_order_relaxed) - chain.latency();
    const auto latency = chain.latency() + juce::jmax(0, rackLatency);
    if (latency != measuredLatency.exchange(latency, std::memory_order_relaxed))
        triggerAsyncUpdate();
    const auto channels = audio.getNumChannels();
    const auto samples = audio.getNumSamples();
    const auto* wet = audio.getArrayOfWritePointers();
    const auto* dry = dryWork.getArrayOfWritePointers();
    trims[0].setTargetValue(juce::Decibels::decibelsToGain(values[input]));
    trims[1].setTargetValue(juce::Decibels::decibelsToGain(values[output]));
    trims[2].setTargetValue(values[mix] * .01f);
    trims[3].setTargetValue(forceDry || values[bypass] > .5f ? 0.0f : 1.0f);
    MeterValues meters;
    for (int n = 0; n < samples; ++n)
    {
        const auto gain = trims[0].getNextValue();
        for (int c = 0; c < channels; ++c)
        {
            auto& delay = dryDelay[static_cast<size_t>(c)];
            const auto original = wet[c][n];
            dry[c][n] = delay.read(static_cast<float>(latency));
            delay.write(original);
            wet[c][n] = original * gain;
            meters.inputPeak = std::max(meters.inputPeak, std::abs(wet[c][n]));
        }
    }
    if (rackAvailable)
    {
        rack.process(audio, getPlayHead(), true, values);
        const auto internal = values[tuneEnabled] > .5f;
        const auto shifted = internal ? values[shift] : 0.0f;
        auto native = values;
        native[tune] = internal && !rack.tunerActive(values) ? values[tune] : 0.0f;
        native[shift] = shifted;
        const auto measured = chain.process(audio, native, bpm);
        meters.reduction = measured.reduction;
        meters.detectedNote = measured.detectedNote;
        rack.process(audio, getPlayHead(), false, values);
    }
    else
    {
        for (int c = 0; c < channels; ++c)
            std::copy_n(dry[c], samples, wet[c]);
    }

    const auto limit = juce::Decibels::decibelsToGain(values[ceiling]);
    const auto limiter = values[limitEnabled] > .5f;
    const auto fixedInput = juce::Decibels::decibelsToGain(values[input]);
    for (int n = 0; n < samples; ++n)
    {
        const auto blend = trims[2].getNextValue();
        const auto gain = trims[1].getNextValue();
        const auto listen = trims[3].getNextValue();
        float peak = 0;
        for (int c = 0; c < channels; ++c)
        {
            const auto x = wet[c][n];
            wet[c][n] = gain * (blend * (std::isfinite(x) ? x : 0.0f) + (1.0f - blend) * fixedInput * dry[c][n]);
            peak = std::max(peak, std::abs(wet[c][n]));
        }
        const auto need = limiter && peak > limit ? limit / peak : 1.0f;
        limitGain = need < limitGain ? need : need + limitRelease * (limitGain - need);
        for (int c = 0; c < channels; ++c)
        {
            auto& x = wet[c][n];
            const auto clean = dry[c][n];
            x = rackAvailable ? clean + listen * (x * limitGain - clean) : clean;
            meters.outputPeak = std::max(meters.outputPeak, std::abs(x));
        }
    }
    return meters;
}

juce::AudioProcessorParameter* Processor::getBypassParameter() const { return state.getParameter(controls[bypass].id); }

void Processor::applyValues(const Values& values)
{
    for (size_t i = highPass; i < controlCount; ++i)
    {
        if (i == bypass) continue;
        auto* parameter = state.getParameter(controls[i].id);
        const auto normalised = parameter->convertTo0to1(values[i]);
        if (juce::approximatelyEqual(parameter->getValue(), normalised))
            continue;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(normalised);
        parameter->endChangeGesture();
    }
}

void Processor::setCurrentProgram(int index)
{
    if (!juce::isPositiveAndBelow(index, getNumPrograms()))
        return;
    presetIndex.store(index, std::memory_order_relaxed);
    const auto& preset = presets[static_cast<size_t>(index)];
    state.state.setProperty("preset", index, nullptr);
    state.state.setProperty("title", preset.name, nullptr);
    state.state.setProperty("detail", preset.description, nullptr);
    applyValues(preset.values);
}

const juce::String Processor::getProgramName(int index)
{
    return juce::isPositiveAndBelow(index, getNumPrograms()) ? presets[static_cast<size_t>(index)].name : "";
}

MeterValues Processor::getMeters() const
{
    return { inMeter.load(std::memory_order_relaxed), outMeter.load(std::memory_order_relaxed),
             gainMeter.load(std::memory_order_relaxed), noteMeter.load(std::memory_order_relaxed) };
}

juce::String Processor::getPresetName() { return state.state.getProperty("title", presets[0].name).toString(); }
juce::String Processor::getPresetDetail() { return state.state.getProperty("detail", presets[0].description).toString(); }

bool Processor::applyDirection(const juce::String& text)
{
    auto interpretation = interpretDirection(text);
    if (!interpretation)
        return false;
    const auto& direction = *interpretation;
    presetIndex.store(direction.preset, std::memory_order_relaxed);
    state.state.setProperty("preset", direction.preset, nullptr);
    state.state.setProperty("title", direction.title, nullptr);
    state.state.setProperty("detail", direction.description.substring(0, 100), nullptr);
    applyValues(direction.values);
    return true;
}

void Processor::getStateInformation(juce::MemoryBlock& data)
{
    auto combined = state.copyState();
    juce::ValueTree storedRack;
    {
        const juce::ScopedLock guard(requestLock);
        storedRack = pendingRack.createCopy();
    }
    if (!storedRack.isValid()) storedRack = rack.snapshot();
    if (storedRack.getNumChildren() > 0) combined.appendChild(storedRack, nullptr);
    if (auto xml = combined.createXml())
        copyXmlToBinary(*xml, data);
}

bool Processor::restore(const void* data, int size, const juce::String& overrideName)
{
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(state.state.getType().toString()))
        return false;

    auto restored = juce::ValueTree::fromXml(*xml);
    const auto index = juce::jlimit(0, getNumPrograms() - 1, static_cast<int>(restored.getProperty("preset", 0)));
    const auto& preset = presets[static_cast<size_t>(index)];
    const auto title = restored.getProperty("title", preset.name).toString().substring(0, 52);
    const auto detail = restored.getProperty("detail", preset.description).toString().substring(0, 100);
    juce::ValueTree sanitised(state.state.getType());
    sanitised.setProperty("preset", index, nullptr);
    sanitised.setProperty("title", overrideName.isNotEmpty() ? overrideName.substring(0, 52) : title, nullptr);
    sanitised.setProperty("detail", overrideName.isNotEmpty() ? "Saved vocal chain" : detail, nullptr);
    bool foundParameter = false;
    for (const auto& spec : controls)
    {
        auto node = restored.getChildWithProperty("id", spec.id);
        auto value = spec.initial;
        if (node.hasType("PARAM") && node.hasProperty("value"))
        {
            foundParameter = true;
            value = static_cast<float>(node.getProperty("value"));
            if (!std::isfinite(value))
                value = spec.initial;
        }
        auto* parameter = state.getParameter(spec.id);
        value = parameter->convertFrom0to1(parameter->convertTo0to1(juce::jlimit(spec.min, spec.max, value)));
        sanitised.appendChild(juce::ValueTree("PARAM", { { "id", spec.id }, { "value", value } }), nullptr);
    }
    if (!foundParameter)
        return false;
    state.replaceState(sanitised);
    presetIndex.store(index, std::memory_order_relaxed);
    const auto savedRack = restored.getChildWithName("RACK");
    {
        const juce::ScopedLock guard(requestLock);
        pendingRack = savedRack.isValid() ? savedRack.createCopy() : juce::ValueTree("RACK");
    }
    triggerAsyncUpdate();
    return true;
}

void Processor::setStateInformation(const void* data, int size) { restore(data, size); }

juce::Result Processor::savePreset(const juce::File& file)
{
    juce::MemoryBlock bytes;
    getStateInformation(bytes);
    return bytes.getSize() > 0 && file.replaceWithData(bytes.getData(), bytes.getSize())
        ? juce::Result::ok() : juce::Result::fail("Could not write the preset.");
}

juce::Result Processor::loadPreset(const juce::File& file)
{
    juce::MemoryBlock bytes;
    if (file.getSize() < 8 || file.getSize() > 16 * 1024 * 1024 || !file.loadFileAsData(bytes)
        || !restore(bytes.getData(), static_cast<int>(bytes.getSize()), file.getFileNameWithoutExtension()))
        return juce::Result::fail("Choose a valid Takeform preset.");
    return juce::Result::ok();
}

juce::Result Processor::loadRackPlugin(size_t i, const juce::File& file)
{
    auto result = rack.load(i, file, getValues());
    if (result.wasOk())
    {
        if (i == Rack::tuner)
        {
            if (parameters[tune]->load() <= 0)
                state.getParameter(controls[tune].id)->setValueNotifyingHost(1.0f);
            state.getParameter(controls[tuneEnabled].id)->setValueNotifyingHost(1.0f);
        }
        refreshLatency();
        const juce::ScopedLock guard(requestLock);
        rackMessage.clear();
    }
    return result;
}

void Processor::removeRackPlugin(size_t i)
{
    rack.remove(i);
    refreshLatency();
}

juce::String Processor::rackStatus() const
{
    const juce::ScopedLock guard(requestLock);
    return rackMessage;
}

void Processor::parameterChanged(const juce::String&, float)
{
    tunerNeedsSync.store(true, std::memory_order_relaxed);
    triggerAsyncUpdate();
}

void Processor::handleAsyncUpdate()
{
    juce::ValueTree request;
    {
        const juce::ScopedLock guard(requestLock);
        std::swap(request, pendingRack);
    }
    if (request.isValid())
    {
        const auto missing = rack.restore(request);
        const juce::ScopedLock guard(requestLock);
        rackMessage = missing.isEmpty() ? "" : "Missing VST3: " + missing;
    }
    if (tunerNeedsSync.exchange(false, std::memory_order_relaxed) && !request.isValid())
        rack.updateTuner(getValues());
    refreshLatency();
}

void Processor::refreshLatency()
{
    int latency = 0;
    {
        const juce::ScopedLock guard(rack.lock);
        latency = chain.latency() + rack.latency();
    }
    measuredLatency.store(latency, std::memory_order_relaxed);
    if (getLatencySamples() != latency) setLatencySamples(latency);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new takeform::Processor(); }
