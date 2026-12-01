#include "Presets.h"

namespace takeform
{
const std::array<ControlSpec, controlCount> controls {{
    { "input", "Input", "dB", -24, 24, .1f, 0 },
    { "output", "Output", "dB", -24, 12, .1f, 0 },
    { "mix", "Mix", "%", 0, 100, 1, 100 },
    { "highpass", "Low Cut", "Hz", 20, 450, 1, 75 },
    { "body", "Body", "dB", -15, 9, .1f, -1.5f },
    { "presence", "Presence", "dB", -15, 12, .1f, 2 },
    { "air", "Air", "dB", -12, 12, .1f, 2 },
    { "gate", "Gate", "dB", -80, -20, 1, -80 },
    { "comp", "Compression", "%", 0, 100, 1, 30 },
    { "deess", "De-ess", "%", 0, 100, 1, 25 },
    { "drive", "Drive", "%", 0, 100, 1, 5 },
    { "ceiling", "Ceiling", "dB", -12, 0, .1f, -1 },
    { "double", "Double", "%", 0, 100, 1, 0 },
    { "chorus", "Chorus", "%", 0, 100, 1, 0 },
    { "echo", "Delay", "%", 0, 100, 1, 0 },
    { "time", "Delay Time", "ms", 50, 1200, 1, 240 },
    { "sync", "Delay Sync", "", 0, 6, 1, 0 },
    { "feedback", "Feedback", "%", 0, 75, 1, 26 },
    { "reverb", "Reverb", "%", 0, 100, 1, 14 },
    { "room", "Room Size", "%", 0, 100, 1, 37 },
    { "tune", "Correction", "%", 0, 100, 1, 0 },
    { "speed", "Retune", "ms", 3, 200, 1, 45 },
    { "key", "Key", "", 0, 11, 1, 0 },
    { "scale", "Scale", "", 0, 3, 1, 0 },
    { "shift", "Shift", "st", -12, 12, 1, 0 },
    { "bypass", "Dry", "", 0, 1, 1, 0 },
    { "enTune", "Tune On", "", 0, 1, 1, 1 },
    { "enGate", "Gate On", "", 0, 1, 1, 1 },
    { "enEq", "EQ On", "", 0, 1, 1, 1 },
    { "enComp", "Compressor On", "", 0, 1, 1, 1 },
    { "enEss", "De-ess On", "", 0, 1, 1, 1 },
    { "enDrive", "Drive On", "", 0, 1, 1, 1 },
    { "enDouble", "Double On", "", 0, 1, 1, 1 },
    { "enChorus", "Chorus On", "", 0, 1, 1, 1 },
    { "enEcho", "Delay On", "", 0, 1, 1, 1 },
    { "enVerb", "Reverb On", "", 0, 1, 1, 1 },
    { "enLimit", "Limiter On", "", 0, 1, 1, 1 }
}};

const juce::StringArray keys { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const juce::StringArray scales { "Chromatic", "Major", "Natural Minor", "Harmonic Minor" };
const juce::StringArray divisions { "Free", "1/4", "1/8", "1/8 Dotted", "1/16", "1/4 Triplet", "1/2" };
const std::array<const char*, 5> groups { "Singers", "Rap", "Layers", "FX", "Artists" };
const std::array<Module, 11> modules {{
    { tuneEnabled, "Tune", 2 }, { gateEnabled, "Gate", 0 }, { eqEnabled, "EQ", 0 },
    { compEnabled, "Comp", 0 }, { essEnabled, "De-ess", 0 }, { driveEnabled, "Drive", 0 },
    { doubleEnabled, "Double", 1 }, { chorusEnabled, "Chorus", 1 }, { echoEnabled, "Delay", 1 },
    { verbEnabled, "Verb", 1 }, { limitEnabled, "Limit", 0 }
}};

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (size_t i = 0; i < controls.size(); ++i)
    {
        const auto& c = controls[i];
        const juce::ParameterID id { c.id, 1 };
        if (i == bypass)
            layout.add(std::make_unique<juce::AudioParameterBool>(id, c.name, c.initial > .5f));
        else if (i > bypass)
        {
            const auto attributes = juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([] (float value, int) { return value >= .5f ? "On" : "Off"; })
                .withValueFromStringFunction([] (const juce::String& text) { return text.trim().equalsIgnoreCase("On") ? 1.0f : 0.0f; });
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, c.name, juce::NormalisableRange<float>(0, 1), c.initial, attributes));
        }
        else if (i == key || i == scale || i == sync)
        {
            const auto& choices = i == key ? keys : (i == scale ? scales : divisions);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, c.name, choices, static_cast<int>(c.initial)));
        }
        else
        {
            juce::NormalisableRange<float> range(c.min, c.max, c.step);
            if (i == highPass || i == echoMs || i == speed)
                range.setSkewForCentre(c.initial);
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, c.name, range, c.initial, juce::AudioParameterFloatAttributes().withLabel(c.unit)));
        }
    }
    return layout;
}

Values defaultValues()
{
    Values values {};
    for (size_t i = 0; i < controls.size(); ++i)
        values[i] = controls[i].initial;
    return values;
}

struct PresetValue { Control control; float value; };

static Preset makePreset(const char* name, const char* hint, const char* desc,
                         std::initializer_list<PresetValue> overrides)
{
    Preset result { juce::String::fromUTF8(name), hint, desc, defaultValues() };
    for (const auto& [control, value] : overrides)
        result.values[control] = value;
    return result;
}

struct ArtistTuning { float correction, retune, gateThreshold, lowCut; };
struct ArtistTone { float body, presence, air, compression, ess, saturation; };
struct ArtistSpace { float doubles, chorus, echo, sync, reverb, room; };

static Preset artist(const char* name, const char* hint, const char* description,
                     ArtistTuning p, ArtistTone q, ArtistSpace s)
{
    return makePreset(name, hint, description, {
        { tune, p.correction }, { speed, p.retune }, { gate, p.gateThreshold }, { highPass, p.lowCut },
        { body, q.body }, { presence, q.presence }, { air, q.air }, { comp, q.compression },
        { deEss, q.ess }, { drive, q.saturation }, { doubleMix, s.doubles }, { chorus, s.chorus },
        { echo, s.echo }, { sync, s.sync }, { reverb, s.reverb }, { room, s.room }
    });
}

const std::array<Preset, artistStart + artistCount> presets {{
    makePreset("Silk Lead", "Airy pop", "Lift breath and top end, with a small room behind the lead.",
        {{ highPass, 88 }, { body, -2.5f }, { presence, 2.7f }, { air, 4.8f }, { comp, 40 }, { deEss, 49 }, { reverb, 17 }, { room, 46 }}),
    makePreset("Velvet Lead", "Smooth R&B", "Round off the top end and lean into the warmth of the take.",
        {{ highPass, 65 }, { body, 1.7f }, { presence, 1.4f }, { air, .6f }, { comp, 48 }, { deEss, 42 }, { drive, 12 }, { echo, 12 }, { sync, 3 }, { reverb, 23 }}),
    makePreset("Close Room", "Intimate indie", "Keep soft details up front with light compression and a short room.",
        {{ highPass, 68 }, { body, -.8f }, { presence, 1 }, { air, 1.6f }, { comp, 26 }, { deEss, 24 }, { reverb, 12 }, { room, 19 }}),
    makePreset("High Register", "Bright singer", "Tame sharp consonants and give high notes space to open up.",
        {{ highPass, 120 }, { body, -2 }, { presence, -.8f }, { air, 2.5f }, { comp, 34 }, { deEss, 59 }, { reverb, 18 }, { room, 55 }}),
    makePreset("Dry Bars", "Tight rap", "Center the words with firm compression and an almost dry signal.",
        {{ highPass, 92 }, { gate, -55 }, { body, -3 }, { presence, 4.7f }, { comp, 63 }, { deEss, 54 }, { drive, 14 }, { reverb, 0 }}),
    makePreset("Melodic Pocket", "Melodic rap", "Follow a scale with quick retune and leave a dotted echo in the gaps.",
        {{ highPass, 86 }, { presence, 4 }, { air, 3 }, { comp, 54 }, { deEss, 45 }, { drive, 12 }, { tune, 72 }, { speed, 23 }, { echo, 23 }, { sync, 3 }, { reverb, 21 }}),
    makePreset("Overdrive", "Gritty rap", "Add forward mids and saturation while keeping the low end tight.",
        {{ highPass, 119 }, { gate, -55 }, { body, -2 }, { presence, 5.8f }, { air, -.5f }, { comp, 70 }, { deEss, 47 }, { drive, 59 }, { reverb, 7 }}),
    makePreset("Low Register", "Deep voice", "Keep chest tone intact and lift the consonants just enough to cut through.",
        {{ highPass, 53 }, { body, -.7f }, { presence, 4.6f }, { air, 2.7f }, { comp, 52 }, { deEss, 36 }, { drive, 17 }, { reverb, 8 }}),
    makePreset("Open Chorus", "Wide hook", "Spread a centered hook with stereo doubles and a soft chorus.",
        {{ highPass, 104 }, { body, -2.2f }, { presence, 2.3f }, { air, 4.5f }, { comp, 45 }, { doubleMix, 57 }, { chorus, 25 }, { echo, 13 }, { sync, 2 }, { reverb, 25 }, { room, 52 }}),
    makePreset("Soft Stack", "Backing vocals", "Seat backing singers behind the lead with a smooth, wide layer.",
        {{ highPass, 144 }, { body, -4.5f }, { presence, -.9f }, { air, 2 }, { comp, 46 }, { deEss, 51 }, { doubleMix, 42 }, { chorus, 32 }, { reverb, 30 }}),
    makePreset("After Hours", "Floating ad-lib", "Stretch ad-libs across the stereo field with darker feedback.",
        {{ highPass, 153 }, { body, -2 }, { presence, 1 }, { air, .3f }, { comp, 44 }, { doubleMix, 29 }, { chorus, 26 }, { echo, 41 }, { sync, 1 }, { feedback, 43 }, { reverb, 35 }, { room, 73 }}),
    makePreset("Slap Double", "Short stereo echo", "A fast slap and a close double give a single take more width.",
        {{ highPass, 92 }, { comp, 43 }, { doubleMix, 32 }, { echo, 29 }, { echoMs, 89 }, { feedback, 8 }, { reverb, 8 }, { room, 23 }}),
    makePreset("Telephone", "Narrowband", "Cut lows and highs for a focused, slightly driven phone effect.",
        {{ highPass, 420 }, { body, -12 }, { presence, 8 }, { air, -12 }, { comp, 53 }, { drive, 35 }, { reverb, 6 }}),
    makePreset("Ghost Room", "Dark octave", "Drop the take an octave and send it deep into a dark room.",
        {{ highPass, 56 }, { body, 3 }, { presence, -3.5f }, { air, -6.5f }, { comp, 45 }, { shift, -12 }, { chorus, 22 }, { echo, 27 }, { sync, 3 }, { reverb, 65 }, { room, 82 }}),
    makePreset("Locked Notes", "Hard tune", "Fast, full-strength pitch correction. Set the key and scale to fit the beat.",
        {{ highPass, 94 }, { presence, 3 }, { air, 2 }, { comp, 47 }, { deEss, 49 }, { tune, 100 }, { speed, 3 }, { reverb, 14 }}),
    makePreset("Glass Octave", "High texture", "Pitch an ad-lib up an octave into a wide, lightly modulated tail.",
        {{ highPass, 170 }, { presence, -1 }, { air, 3 }, { comp, 43 }, { shift, 12 }, { doubleMix, 29 }, { chorus, 44 }, { echo, 24 }, { sync, 2 }, { reverb, 43 }, { room, 67 }}),
    makePreset("Yeat", "Tight rage lead", "Fast pitch lock, gated gaps, driven upper mids, and a stereo delay.",
        {{ tune, 100 }, { speed, 7 }, { gate, -52 }, { highPass, 118 }, { body, -3.4f }, { presence, 5.7f }, { air, 2.7f }, { comp, 67 }, { deEss, 52 }, { drive, 24 }, { doubleMix, 22 }, { chorus, 11 }, { echo, 24 }, { sync, 3 }, { feedback, 29 }, { reverb, 21 }, { room, 43 }}),
    makePreset("Drake", "Centered rap lead", "A close, even lead with a short slap and soft room.",
        {{ tune, 39 }, { speed, 42 }, { gate, -61 }, { highPass, 85 }, { body, -1 }, { presence, 3.3f }, { air, 2.8f }, { comp, 55 }, { deEss, 43 }, { drive, 11 }, { doubleMix, 10 }, { echo, 15 }, { echoMs, 93 }, { feedback, 10 }, { reverb, 12 }, { room, 23 }}),
    makePreset("Travis Scott", "Wide melodic lead", "Fast tuning and a wide, dark echo for melodic leads and ad-libs.",
        {{ tune, 95 }, { speed, 11 }, { gate, -60 }, { highPass, 101 }, { body, -2.2f }, { presence, 3.3f }, { air, 1.3f }, { comp, 59 }, { deEss, 48 }, { drive, 17 }, { doubleMix, 46 }, { chorus, 20 }, { echo, 38 }, { sync, 1 }, { feedback, 39 }, { reverb, 36 }, { room, 68 }}),
    makePreset("Playboi Carti", "Edgy layered lead", "Tight tuning, driven presence, and spread for stacked takes.",
        {{ tune, 95 }, { speed, 8 }, { gate, -53 }, { highPass, 143 }, { body, -4 }, { presence, 6.9f }, { air, 2 }, { comp, 70 }, { deEss, 55 }, { drive, 35 }, { doubleMix, 39 }, { chorus, 14 }, { echo, 18 }, { sync, 2 }, { reverb, 24 }, { room, 51 }}),
    makePreset("Future", "Dark melodic rap", "Firm pitch lock, chest tone, and a restrained dark delay.",
        {{ tune, 87 }, { speed, 13 }, { gate, -63 }, { highPass, 72 }, { body, 1.2f }, { presence, 2.6f }, { air, -.8f }, { comp, 61 }, { deEss, 34 }, { drive, 18 }, { doubleMix, 12 }, { echo, 23 }, { sync, 3 }, { feedback, 24 }, { reverb, 18 }, { room, 45 }}),
    makePreset("Don Toliver", "Dreamy hook", "A bright tuned hook with chorus, doubles, and a long tail.",
        {{ tune, 90 }, { speed, 18 }, { gate, -70 }, { highPass, 98 }, { body, -1.4f }, { presence, 3.9f }, { air, 4.6f }, { comp, 50 }, { deEss, 54 }, { drive, 15 }, { doubleMix, 39 }, { chorus, 27 }, { echo, 33 }, { sync, 3 }, { reverb, 38 }, { room, 73 }}),
    makePreset("The Weeknd", "Polished high lead", "Smooth natural tuning, controlled sibilance, and a wide vocal room.",
        {{ tune, 51 }, { speed, 39 }, { gate, -72 }, { highPass, 93 }, { body, -.8f }, { presence, 2.5f }, { air, 4.3f }, { comp, 49 }, { deEss, 49 }, { drive, 10 }, { doubleMix, 16 }, { echo, 25 }, { sync, 2 }, { reverb, 31 }, { room, 61 }}),
    makePreset("Lil Uzi Vert", "Bright melodic rap", "Hard pitch lock and lightly driven high mids with stereo taps.",
        {{ tune, 98 }, { speed, 9 }, { gate, -57 }, { highPass, 121 }, { body, -3 }, { presence, 4.8f }, { air, 4.5f }, { comp, 60 }, { deEss, 56 }, { drive, 20 }, { doubleMix, 30 }, { chorus, 17 }, { echo, 28 }, { sync, 3 }, { reverb, 23 }, { room, 51 }}),
    artist("Bruno Mars", "Silky soul lead", "Warm mids, gentle lock, and a short tempo echo through a soft plate-like room.",
           { 45, 45, -72, 74 }, { 1.8f, 2.4f, 2.7f, 45, 41, 12 }, { 13, 2, 15, 2, 24, 49 }),
    artist("Justin Bieber", "Clean melodic pop", "Intimate, even vowels with soft stereo doubling and a light high lift.",
           { 58, 31, -70, 84 }, { -.6f, 1.4f, 3.1f, 45, 46, 7 }, { 23, 7, 13, 3, 20, 45 }),
    artist("Rihanna", "Focused pop lead", "Forward detail with a tucked echo and room for stronger consonants.",
           { 53, 32, -65, 87 }, { -.7f, 3.6f, 2.3f, 52, 49, 12 }, { 15, 4, 20, 2, 22, 38 }),
    artist("Ariana Grande", "Airy stacked pop", "A smooth bright lead for stacking high harmonies and wide backing vocals.",
           { 55, 44, -77, 112 }, { -2.4f, 1.4f, 5.1f, 44, 59, 5 }, { 36, 11, 14, 3, 33, 59 }),
    artist("Taylor Swift", "Narrative pop lead", "Clear syllables, moderate compression, and a small space behind the take.",
           { 31, 58, -78, 81 }, { -.4f, 2.1f, 2.9f, 36, 40, 5 }, { 9, 0, 10, 2, 16, 34 }),
    artist("Lady Gaga", "Big dance-pop lead", "Firm leveling and strong presence with a wide tempo repeat for the hook.",
           { 70, 32, -61, 105 }, { -.5f, 4.6f, 4, 61, 55, 16 }, { 31, 17, 25, 1, 27, 58 }),
    artist("Coldplay", "Open anthem vocal", "Rounded mids and broad ambient trails for a spacious lead.",
           { 32, 66, -77, 79 }, { .9f, 1.2f, 2.3f, 33, 33, 7 }, { 23, 9, 26, 1, 44, 77 }),
    artist("Bad Bunny", "Close reggaeton lead", "Warm body and bright consonants with short sync repeats.",
           { 61, 28, -62, 84 }, { 1.2f, 3.2f, 2.6f, 57, 42, 16 }, { 12, 5, 19, 2, 16, 36 }),
    artist("Ed Sheeran", "Close acoustic lead", "Open dynamics and a small warm room for acoustic takes.",
           { 28, 63, -78, 73 }, { .6f, 1.4f, 1.5f, 31, 34, 5 }, { 10, 0, 8, 0, 17, 29 }),
    artist("Katy Perry", "Bright chorus lead", "Bold upper mids and a wide, tight chorus treatment.",
           { 65, 34, -65, 97 }, { -1, 4.1f, 4.7f, 55, 53, 12 }, { 32, 12, 19, 2, 25, 46 }),
    artist("Billie Eilish", "Close whispered lead", "Gentle leveling and de-essing preserve breath and intimate detail.",
           { 25, 72, -80, 64 }, { .6f, -.7f, 2.1f, 28, 47, 3 }, { 19, 6, 10, 3, 18, 35 }),
    artist("Sabrina Carpenter", "Polished pop room", "Smooth bright edges, warm definition, and a restrained stereo tail.",
           { 46, 43, -74, 86 }, { 0, 2.3f, 3.7f, 42, 52, 9 }, { 17, 4, 17, 3, 25, 46 }),
    artist("Olivia Rodrigo", "Pop-rock belt", "Brings out the upper mids of a belt with light grit and a short room.",
           { 42, 49, -68, 92 }, { -.9f, 3.9f, 2.2f, 49, 53, 16 }, { 15, 4, 12, 2, 21, 42 }),
    artist("Olivia Dean", "Warm soul vocal", "Keeps soft transients and warm lower mids with a springy short room.",
           { 27, 65, -79, 66 }, { 1.5f, 1.6f, 1.5f, 29, 38, 8 }, { 7, 0, 10, 2, 25, 41 }),
    artist("Ella Langley", "Warm country lead", "Centered, warm phrasing with light compression and a short slap.",
           { 33, 59, -77, 78 }, { .7f, 2.8f, 2.4f, 37, 39, 8 }, { 7, 0, 13, 0, 17, 35 }),
    artist("Mariah Carey", "Open high register", "An airy upper range with careful de-essing and ample room for held notes.",
           { 29, 68, -80, 102 }, { -.8f, 1.1f, 4.4f, 35, 63, 5 }, { 18, 3, 15, 2, 34, 69 }),
    artist("Tame Impala", "Psychedelic vocal", "Dreamy doubling, swaying chorus, and a long, softened echo.",
           { 39, 52, -74, 135 }, { -3.4f, .7f, -1.4f, 41, 36, 15 }, { 43, 42, 25, 3, 46, 76 }),
    artist("JENNIE", "Punchy K-pop vocal", "Glossy vocal presence with crisp rap edges and tight stereo motion.",
           { 68, 28, -62, 111 }, { -2.3f, 4.5f, 4.2f, 56, 55, 15 }, { 25, 8, 20, 2, 20, 43 }),
    artist("ROSÉ", "Airy pop-rock lead", "An open chest-to-head transition with clean highs and a soft stereo tail.",
           { 42, 53, -75, 101 }, { -1.9f, 2.3f, 4.7f, 38, 57, 7 }, { 22, 5, 15, 3, 27, 55 }),
    artist("BTS", "Wide polished hook", "A tight layered vocal with glassy highs and tempo-synced stereo repeats.",
           { 69, 29, -66, 109 }, { -1.4f, 3.1f, 4.5f, 49, 55, 10 }, { 37, 12, 24, 2, 25, 53 }),
    artist("HUNTR/X", "Cinematic pop stack", "Firm leveling, bright stacked doubles, and a deep stereo room.",
           { 75, 22, -64, 119 }, { -2, 3.7f, 5.2f, 54, 59, 11 }, { 44, 18, 25, 3, 38, 67 }),
    artist("RAYE", "Brassy soul lead", "Gentle pitch guidance with prominent mids, warm drive, and a wide vocal room.",
           { 30, 65, -76, 81 }, { 1.7f, 3, 1.8f, 38, 41, 11 }, { 9, 0, 12, 2, 29, 56 }),
    artist("SZA", "Soft R&B lead", "Rounded highs and relaxed tuning with a broad, quiet cloud behind the vocal.",
           { 44, 54, -77, 70 }, { 1.3f, .8f, 2, 44, 42, 8 }, { 20, 12, 21, 3, 35, 68 }),
    artist("Doja Cat", "Crisp rhythm lead", "Tight low end and fast consonants with a subtle stereo response.",
           { 56, 34, -61, 108 }, { -1.2f, 4.6f, 3.6f, 54, 52, 14 }, { 21, 8, 16, 2, 17, 39 }),
    artist("Tate McRae", "Breathy dance-pop", "Softened sibilants and wide doubles for rhythmic breathy leads.",
           { 58, 34, -71, 102 }, { -2, 2.5f, 4.2f, 47, 58, 9 }, { 30, 11, 20, 3, 28, 53 }),
    artist("Dua Lipa", "Centered disco pop", "Firm midrange with a short chorus and a clean dance-pop room.",
           { 56, 39, -68, 89 }, { 1.2f, 2.9f, 2.3f, 51, 42, 12 }, { 23, 14, 16, 2, 20, 37 }),
    artist("Beyoncé", "Dynamic soul belt", "A strong center and open top for controlled belts and counter-harmonies.",
           { 32, 60, -77, 89 }, { .4f, 2.2f, 3.3f, 41, 52, 9 }, { 24, 6, 15, 3, 27, 56 }),
    artist("Adele", "Open piano ballad", "Natural dynamics with a deep room that supports long sustained notes.",
           { 19, 74, -80, 73 }, { 1.5f, 1.5f, 1.8f, 27, 39, 5 }, { 4, 0, 8, 1, 38, 69 }),
    artist("Miley Cyrus", "Gritty pop belt", "Preserves chest rasp and cuts through with controlled top-end bite.",
           { 36, 53, -73, 80 }, { .8f, 3.1f, 1.6f, 44, 45, 21 }, { 14, 4, 16, 2, 23, 45 }),
    artist("Lana Del Rey", "Dark cinematic vocal", "Soft air, slow tuning, and wide, dark reverb.",
           { 25, 76, -79, 67 }, { 1.7f, -.5f, 1, 35, 33, 9 }, { 22, 14, 23, 1, 47, 83 }),
    artist("KAROL G", "Bright Latin pop", "Smooth upper mids with a short rhythmic repeat and gentle layering.",
           { 56, 38, -70, 88 }, { -.4f, 2.7f, 3.1f, 49, 51, 10 }, { 16, 6, 21, 2, 22, 48 }),
    artist("Shakira", "Bright rhythmic lead", "Focuses quick consonants and adds a small, clear stereo pocket.",
           { 44, 49, -71, 94 }, { -.3f, 3.5f, 2.9f, 43, 51, 12 }, { 16, 6, 15, 2, 19, 38 }),
    artist("Rauw Alejandro", "Wide Latin hook", "Fast smooth tuning with stereo chorus, sync delay, and bright room.",
           { 81, 21, -65, 104 }, { -.9f, 3.2f, 3.5f, 54, 48, 14 }, { 33, 17, 28, 3, 28, 56 }),
    artist("J Balvin", "Low Latin rap lead", "Dense chest tone and a clean low end with a short response.",
           { 64, 28, -64, 74 }, { 1.6f, 2.3f, 1.9f, 57, 38, 17 }, { 11, 4, 17, 2, 14, 31 }),
    artist("Feid", "Soft reggaeton hook", "Warm pitch lock, restrained presence, and a spacious short tail.",
           { 78, 22, -67, 87 }, { .7f, 1.6f, 2.4f, 51, 44, 12 }, { 20, 11, 23, 3, 25, 52 }),
    artist("Peso Pluma", "Forward regional lead", "Supports a bright nasal attack while controlling harsh consonants.",
           { 57, 36, -68, 96 }, { -.9f, 3.6f, 1.6f, 50, 55, 14 }, { 10, 3, 12, 0, 15, 35 }),
    artist("Morgan Wallen", "Firm country vocal", "Even dynamics and a little grit, with a short room around the words.",
           { 39, 52, -72, 78 }, { 1.3f, 2.9f, 1.8f, 43, 41, 15 }, { 11, 2, 13, 0, 18, 36 }),
    artist("Post Malone", "Warm raspy hook", "Even, lightly driven vowels with an open stereo echo.",
           { 65, 33, -72, 79 }, { 1.4f, 2.2f, 2, 49, 42, 19 }, { 25, 9, 25, 3, 32, 62 }),
    artist("Kendrick Lamar", "Focused rap detail", "Mostly dry, forward articulation with measured compression and drive.",
           { 18, 70, -59, 99 }, { -1.5f, 4.2f, 2, 63, 53, 18 }, { 5, 0, 8, 0, 7, 20 }),
    artist("Eminem", "Tight articulated rap", "Firm control, crisp mid detail, and very little room.",
           { 15, 77, -55, 103 }, { -2, 5.2f, 2, 66, 56, 16 }, { 6, 0, 5, 0, 5, 18 }),
    artist("Nicki Minaj", "Snappy rap lead", "Fast compression and bright presence with a light double.",
           { 50, 38, -60, 116 }, { -2.1f, 4.7f, 4, 58, 59, 14 }, { 16, 5, 14, 2, 15, 35 }),
    artist("Cardi B", "Bold dry rap", "Solid center and forward mids for a mostly dry rap lead.",
           { 24, 61, -57, 93 }, { -.2f, 4.7f, 2.7f, 65, 57, 18 }, { 8, 1, 10, 0, 9, 24 }),
    artist("Megan Thee Stallion", "Strong center rap", "Keeps chest tone while pushing the words through heavy drums.",
           { 21, 65, -57, 86 }, { .6f, 4.1f, 2.5f, 63, 54, 16 }, { 8, 0, 8, 0, 8, 24 }),
    artist("Young Thug", "Slurred melodic trap", "Fast tuned transitions with a colorful stereo double and dark echo.",
           { 91, 13, -62, 95 }, { -.9f, 3.1f, 2.6f, 57, 44, 23 }, { 25, 12, 27, 3, 29, 59 }),
    artist("Gunna", "Smooth melodic trap", "A soft dark lead with fast tuning and a small rhythmic tail.",
           { 85, 19, -64, 78 }, { 1.4f, 1.9f, 1.1f, 55, 36, 13 }, { 14, 5, 18, 2, 19, 43 }),
    artist("Lil Baby", "Bright melodic rap", "Firm tuning and quick bright syllables with a narrow reverb tail.",
           { 88, 15, -60, 107 }, { -1.8f, 4.1f, 3.3f, 61, 52, 17 }, { 14, 6, 20, 3, 19, 41 }),
    artist("21 Savage", "Deep dry lead", "Centered low-mid weight and dry, clean gaps between phrases.",
           { 20, 62, -55, 61 }, { 1.9f, 2.8f, .7f, 63, 34, 16 }, { 3, 0, 8, 0, 7, 19 }),
    artist("Ken Carson", "Driven rage lead", "Hard tune, strong bite, and stereo doubles to sit above dense synths.",
           { 100, 6, -51, 134 }, { -3.7f, 6.4f, 2.8f, 68, 56, 38 }, { 27, 14, 22, 2, 23, 49 }),
    artist("Destroy Lonely", "Dark rage lead", "Fast pitch lock with a dark midrange, stereo movement, and short echo.",
           { 96, 8, -53, 112 }, { -.9f, 3.7f, -.3f, 65, 45, 31 }, { 32, 18, 25, 3, 27, 61 }),
    artist("Central Cee", "Tight drill rap", "Dry, sharp words with controlled low end and a restrained room.",
           { 21, 67, -56, 98 }, { -1.5f, 4.4f, 2.4f, 63, 51, 15 }, { 5, 0, 9, 0, 9, 22 }),
    artist("Lil Tecca", "Bright melodic pocket", "Fast tuning and a small, bright delay for quick melodic phrases.",
           { 89, 19, -63, 106 }, { -1.5f, 3.6f, 3.9f, 55, 49, 14 }, { 22, 9, 24, 3, 21, 48 }),
    artist("A$AP Rocky", "Textured rap lead", "A full lead with subtle drive, loose stereo movement, and a darker room.",
           { 37, 53, -65, 77 }, { 1.1f, 2.7f, 1.2f, 49, 36, 22 }, { 18, 8, 22, 3, 23, 55 }),
    artist("Juice WRLD", "Open melodic rap", "Fast emotional pitch transitions with audible doubles and a long echo.",
           { 90, 16, -64, 91 }, { -.4f, 3.1f, 3.5f, 57, 47, 15 }, { 25, 10, 29, 3, 32, 66 }),
    artist("Tyler, The Creator", "Warm textured rap", "Centered chest tone and warm grit with a subtle stereo effect.",
           { 28, 66, -67, 69 }, { 2.2f, 2.1f, .4f, 47, 35, 24 }, { 17, 7, 14, 0, 23, 48 }),
    artist("KATSEYE", "Glossy pop stack", "Shiny group-style layers with defined consonants and short stereo repeats.",
           { 71, 27, -67, 111 }, { -1.6f, 3.4f, 4.9f, 50, 57, 11 }, { 37, 13, 22, 2, 27, 54 }),
    artist("sombr", "Hazy indie lead", "Softened presence and wide, modulated trails for a close indie lead.",
           { 35, 62, -78, 90 }, { -.7f, .9f, 2.4f, 33, 39, 12 }, { 28, 19, 24, 3, 41, 75 })
}};

static juce::String searchable(juce::String text)
{
    const auto clean = text.toLowerCase().replaceCharacters(juce::String::fromUTF8("áàâäéèêëíìîïóòôöúùûüñ"),
                          "aaaaeeeeiiiioooouuuun").replaceCharacters(",./!?()-", "        ").retainCharacters(
                          "abcdefghijklmnopqrstuvwxyz0123456789# ");
    auto tokens = juce::StringArray::fromTokens(clean, " ", "");
    tokens.removeEmptyStrings();
    return tokens.joinIntoString(" ");
}

std::optional<Direction> interpretDirection(juce::String text)
{
    const auto words = " " + searchable(text) + " ";
    const auto has = [&] (juce::StringRef word) { return words.contains(" " + juce::String(word) + " "); };
    const auto clubReference = has("nokia");
    int index = -1;
    if (!clubReference)
    {
        auto artistName = juce::String();
        if (has("travis")) artistName = "Travis Scott";
        if (has("carti")) artistName = "Playboi Carti";
        if (has("weeknd")) artistName = "The Weeknd";
        if (has("uzi")) artistName = "Lil Uzi Vert";
        if (has("asap rocky")) artistName = "A$AP Rocky";
        if (has("huntrix")) artistName = "HUNTR/X";
        for (auto i = artistStart; i < static_cast<int>(presets.size()); ++i)
        {
            const auto& name = presets[static_cast<size_t>(i)].name;
            if (name.isNotEmpty() && (name == artistName || has(searchable(name))))
            {
                index = i;
                break;
            }
        }
    }
    if (clubReference) index = 4;
    else if (index >= artistStart) {}
    else if (has("telephone") || has("phone") || has("lofi") || has("lo fi") || has("radio")) index = 12;
    else if (has("ghost") || has("demon") || has("dark octave")) index = 13;
    else if (has("up octave") || has("high octave")) index = 15;
    else if (has("hard tune") || has("autotune") || has("locked")) index = 14;
    else if (has("melodic") || has("melodic rap")) index = 5;
    else if (has("gritty") || has("grit") || has("distorted")) index = 6;
    else if (has("deep") || has("baritone")) index = 7;
    else if (has("rap") || has("bars")) index = 4;
    else if (has("adlib") || has("ad lib") || has("adlibs")) index = 10;
    else if (has("backing") || has("stack")) index = 9;
    else if (has("slap") || has("slapback")) index = 11;
    else if (has("wide") || has("hook") || has("double")) index = 8;
    else if (has("rnb") || has("rb") || has("warm") || has("smooth")) index = 1;
    else if (has("indie") || has("intimate") || has("close")) index = 2;
    else if (has("high register") || has("soprano") || has("soften")) index = 3;
    else if (has("airy") || has("pop") || has("lead") || has("bright") ||
             has("dry") || has("reverb") || has("delay") || has("echo") || has("tuned") || has("washy")) index = 0;
    if (index < 0)
        return {};

    auto v = presets[static_cast<size_t>(index)].values;
    if (clubReference)
    {
        v[highPass] = 106;
        v[presence] = 4.3f;
        v[air] = 3.5f;
        v[comp] = 54;
        v[deEss] = 49;
        v[drive] = 16;
        v[doubleMix] = 18;
        v[echo] = 18;
        v[echoMs] = 91;
        v[feedback] = 8;
        v[reverb] = 7;
        v[room] = 21;
    }
    if (has("airy") || has("bright")) v[air] = juce::jmax(v[air], 5.5f);
    if (has("warm")) { v[body] += 1.5f; v[air] -= 1.5f; }
    if (has("wide")) v[doubleMix] = juce::jmax(v[doubleMix], 51.0f);
    if (has("tuned") || has("autotune") || has("auto tune")) v[tune] = juce::jmax(v[tune], 75.0f);
    if (has("hard tune") || has("hard autotune")) { v[tune] = 100; v[speed] = 3; }
    if (has("natural tune")) { v[tune] = 45; v[speed] = 55; }
    if (has("no autotune") || has("no tune")) v[tune] = 0.0f;
    if (has("delay") || has("echo")) { v[echo] = juce::jmax(v[echo], 28.0f); v[sync] = 3; }
    if (has("reverb") || has("washy")) v[reverb] = juce::jmax(v[reverb], 39.0f);
    if (has("dry") || has("no reverb")) v[reverb] = 0.0f;
    if (has("dry") || has("no delay")) v[echo] = 0.0f;
    const char* flatKeys[] { "c", "db", "d", "eb", "e", "f", "gb", "g", "ab", "a", "bb", "b" };
    const char* modeNames[] { "", "major", "minor", "harmonic minor" };
    for (int root = 0; root < keys.size(); ++root)
    {
        for (int mode = 1; mode <= 3; ++mode)
        {
            const auto ending = " " + juce::String(modeNames[mode]) + " ";
            if (words.contains(" in " + keys[root].toLowerCase() + ending) ||
                words.contains(" in " + juce::String(flatKeys[root]) + ending))
            {
                v[key] = static_cast<float>(root);
                v[scale] = static_cast<float>(mode);
                v[tune] = juce::jmax(v[tune], 42.0f);
            }
        }
    }
    const auto& source = presets[static_cast<size_t>(index)];
    return Direction { index, v, clubReference ? juce::String("Club Pocket")
                                              : (index >= artistStart ? source.name : juce::String("Custom Direction")),
        clubReference ? juce::String("Bright, close club-rap lead with a short stereo slap.")
                      : (index >= artistStart ? juce::String(source.description) : text.trim()) };
}
}
