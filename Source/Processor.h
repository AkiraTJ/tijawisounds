#pragma once

#include "Rack.h"

namespace takeform
{
class Processor final : public juce::AudioProcessor, private juce::AsyncUpdater,
                        private juce::AudioProcessorValueTreeState::Listener
{
public:
    Processor();
    ~Processor() override;
    const juce::String getName() const override { return "tijawisounds"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 28 + rack.tailSeconds(); }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported(const BusesLayout& layout) const override;
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void reset() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;

    int getNumPrograms() override { return static_cast<int>(presets.size()); }
    int getCurrentProgram() override { return presetIndex.load(std::memory_order_relaxed); }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    MeterValues getMeters() const;
    juce::String getPresetName();
    juce::String getPresetDetail();
    bool applyDirection(const juce::String&);
    juce::Result savePreset(const juce::File&);
    juce::Result loadPreset(const juce::File&);
    juce::Result loadRackPlugin(size_t, const juce::File&);
    void removeRackPlugin(size_t);
    void setRackEnabled(size_t i, bool enabled) { rack.setEnabled(i, enabled); }
    Rack::Info rackInfo(size_t i) const { return rack.info(i); }
    bool showRackEditor(size_t i) { return rack.showEditor(i); }
    void closeRackEditors() { rack.closeEditors(); }
    juce::String rackStatus() const;

private:
    void process(juce::AudioBuffer<float>&, bool);
    MeterValues processSection(juce::AudioBuffer<float>&, Values, double, bool);
    Values getValues() const;
    void applyValues(const Values&);
    bool restore(const void*, int, const juce::String& overrideName = {});
    void parameterChanged(const juce::String&, float) override;
    void handleAsyncUpdate() override;
    void refreshLatency();

    Chain chain;
    Rack rack;
    std::array<DelayLine, 2> dryDelay;
    juce::AudioBuffer<float> dryWork;
    std::array<juce::SmoothedValue<float>, 4> trims;
    float limitGain = 1, limitRelease = 0;
    double processingRate = 48000;
    std::atomic<int> measuredLatency { 0 };
    std::atomic<bool> tunerNeedsSync { false };
    mutable juce::CriticalSection requestLock;
    juce::ValueTree pendingRack;
    juce::String rackMessage;
    std::array<std::atomic<float>*, controlCount> parameters {};
    std::atomic<float> inMeter { 0 }, outMeter { 0 }, gainMeter { 0 }, noteMeter { -1 };
    std::atomic<int> presetIndex { 0 };
};
}
