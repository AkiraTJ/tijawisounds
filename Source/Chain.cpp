#include "Chain.h"

namespace takeform
{
namespace
{
constexpr auto pi = juce::MathConstants<float>::pi;
constexpr auto twoPi = juce::MathConstants<float>::twoPi;
constexpr float divisionsInBeats[] { 0, 1, .5f, .75f, .25f, 2.0f / 3, 2 };

float follow(float previous, float next, float coefficient) noexcept
{
    return next + coefficient * (previous - next);
}
}

void DelayLine::prepare(int length)
{
    buffer.assign(static_cast<size_t>(length), 0.0f);
    cursor = 0;
}

void DelayLine::reset()
{
    std::fill(buffer.begin(), buffer.end(), 0.0f);
    cursor = 0;
}

void DelayLine::write(float sample) noexcept
{
    buffer[static_cast<size_t>(cursor)] = sample;
    if (++cursor == static_cast<int>(buffer.size()))
        cursor = 0;
}

float DelayLine::read(float delay) const noexcept
{
    const auto size = static_cast<int>(buffer.size());
    delay = juce::jlimit(1.0f, static_cast<float>(size - 2), delay);
    const auto whole = static_cast<int>(delay);
    auto first = cursor - whole;
    if (first < 0) first += size;
    const auto second = first == 0 ? size - 1 : first - 1;
    const auto fraction = delay - static_cast<float>(whole);
    const auto a = buffer[static_cast<size_t>(first)];
    return a + fraction * (buffer[static_cast<size_t>(second)] - a);
}

void Pitch::prepare(double sampleRate)
{
    rate = sampleRate;
    decimation = juce::jmax(1, juce::roundToInt(rate / 12000.0));
    analysisRate = rate / decimation;
    delaySamples = juce::roundToInt(rate * .026);
    for (auto& line : lines)
        line.prepare(juce::roundToInt(rate * .065) + 8);
    reset();
}

void Pitch::reset()
{
    history.fill(0);
    differences.fill(0);
    for (auto& line : lines) line.reset();
    historyCursor = decimationCursor = available = analysisClock = 0;
    downsampleSum = phase = 0;
    trackedNote = -1;
    correctionRatio = 1;
}

void Pitch::analyse() noexcept
{
    constexpr int window = 288;
    const auto minLag = juce::jmax(2, static_cast<int>(analysisRate / 1150.0));
    const auto maxLag = juce::jmin(static_cast<int>(differences.size()) - 2,
                                 static_cast<int>(analysisRate / 62.0));
    if (available < window + maxLag)
        return;

    const auto at = [this] (int age) { return history[static_cast<size_t>((historyCursor - 1 - age) & (historySize - 1))]; };
    float energy = 0;
    for (int i = 0; i < window; ++i)
        energy += at(i) * at(i);
    if (energy < .000014f * window)
    {
        trackedNote = -1;
        return;
    }

    float total = 0;
    differences[0] = 1;
    for (int lag = 1; lag <= maxLag + 1; ++lag)
    {
        float difference = 0;
        for (int i = 0; i < window; ++i)
        {
            const auto delta = at(i) - at(i + lag);
            difference += delta * delta;
        }
        total += difference;
        differences[static_cast<size_t>(lag)] = total > 1.0e-10f ? difference * static_cast<float>(lag) / total : 1.0f;
    }

    int valley = 0;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        if (differences[static_cast<size_t>(lag)] < .18f &&
            differences[static_cast<size_t>(lag)] <= differences[static_cast<size_t>(lag + 1)])
        {
            valley = lag;
            break;
        }
    }
    if (valley == 0)
    {
        trackedNote = -1;
        return;
    }
    const auto left = differences[static_cast<size_t>(valley - 1)];
    const auto centre = differences[static_cast<size_t>(valley)];
    const auto right = differences[static_cast<size_t>(valley + 1)];
    const auto curvature = left + right - 2.0f * centre;
    const auto offset = std::abs(curvature) > 1.0e-6f
        ? juce::jlimit(-.5f, .5f, .5f * (left - right) / curvature) : 0.0f;
    const auto frequency = analysisRate / (valley + offset);
    trackedNote = static_cast<float>(69.0 + 12.0 * std::log2(frequency / 440.0));
}

float Pitch::nearestNote(float midiNote, int root, int mode) const noexcept
{
    constexpr std::array<unsigned, 4> masks {{
        0xfff,
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11)
    }};
    auto best = std::round(midiNote);
    auto distance = 12.0f;
    const auto mask = masks[static_cast<size_t>(juce::jlimit(0, 3, mode))];
    const auto middle = juce::roundToInt(midiNote);
    for (int candidate = middle - 3; candidate <= middle + 3; ++candidate)
    {
        const auto degree = (candidate - root + 120) % 12;
        const auto delta = std::abs(static_cast<float>(candidate) - midiNote);
        if ((mask & (1u << degree)) != 0 && delta < distance)
        {
            best = static_cast<float>(candidate);
            distance = delta;
        }
    }
    return best;
}

void Pitch::process(std::array<float, 2>& signal, int channels, const Values& values) noexcept
{
    downsampleSum += (signal[0] + signal[static_cast<size_t>(channels - 1)]) * .5f;
    if (++decimationCursor >= decimation)
    {
        history[static_cast<size_t>(historyCursor)] = downsampleSum / static_cast<float>(decimation);
        historyCursor = (historyCursor + 1) & (historySize - 1);
        if (available < historySize) ++available;
        if (++analysisClock >= static_cast<int>(analysisRate * .014))
        {
            analyse();
            analysisClock = 0;
        }
        decimationCursor = 0;
        downsampleSum = 0;
    }

    const auto shiftSemitones = values[shift];
    const auto tuned = trackedNote < 0 || values[tune] <= 0.0f ? 0.0f :
        (nearestNote(trackedNote, juce::roundToInt(values[key]), juce::roundToInt(values[scale])) - trackedNote) * values[tune] * .01f;
    const auto desiredRatio = std::exp2((shiftSemitones + tuned) / 12.0f);
    const auto slew = 1.0f - std::exp(-1000.0f / static_cast<float>(rate * values[speed]));
    correctionRatio += slew * (desiredRatio - correctionRatio);
    const auto ratio = correctionRatio;
    const auto amount = juce::jlimit(0.0f, 1.0f, std::abs(ratio - 1.0f) * 1500.0f);
    const auto grain = static_cast<float>(rate * (std::abs(shiftSemitones) > .5f ? .039 : .032));
    phase += (1.0f - ratio) / grain;
    if (phase >= 1.0f) phase -= 1.0f;
    if (phase < 0.0f) phase += 1.0f;
    const auto offset = phase < .5f ? phase + .5f : phase - .5f;
    const auto centreDelay = static_cast<float>(delaySamples);
    const auto weight = amount > 0.0f ? .5f - .5f * std::cos(twoPi * phase) : 0.0f;

    for (int c = 0; c < channels; ++c)
    {
        const auto index = static_cast<size_t>(c);
        auto& line = lines[index];
        const auto dry = line.read(centreDelay);
        const auto pitched = amount > 0.0f
            ? weight * line.read(centreDelay + (phase - .5f) * grain)
                + (1.0f - weight) * line.read(centreDelay + (offset - .5f) * grain)
            : dry;
        line.write(signal[index]);
        signal[index] = dry + amount * (pitched - dry);
    }
}

Biquad::Coefficients Biquad::make(Type type, double sampleRate, float frequency, float q, float gainDb)
{
    const auto omega = twoPi * std::min(frequency / static_cast<float>(sampleRate), .46f);
    const auto cosine = std::cos(omega);
    const auto alpha = std::sin(omega) / (2.0f * q);
    const auto a = std::pow(10.0f, gainDb / 40.0f);
    if (type == peak)
    {
        const auto normal = 1.0f / (1.0f + alpha / a);
        return { (1.0f + alpha * a) * normal, -2.0f * cosine * normal, (1.0f - alpha * a) * normal,
                 -2.0f * cosine * normal, (1.0f - alpha / a) * normal };
    }
    if (type == highShelf)
    {
        const auto root = 2.0f * std::sqrt(a) * alpha;
        const auto normal = 1.0f / ((a + 1.0f) - (a - 1.0f) * cosine + root);
        return { a * ((a + 1.0f) + (a - 1.0f) * cosine + root) * normal,
                 -2.0f * a * ((a - 1.0f) + (a + 1.0f) * cosine) * normal,
                 a * ((a + 1.0f) + (a - 1.0f) * cosine - root) * normal,
                 2.0f * ((a - 1.0f) - (a + 1.0f) * cosine) * normal,
                 ((a + 1.0f) - (a - 1.0f) * cosine - root) * normal };
    }
    const auto normal = 1.0f / (1.0f + alpha);
    const auto end = .5f * (type == lowCut ? 1.0f + cosine : 1.0f - cosine) * normal;
    return { end, (type == lowCut ? -2.0f : 2.0f) * end, end,
             -2.0f * cosine * normal, (1.0f - alpha) * normal };
}

float Chain::gain(float db) { return juce::Decibels::decibelsToGain(db); }
float Chain::timeConstant(float ms) const noexcept
{
    return std::exp(-1000.0f / static_cast<float>(rate * ms));
}

void Chain::prepare(double sampleRate, const Values& values)
{
    rate = sampleRate;
    pitch.prepare(rate);
    for (auto& ch : channels)
    {
        ch.echo.prepare(juce::roundToInt(rate * 4.01) + 8);
        ch.mod.prepare(juce::roundToInt(rate * .06) + 8);
    }
    verb.setSampleRate(rate);
    for (auto& smoother : smoothers)
        smoother.reset(rate, .023);
    reset();
    const float targets[] { values[doubleEnabled] * values[doubleMix] * .01f, values[chorusEnabled] * values[chorus] * .01f,
        values[echoEnabled] * values[echo] * .01f, values[verbEnabled] * values[reverb] * .01f,
        values[driveEnabled] * values[drive] * .01f, values[feedback] * .01f };
    for (size_t i = 0; i < smoothers.size(); ++i)
        smoothers[i].setCurrentAndTargetValue(targets[i]);
}

void Chain::reset()
{
    pitch.reset();
    verb.reset();
    modPhase = gateEnvelope = compEnvelope = sibilance = delayTime = 0;
    gateGain = compGain = deEssGain = 1;
    for (auto& ch : channels)
    {
        ch.echo.reset();
        ch.mod.reset();
        ch.hp = ch.body = ch.presence = ch.air = ch.phone = {};
        ch.deEssLow = ch.echoColour = 0;
    }
}

MeterValues Chain::process(juce::AudioBuffer<float>& buffer, const Values& values, double bpm)
{
    MeterValues result;
    const auto count = juce::jmin(2, buffer.getNumChannels());
    const auto length = buffer.getNumSamples();
    if (count < 1 || length < 1)
        return result;

    const auto targets = std::array<float, 6> { values[doubleEnabled] * values[doubleMix] * .01f,
        values[chorusEnabled] * values[chorus] * .01f, values[echoEnabled] * values[echo] * .01f,
        values[verbEnabled] * values[reverb] * .01f, values[driveEnabled] * values[drive] * .01f, values[feedback] * .01f };
    for (size_t i = 0; i < smoothers.size(); ++i)
        smoothers[i].setTargetValue(targets[i]);

    const auto hp = Biquad::make(Biquad::lowCut, rate, values[highPass], .71f);
    const auto warm = Biquad::make(Biquad::peak, rate, 310, .84f, values[body]);
    const auto forward = Biquad::make(Biquad::peak, rate, 2700, .8f, values[presence]);
    const auto top = Biquad::make(Biquad::highShelf, rate, 8500, .71f, values[air]);
    const auto phoneCut = Biquad::make(Biquad::highCut, rate, 3600, .72f);
    const auto phoneAmount = juce::jlimit(0.0f, 1.0f, (values[highPass] - 290.0f) / 130.0f)
        * juce::jlimit(0.0f, 1.0f, (-values[air] - 10.0f) * .5f);
    verb.setParameters({ .12f + values[room] * .0078f, .57f, 1, 0, 1, 0 });

    const auto division = juce::jlimit(0, 6, juce::roundToInt(values[sync]));
    const auto delaySeconds = division == 0 ? values[echoMs] * .001f
        : static_cast<float>(60.0 / juce::jlimit(30.0, 400.0, bpm)) * divisionsInBeats[division];
    const auto desiredDelay = delaySeconds * static_cast<float>(rate);
    if (delayTime <= 0) delayTime = desiredDelay;
    const auto delayFollow = timeConstant(38);
    const auto attack = timeConstant(7);
    const auto release = timeConstant(83);
    const auto fast = timeConstant(1.2f);
    const auto gateRelease = timeConstant(105);
    const auto essRelease = timeConstant(27);
    const auto essLowPass = std::exp(-twoPi * 5100.0f / static_cast<float>(rate));
    const auto echoLowPass = std::exp(-twoPi * 3250.0f / static_cast<float>(rate));
    const auto modulationStep = twoPi * .32f / static_cast<float>(rate);
    const auto gateThreshold = gain(values[gate]);
    const auto compAmount = values[compEnabled] * values[comp] * .01f;
    const auto essAmount = values[essEnabled] * values[deEss] * .01f;
    const auto compThreshold = -11.0f - compAmount * 20.0f;
    const auto compRatio = 1.0f + compAmount * 6.0f;
    const auto compMakeup = gain(compAmount * 5.0f);
    auto* left = buffer.getWritePointer(0);
    auto* right = count > 1 ? buffer.getWritePointer(1) : nullptr;

    for (int n = 0; n < length; ++n)
    {
        const auto doubles = smoothers[0].getNextValue();
        const auto modulation = smoothers[1].getNextValue();
        const auto delays = smoothers[2].getNextValue();
        const auto roomMix = smoothers[3].getNextValue();
        const auto driveAmount = smoothers[4].getNextValue();
        const auto regen = smoothers[5].getNextValue();
        std::array<float, 2> signal { left[n], right != nullptr ? right[n] : 0.0f };
        std::array<float, 2> high {}, echoTap {};
        pitch.process(signal, count, values);

        float postTone = 0, essLevel = 0;
        for (int i = 0; i < count; ++i)
        {
            const auto c = static_cast<size_t>(i);
            auto& ch = channels[c];
            const auto original = signal[c];
            auto x = ch.hp.process(original, hp);
            x = ch.air.process(ch.presence.process(ch.body.process(x, warm), forward), top);
            x += phoneAmount * (ch.phone.process(x, phoneCut) - x);
            if (values[eqEnabled] < .5f) x = original;
            signal[c] = x;
            postTone = std::max(postTone, std::abs(x));
            ch.deEssLow = follow(ch.deEssLow, x, essLowPass);
            high[c] = x - ch.deEssLow;
            essLevel = std::max(essLevel, std::abs(high[c]));
        }

        gateEnvelope = follow(gateEnvelope, postTone, postTone > gateEnvelope ? fast : gateRelease);
        const auto gateTarget = values[gateEnabled] < .5f || values[gate] <= -79.5f ? 1.0f
            : juce::jlimit(.025f, 1.0f, gateEnvelope / gateThreshold);
        gateGain = follow(gateGain, gateTarget, gateTarget > gateGain ? fast : release);
        compEnvelope = follow(compEnvelope, postTone * gateGain, postTone * gateGain > compEnvelope ? attack : release);
        const auto over = juce::jmax(0.0f, juce::Decibels::gainToDecibels(compEnvelope, -100.0f) - compThreshold);
        const auto compression = over * (1.0f - 1.0f / compRatio);
        compGain = follow(compGain, gain(-compression), fast);
        result.reduction = std::max(result.reduction, compression);
        sibilance = follow(sibilance, essLevel, essLevel > sibilance ? fast : essRelease);
        const auto sibilantThreshold = .026f + compEnvelope * .31f;
        const auto essTarget = 1.0f - essAmount * .88f * juce::jlimit(0.0f, 1.0f, (sibilance / sibilantThreshold - .48f) * .86f);
        deEssGain = follow(deEssGain, essTarget, essTarget < deEssGain ? fast : essRelease);
        modPhase += modulationStep;
        if (modPhase > twoPi) modPhase -= twoPi;
        delayTime = follow(delayTime, desiredDelay, delayFollow);

        for (int i = 0; i < count; ++i)
        {
            const auto c = static_cast<size_t>(i);
            auto& ch = channels[c];
            auto x = (signal[c] + (deEssGain - 1.0f) * high[c]) * gateGain * compGain * compMakeup;
            const auto saturated = std::tanh(x * (1.0f + 5.0f * driveAmount)) / (1.0f + driveAmount * 1.85f);
            x += driveAmount * (saturated - x);
            const auto lfo = std::sin(modPhase + static_cast<float>(i) * 2.3f);
            const auto doublerMs = (i == 0 ? .018f : .026f) + .003f * lfo;
            const auto chorusMs = .011f + .0038f * lfo;
            const auto doubled = ch.mod.read(static_cast<float>(rate) * doublerMs);
            const auto chorused = ch.mod.read(static_cast<float>(rate) * chorusMs);
            ch.mod.write(x);
            signal[c] = (x + doubles * .57f * doubled + modulation * .42f * chorused)
                / (1.0f + doubles * .26f + modulation * .17f);
            ch.echoColour = follow(ch.echoColour, ch.echo.read(delayTime), echoLowPass);
            echoTap[c] = ch.echoColour;
        }
        for (int i = 0; i < count; ++i)
        {
            const auto c = static_cast<size_t>(i);
            const auto opposite = static_cast<size_t>(count - 1 - i);
            channels[c].echo.write(signal[c] + regen * echoTap[opposite]);
            signal[c] += delays * .72f * echoTap[c];
        }

        auto roomSignal = signal;
        if (count == 2)
            verb.processStereo(&roomSignal[0], &roomSignal[1], 1);
        else
            verb.processMono(&roomSignal[0], 1);

        left[n] = signal[0] + roomMix * .81f * roomSignal[0];
        if (right != nullptr) right[n] = signal[1] + roomMix * .81f * roomSignal[1];
    }
    result.detectedNote = pitch.note();
    return result;
}
}
