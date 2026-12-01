#pragma once

#include <array>
#include <juce_audio_processors/juce_audio_processors.h>

namespace takeform
{
enum Control : size_t
{
    input, output, mix, highPass, body, presence, air, gate, comp, deEss, drive, ceiling,
    doubleMix, chorus, echo, echoMs, sync, feedback, reverb, room, tune, speed, key, scale,
    shift, bypass, tuneEnabled, gateEnabled, eqEnabled, compEnabled, essEnabled, driveEnabled,
    doubleEnabled, chorusEnabled, echoEnabled, verbEnabled, limitEnabled, controlCount
};

struct ControlSpec
{
    const char* id;
    const char* name;
    const char* unit;
    float min, max, step, initial;
};

using Values = std::array<float, controlCount>;
extern const std::array<ControlSpec, controlCount> controls;
extern const juce::StringArray keys, scales, divisions;
struct Module { Control enabled; const char* label; int page; };
extern const std::array<Module, 11> modules;
extern const std::array<const char*, 5> groups;
constexpr int artistStart = 16;
constexpr int artistGroup = 4;
constexpr int artistCount = 64;
constexpr int artistPageCount = (artistCount + 3) / 4;
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
Values defaultValues();

struct Preset
{
    juce::String name;
    const char* hint;
    const char* description;
    Values values;
};

extern const std::array<Preset, artistStart + artistCount> presets;
struct Direction { int preset; Values values; juce::String title, description; };
std::optional<Direction> interpretDirection(juce::String);
}
