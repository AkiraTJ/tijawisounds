#include "../Source/Processor.h"
#include <complex>
#include <iostream>
#include <stdexcept>

namespace
{
constexpr double rate = 48000;
constexpr int blockSize = 256;
constexpr auto tau = juce::MathConstants<double>::twoPi;
using namespace takeform;

void require(bool passed, const char* message)
{
    if (!passed)
        throw std::runtime_error(message);
    std::cout << "PASS: " << message << std::endl;
}

float get(const Processor& processor, Control control)
{
    return processor.state.getRawParameterValue(controls[control].id)->load();
}

void set(Processor& processor, Control control, float value)
{
    auto* parameter = processor.state.getParameter(controls[control].id);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

bool close(float a, float b, float tolerance = .001f) { return std::abs(a - b) <= tolerance; }

struct SignalCheck
{
    float peak = 0;
    double sourcePitch = 0, targetPitch = 0, width = 0;
    bool finite = true;
};

SignalCheck render(Processor& processor, int channels, double frequency, int blocks = 450)
{
    SignalCheck result;
    juce::AudioBuffer<float> audio(channels, blockSize);
    juce::MidiBuffer midi;
    std::complex<double> sourceMag {}, targetMag {};
    for (int block = 0; block < blocks; ++block)
    {
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto time = (block * blockSize + sample) / rate;
            const auto sine = static_cast<float>(.26 * std::sin(tau * frequency * time));
            for (int channel = 0; channel < channels; ++channel)
                audio.setSample(channel, sample, sine);
        }
        processor.processBlock(audio, midi);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto value = audio.getSample(0, sample);
            result.finite = result.finite && std::isfinite(value);
            result.peak = std::max(result.peak, std::abs(value));
            if (channels == 2)
                result.width += std::abs(value - audio.getSample(1, sample));
            if (block >= blocks * 2 / 3)
            {
                const auto time = (block * blockSize + sample) / rate;
                sourceMag += static_cast<double>(value) * std::polar(1.0, tau * frequency * time);
                targetMag += static_cast<double>(value) * std::polar(1.0, tau * 440.0 * time);
            }
        }
    }
    result.sourcePitch = std::abs(sourceMag);
    result.targetPitch = std::abs(targetMag);
    return result;
}
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI initialise;
    try
    {
        Processor first;
        require(first.getNumPrograms() == 80, "80 accessible presets with 64 artist chains");
        for (int i = artistStart; i < first.getNumPrograms(); ++i)
        {
            const auto& preset = presets[static_cast<size_t>(i)];
            const auto direction = interpretDirection(preset.name);
            if (preset.name.isEmpty() || !direction || direction->preset != i || preset.values[tune] <= 0)
                throw std::runtime_error("Artist is missing a prompt or tuning: " + preset.name.toStdString());
        }
        require(true, "all 64 artist names load their own tuned chains");
        const auto accented = interpretDirection("Beyonce in E minor");
        require(accented && accented->title == juce::String::fromUTF8("Beyoncé"),
                "artist prompts recognise unaccented spellings");
        require(first.applyDirection("give me the Yeat preset in C# minor") && first.getPresetName() == "Yeat"
                && close(get(first, tune), 100) && close(get(first, speed), 7)
                && close(get(first, gate), -52) && close(get(first, key), 1) && close(get(first, scale), 2),
                "Yeat prompt loads hard tuning, key, gate, and the rest of the artist chain");
        require(first.applyDirection("make me sound like Drake in Nokia") && first.getPresetName() == "Club Pocket"
                && close(get(first, echoMs), 91) && close(get(first, doubleMix), 18),
                "NOKIA prompt selects its original short-slap chain");
        require(!first.applyDirection("unrecognised instruction"), "unrecognised prompts preserve the current chain");
        juce::MemoryBlock saved;
        first.getStateInformation(saved);
        Processor restored;
        restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
        require(restored.getPresetName() == "Club Pocket" && close(get(restored, echoMs), 91),
                "project state restores preset name and DSP settings");
        if (argc > 1)
        {
            const juce::File folder(juce::String::fromUTF8(argv[1]));
            const auto file = folder.getChildFile("Singer A.takeform");
            require(first.savePreset(file).wasOk(), "user preset saves to disk");
            require(restored.loadPreset(file).wasOk() && restored.getPresetName() == "Singer A"
                    && close(get(restored, echoMs), 91), "user preset loads from disk");
            file.deleteFile();
            std::unique_ptr<juce::AudioProcessorEditor> editor(first.createEditor());
            for (auto* component : editor->getChildren())
                if (auto* field = dynamic_cast<juce::TextEditor*>(component);
                    field != nullptr && field->getTitle() == "Describe a vocal sound")
                {
                    field->setText("Yeat");
                    field->onReturnKey();
                }
            require(first.getPresetName() == "Yeat", "the visible prompt sends the Yeat request");
            const auto screenshot = editor->createComponentSnapshot(editor->getLocalBounds());
            const auto path = folder.getChildFile("takeform-preview.png");
            juce::FileOutputStream stream(path);
            require(stream.openedOk() && stream.setPosition(0) && stream.truncate().wasOk()
                    && juce::PNGImageFormat().writeImageToStream(screenshot, stream),
                    "native editor renders its controls");
            juce::StringArray lines;
            for (int i = artistStart; i < first.getNumPrograms(); ++i)
                lines.add("- **" + presets[static_cast<size_t>(i)].name + "** - " + presets[static_cast<size_t>(i)].hint);
            lines.sort(true);
            const auto catalog = juce::String::fromUTF8(
                "# tijawisounds artist presets\n\n"
                "The Windows VST3 includes 64 artist-inspired vocal chains. In the plugin, open Artists and use Browse all artists, or enter an artist name in Ask Tijawi. Each chain gives you editable tuning, tone, dynamics, and space settings.\n\n"
                "The roster combines artists from December 2026 streaming and chart coverage with the requested rap and melodic-vocal styles. The presets are original starting points for your voice.\n\n"
                "[Apple Music Replay 2026](https://www.apple.com/newsroom/2026/11/apple-music-replay-launches-redesigned-highlight-reel-and-all-time-view/) · "
                "[Billboard Global 200](https://ca.billboard.com/charts/billboard-global-200) · "
                "[December 1 Spotify listener snapshot](https://spotifystats.com/top-artists)\n\n");
            require(folder.getChildFile("tijawisounds-artist-presets.md").replaceWithText(catalog + lines.joinIntoString("\n") + "\n"),
                    "writes the full release artist roster");
        }

        first.applyDirection("wide hook in A minor");
        require(close(get(first, key), 9) && close(get(first, scale), 2) && get(first, doubleMix) >= 50,
                "typed style and musical key compose");
        first.prepareToPlay(rate, blockSize);
        auto stereo = render(first, 2, 431.0, 160);
        require(stereo.finite && stereo.peak > .01f && stereo.peak < 1.0f && stereo.width > 1.0,
                "stereo chain outputs stable levels and audible width");
        first.releaseResources();

        Processor mono;
        auto monoLayout = mono.getBusesLayout();
        monoLayout.inputBuses.set(0, juce::AudioChannelSet::mono());
        monoLayout.outputBuses.set(0, juce::AudioChannelSet::mono());
        require(mono.setBusesLayout(monoLayout), "mono input and output");
        mono.setCurrentProgram(14);
        set(mono, reverb, 0);
        set(mono, deEss, 0);
        mono.prepareToPlay(rate, blockSize);
        auto corrected = render(mono, 1, 431.0);
        std::cout << "Source magnitude " << corrected.sourcePitch << " and target " << corrected.targetPitch << std::endl;
        require(corrected.finite && corrected.targetPitch > corrected.sourcePitch * 2,
                "hard tune moves a 431 Hz test tone near 440 Hz");
        mono.releaseResources();

        set(mono, bypass, 1);
        mono.prepareToPlay(rate, blockSize);
        const auto latency = mono.getLatencySamples();
        require(latency == 1248, "processor reports its 26 ms lookback");
        juce::AudioBuffer<float> impulse(1, latency + 2);
        juce::MidiBuffer midi;
        impulse.clear();
        impulse.setSample(0, 0, .5f);
        mono.processBlock(impulse, midi);
        require(close(impulse.getSample(0, latency), .5f) && close(impulse.getSample(0, 0), 0),
                "dry comparison preserves and aligns the input");
        mono.releaseResources();

        if (argc > 3)
        {
            Processor external;
            external.setCurrentProgram(16);
            external.prepareToPlay(rate, blockSize);
            const juce::File tunerPath(juce::String::fromUTF8(argv[2]));
            const juce::File effectPath(juce::String::fromUTF8(argv[3]));
            const auto installed = Rack::installedEffects();
            require(installed.contains(tunerPath) && installed.contains(effectPath), "installed VST3s appear in discovery");
            const auto tuneResult = external.loadRackPlugin(Rack::tuner, tunerPath);
            if (tuneResult.failed()) std::cerr << tuneResult.getErrorMessage() << std::endl;
            require(tuneResult.wasOk() && external.rackInfo(Rack::tuner).loaded, "loads installed Antares tuner");
            const auto fxResult = external.loadRackPlugin(1, effectPath);
            if (fxResult.failed()) std::cerr << fxResult.getErrorMessage() << std::endl;
            require(fxResult.wasOk() && external.rackInfo(1).loaded, "loads a second installed VST3 beside the tuner");
            const auto processed = render(external, 2, 431.0, 220);
            require(processed.finite && processed.peak > .01f && processed.peak < 1.0f
                    && processed.targetPitch > processed.sourcePitch * 2,
                    "installed Auto-Tune and a second VST3 render audio with pitch correction");
            if (argc > 4)
            {
                const juce::File probePath(juce::String::fromUTF8(argv[4]));
                require(external.loadRackPlugin(2, probePath).wasOk(), "loads an additional installed VST3");
                render(external, 2, 431.0, 260);
                const auto silent = external.rackInfo(2).noOutput;
                std::cout << external.rackInfo(2).name << (silent ? " returned silence in this host test." : " rendered in this host test.") << std::endl;
                external.setRackEnabled(2, false);
                const auto bypassed = render(external, 2, 431.0, 220);
                require(bypassed.finite && bypassed.peak > .01f, "slot bypass allows the rest of the rack to pass signal");
            }
            juce::MemoryBlock complete;
            external.getStateInformation(complete);
            Processor withRack;
            withRack.prepareToPlay(rate, blockSize);
            withRack.setStateInformation(complete.getData(), static_cast<int>(complete.getSize()));
            bool retained = false;
            juce::MessageManager::callAsync([&]
            {
                retained = withRack.rackInfo(0).loaded && withRack.rackInfo(1).loaded && withRack.getPresetName() == "Yeat";
                juce::MessageManager::getInstance()->stopDispatchLoop();
            });
            juce::MessageManager::getInstance()->runDispatchLoop();
            require(retained, "the artist and external VST3 rack restore together");
            withRack.releaseResources();
            external.releaseResources();
        }
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL: " << error.what() << std::endl;
        return 1;
    }
}
