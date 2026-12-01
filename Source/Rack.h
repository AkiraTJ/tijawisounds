#pragma once

#include "Chain.h"

namespace takeform
{
class Rack
{
public:
    static constexpr size_t count = 10;
    static constexpr size_t beforeCount = 3;
    static constexpr size_t tuner = 0;
    static constexpr int maxSlotLatency = 65536;
    struct Info { juce::String name; bool enabled = true, loaded = false, noOutput = false; };

    Rack();
    ~Rack();
    static juce::Array<juce::File> installedEffects();
    juce::Result load(size_t, const juce::File&, const Values&);
    void remove(size_t);
    void setEnabled(size_t, bool);
    Info info(size_t) const;
    bool showEditor(size_t);
    void closeEditors();
    void updateTuner(const Values&);
    void prepare(double, int, int);
    void release();
    void reset();
    bool tunerActive(const Values&) const;
    int latency() const;
    double tailSeconds() const;
    void process(juce::AudioBuffer<float>&, juce::AudioPlayHead*, bool before, const Values&);
    juce::ValueTree snapshot();
    juce::String restore(const juce::ValueTree&);
    mutable juce::CriticalSection lock;

private:
    struct Slot;
    juce::Result configure(Slot&);
    juce::Result insert(size_t, const juce::PluginDescription&, const juce::MemoryBlock&, bool);
    std::array<std::unique_ptr<Slot>, count> slots;
    juce::AudioPluginFormatManager formats;
    juce::VST3PluginFormat* vst = nullptr;
    double rate = 48000;
    int blockSize = 512, channelCount = 2;
    bool prepared = false;
};
}
