#pragma once

#include "Presets.h"

namespace takeform
{
struct MeterValues
{
    float inputPeak = 0, outputPeak = 0, reduction = 0, detectedNote = -1;
};

class DelayLine
{
public:
    void prepare(int length);
    void reset();
    void write(float sample) noexcept;
    float read(float delay) const noexcept;

private:
    std::vector<float> buffer;
    int cursor = 0;
};

class Pitch
{
public:
    void prepare(double sampleRate);
    void reset();
    int latency() const noexcept { return delaySamples; }
    float note() const noexcept { return trackedNote; }
    void process(std::array<float, 2>& samples, int channels, const Values& values) noexcept;

private:
    void analyse() noexcept;
    float nearestNote(float note, int root, int mode) const noexcept;

    static constexpr int historySize = 1024;
    std::array<float, historySize> history {};
    std::array<float, 240> differences {};
    std::array<DelayLine, 2> lines;
    int historyCursor = 0, decimation = 1, decimationCursor = 0;
    int delaySamples = 0, available = 0, analysisClock = 0;
    double rate = 48000.0, analysisRate = 12000.0;
    float downsampleSum = 0, trackedNote = -1, correctionRatio = 1, phase = 0;
};

class Biquad
{
public:
    struct Coefficients { float b0, b1, b2, a1, a2; };
    enum Type { lowCut, peak, highShelf, highCut };
    static Coefficients make(Type, double sampleRate, float frequency, float q, float gainDb = 0);
    float process(float x, const Coefficients& c) noexcept
    {
        const auto y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }

private:
    float z1 = 0, z2 = 0;
};

class Chain
{
public:
    void prepare(double sampleRate, const Values&);
    void reset();
    int latency() const noexcept { return pitch.latency(); }
    MeterValues process(juce::AudioBuffer<float>&, const Values&, double bpm);

private:
    struct Channel
    {
        Biquad hp, body, presence, air, phone;
        DelayLine echo, mod;
        float deEssLow = 0, echoColour = 0;
    };

    static float gain(float db);
    float timeConstant(float ms) const noexcept;

    std::array<Channel, 2> channels;
    Pitch pitch;
    juce::Reverb verb;
    double rate = 48000.0;
    float gateEnvelope = 0, gateGain = 1, compEnvelope = 0, compGain = 1;
    float sibilance = 0, deEssGain = 1, modPhase = 0, delayTime = 0;
    std::array<juce::SmoothedValue<float>, 6> smoothers;
};
}
