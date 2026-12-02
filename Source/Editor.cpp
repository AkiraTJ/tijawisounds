#include "Editor.h"
#include <TijawiFonts.h>
#include <TijawiPortrait.h>
#include <cmath>
#include <unordered_map>

namespace takeform
{
namespace
{
// --- Palette -------------------------------------------------------------
const juce::Colour bg { 0xff0a0a0c };
const juce::Colour frameFill { 0xff0a0a0c };
const juce::Colour frameLine { 0xff232329 };
const juce::Colour surface { 0xff121216 };
const juce::Colour surfaceRaised { 0xff1a1a20 };
const juce::Colour surfaceSunken { 0xff0f0f12 };
const juce::Colour lineColour { 0xff24242b };
const juce::Colour lineBright { 0xff33333c };
const juce::Colour ink { 0xfff4f4f7 };
const juce::Colour muted { 0xffa0a0aa };
const juce::Colour dim { 0xff6c6c76 };
const juce::Colour violet { 0xff7c5cff };
const juce::Colour violetBright { 0xffa48dff };
const juce::Colour violetDeep { 0xff2b1d5e };
const juce::Colour warm { 0xffff5a24 };
const std::array groupColours { violetBright, violet, juce::Colour(0xff8f7bff),
                                juce::Colour(0xff6a4de0), juce::Colour(0xffc0aeff) };
const std::array<Control, 3> choices { sync, key, scale };
const std::array<std::vector<Control>, 4> pages {{
    { highPass, body, presence, air, deEss, gate, comp, drive, ceiling },
    { doubleMix, chorus, echo, echoMs, sync, feedback, reverb, room },
    { tune, speed, key, scale, shift }, {}
}};

// --- Layout --------------------------------------------------------------
// A single 24 px outer margin, a 16 px gutter between the three panels, and a
// 14 px vertical rhythm inside the main panel keep every edge aligned.
constexpr int panelX = 24, panelW = 1112;
constexpr int headerY = 24, headerH = 96;
constexpr int bodyY = 136, bodyH = 592;
constexpr int sidebarX = 24, sidebarW = 268;
constexpr int mainX = 308, mainW = 828;
constexpr int contentX = 324, contentW = 796;
constexpr int cardW = 148, cardH = 128, colGap = 14, rowGap = 14, colStep = cardW + colGap;
constexpr int gridY = 386;
constexpr int moduleY = 286, moduleH = 32, moduleCount = 7;
constexpr int moduleX = 362, moduleChipW = 96, moduleGap = 8;
constexpr int tabsY = 332, tabsH = 40;
constexpr int heroY = 152, heroH = 120;
constexpr int askY = 670, askH = 48;

juce::Rectangle<int> headerBounds() { return { panelX, headerY, panelW, headerH }; }
juce::Rectangle<int> sidebarBounds() { return { sidebarX, bodyY, sidebarW, bodyH }; }
juce::Rectangle<int> mainBounds() { return { mainX, bodyY, mainW, bodyH }; }
juce::Rectangle<int> heroBounds() { return { contentX, heroY, contentW, heroH }; }

juce::Rectangle<int> cardBounds(size_t n)
{
    return { contentX + static_cast<int>(n % 5) * colStep,
             gridY + static_cast<int>(n / 5) * (cardH + rowGap), cardW, cardH };
}

int moduleOffset() { return modules.size() > moduleCount ? (modules.size() - moduleCount) : 0; }
int moduleStart(int offset) { return offset == 0 ? 0 : static_cast<int>(modules.size()) - moduleCount; }

// --- Type ----------------------------------------------------------------
juce::Typeface::Ptr lightFace()
{
    static const auto face = juce::Typeface::createSystemTypefaceFor(
        TijawiFonts::NeueMachinaLight_otf, static_cast<size_t>(TijawiFonts::NeueMachinaLight_otfSize));
    return face;
}

juce::Typeface::Ptr regularFace()
{
    static const auto face = juce::Typeface::createSystemTypefaceFor(
        TijawiFonts::NeueMachinaRegular_otf, static_cast<size_t>(TijawiFonts::NeueMachinaRegular_otfSize));
    return face;
}

juce::Typeface::Ptr boldFace()
{
    static const auto face = juce::Typeface::createSystemTypefaceFor(
        TijawiFonts::NeueMachinaUltrabold_otf, static_cast<size_t>(TijawiFonts::NeueMachinaUltrabold_otfSize));
    return face;
}

enum class Weight { light, regular, bold };

juce::Font machina(float height, Weight weight = Weight::regular, float tracking = 0.0f)
{
    const auto face = weight == Weight::light ? lightFace()
                     : weight == Weight::bold ? boldFace() : regularFace();
    auto options = juce::FontOptions(face).withHeight(height);
    if (tracking != 0.0f)
        options = options.withKerningFactor(tracking);
    return juce::Font(options);
}

void write(juce::Graphics& g, const juce::String& value, juce::Rectangle<int> r, const juce::Font& font,
          juce::Colour colour, juce::Justification align = juce::Justification::centredLeft,
          int lines = 1, float minScale = .85f)
{
    g.setColour(colour);
    g.setFont(font);
    g.drawFittedText(value, r, align, lines, minScale);
}

void spaced(juce::Graphics& g, const juce::String& value, juce::Rectangle<int> r, float height,
            juce::Colour colour, Weight weight = Weight::light,
            juce::Justification align = juce::Justification::centredLeft, float tracking = .14f)
{
    write(g, value, r, machina(height, weight, tracking), colour, align);
}

void panel(juce::Graphics& g, juce::Rectangle<int> r, juce::Colour colour, float radius = 10.0f,
           juce::Colour border = lineColour)
{
    const auto face = r.toFloat();
    g.setGradientFill(juce::ColourGradient(colour.brighter(.012f), face.getTopLeft(),
                                           colour.darker(.06f), face.getBottomLeft(), false));
    g.fillRoundedRectangle(face, radius);
    g.setColour(border);
    g.drawRoundedRectangle(face.reduced(.5f), radius, 1.0f);
}

int presetGroup(int i) { return std::min(i / 4, artistGroup); }
int presetPage(int i) { return i >= artistStart ? (i - artistStart) / 4 : 0; }

juce::String trackNote(float midi)
{
    if (midi < 0) return "No note detected";
    const auto note = juce::roundToInt(midi);
    return keys[note % 12] + juce::String(note / 12 - 1);
}

juce::String initialsFor(const juce::String& name)
{
    juce::String initials;
    auto words = juce::StringArray::fromTokens(name, " ", "");
    for (const auto& word : words)
    {
        if (word.isNotEmpty()) initials += word[0];
        if (initials.length() == 2) break;
    }
    return initials.toUpperCase();
}

juce::String controlHint(Control control)
{
    switch (control)
    {
        case gate: return "Reduce audio below this level. Set to -80 dB to disable.";
        case tune: return "Built-in correction strength. Set to zero to bypass an external tune slot.";
        case speed: return "Lower times lock onto notes faster.";
        case shift: return "Transpose the audio in semitones.";
        case echoMs: return "Delay time in milliseconds when Delay Sync is Free.";
        case ceiling: return "Maximum processed sample peak.";
        default: return controls[control].name;
    }
}

// Cached per-size brushed-metal knob face. Rendering it pixel by pixel once keeps
// the conic sheen cheap even with a whole grid of knobs repainting.
const juce::Image& knobFace(int diameter)
{
    static std::unordered_map<int, juce::Image> cache;
    const auto size = juce::jmax(12, diameter);
    if (const auto found = cache.find(size); found != cache.end())
        return found->second;

    juce::Image face(juce::Image::ARGB, size, size, true);
    juce::Image::BitmapData pixels(face, juce::Image::BitmapData::writeOnly);
    const auto radius = static_cast<float>(size) * .5f;
    const auto centre = juce::Point<float>(radius, radius);

    for (int py = 0; py < size; ++py)
    {
        for (int px = 0; px < size; ++px)
        {
            const auto offset = juce::Point<float>(static_cast<float>(px) + .5f,
                                                   static_cast<float>(py) + .5f) - centre;
            const auto distance = offset.getDistanceFromOrigin();
            if (distance > radius + .5f)
                continue;

            const auto edge = juce::jlimit(0.0f, 1.0f, radius - distance + .5f);
            const auto t = juce::jlimit(0.0f, 1.0f, distance / radius);
            const auto a = std::atan2(offset.y, offset.x);

            const auto conic = .5f + .5f * std::sin(a * 2.0f - .9f);
            const auto streak = .5f + .5f * std::sin(a * 37.0f + std::sin(a * 7.0f) * 1.6f);
            auto level = .05f + conic * .40f + streak * .05f;
            level += .14f * std::exp(-std::pow((t - .78f) / .08f, 2.0f));
            level += .04f * std::exp(-std::pow((t - .10f) / .18f, 2.0f));
            level *= 1.0f - .60f * t * t * t;

            pixels.setPixelColour(px, py,
                juce::Colour::greyLevel(juce::jlimit(0.0f, 1.0f, level)).withAlpha(edge));
        }
    }

    return cache.emplace(size, std::move(face)).first->second;
}
}

// --- Look and feel -------------------------------------------------------
Editor::Style::Style()
{
    setColour(juce::TextButton::buttonColourId, surfaceRaised);
    setColour(juce::TextButton::buttonOnColourId, violet);
    setColour(juce::TextButton::textColourOffId, ink);
    setColour(juce::TextButton::textColourOnId, ink);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxTextColourId, ink);
    setColour(juce::Slider::textBoxHighlightColourId, violet.withAlpha(.4f));
    setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::TextEditor::focusedOutlineColourId, violet);
    setColour(juce::TextEditor::textColourId, ink);
    setColour(juce::TextEditor::highlightColourId, violet.withAlpha(.35f));
    setColour(juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::outlineColourId, lineColour);
    setColour(juce::ComboBox::textColourId, ink);
    setColour(juce::ComboBox::arrowColourId, muted);
    setColour(juce::Label::textColourId, ink);
    setColour(juce::PopupMenu::backgroundColourId, surfaceRaised);
    setColour(juce::PopupMenu::textColourId, ink);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, violet);
    setColour(juce::PopupMenu::highlightedTextColourId, ink);
    setColour(juce::TooltipWindow::backgroundColourId, surfaceRaised);
    setColour(juce::TooltipWindow::textColourId, ink);
    setColour(juce::TooltipWindow::outlineColourId, lineColour);
}

juce::Font Editor::Style::getTextButtonFont(juce::TextButton&, int height)
{
    return machina(height >= 30 ? 12.0f : 11.0f, Weight::regular);
}

juce::Font Editor::Style::getComboBoxFont(juce::ComboBox&)
{
    return machina(11.5f, Weight::regular);
}

juce::Font Editor::Style::getPopupMenuFont()
{
    return machina(12.0f, Weight::regular);
}

int Editor::Style::getDefaultScrollbarWidth()
{
    return 6;
}

void Editor::Style::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                         bool highlighted, bool down)
{
    auto area = b.getLocalBounds().toFloat().reduced(.75f);
    const auto role = b.getProperties()[juce::Identifier("role")].toString();
    const auto on = b.getToggleState();
    const auto alpha = b.isEnabled() ? 1.0f : .35f;

    if (role == "chevron-left" || role == "chevron-right")
    {
        if (highlighted && b.isEnabled())
        {
            g.setColour(juce::Colours::white.withAlpha(.05f));
            g.fillRoundedRectangle(area, 7.0f);
        }
        const auto c = area.getCentre();
        const auto d = juce::jmax(4.0f, area.getHeight() * .17f);
        juce::Path chevron;
        if (role == "chevron-left")
        {
            chevron.startNewSubPath(c.x + d * .55f, c.y - d);
            chevron.lineTo(c.x - d * .55f, c.y);
            chevron.lineTo(c.x + d * .55f, c.y + d);
        }
        else
        {
            chevron.startNewSubPath(c.x - d * .55f, c.y - d);
            chevron.lineTo(c.x + d * .55f, c.y);
            chevron.lineTo(c.x - d * .55f, c.y + d);
        }
        g.setColour((highlighted ? ink : muted).withMultipliedAlpha(alpha));
        g.strokePath(chevron, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }

    if (role == "group")
    {
        // Collection name only: the chevrons either side do the switching.
        return;
    }

    if (role == "tab")
    {
        auto cell = area.reduced(4.0f);
        if (on)
        {
            g.setColour(juce::Colours::white.withAlpha(.035f));
            g.fillRoundedRectangle(cell, 8.0f);
            g.setColour(violetBright);
            const auto underline = juce::Rectangle<float>(cell.getWidth() - 56.0f, 2.0f)
                                       .withCentre({ cell.getCentreX(), cell.getBottom() - 1.5f });
            g.fillRoundedRectangle(underline, 1.0f);
        }
        else if (highlighted)
        {
            g.setColour(juce::Colours::white.withAlpha(.03f));
            g.fillRoundedRectangle(cell, 8.0f);
        }
        return;
    }

    if (role == "module")
    {
        if (on)
        {
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff453091), area.getTopLeft(),
                                                   juce::Colour(0xff2a1a60), area.getBottomLeft(), false));
            g.fillRoundedRectangle(area, 8.0f);
            g.setColour(violetBright.withAlpha(.55f));
            g.drawRoundedRectangle(area.reduced(.5f), 8.0f, 1.0f);
            g.setColour(juce::Colours::white.withAlpha(.10f));
            g.drawHorizontalLine(juce::roundToInt(area.getY() + 1.5f), area.getX() + 8.0f, area.getRight() - 8.0f);
        }
        else
        {
            g.setColour(surface);
            g.fillRoundedRectangle(area, 8.0f);
            g.setColour(lineColour);
            g.drawRoundedRectangle(area.reduced(.5f), 8.0f, 1.0f);
        }
        if (highlighted)
        {
            g.setColour(juce::Colours::white.withAlpha(.05f));
            g.fillRoundedRectangle(area, 8.0f);
        }
        return;
    }

    if (role == "segment")
    {
        if (on)
        {
            g.setColour(surfaceRaised);
            g.fillRoundedRectangle(area, 7.0f);
            g.setColour(lineBright);
            g.drawRoundedRectangle(area.reduced(.5f), 7.0f, 1.0f);
        }
        else if (highlighted)
        {
            g.setColour(juce::Colours::white.withAlpha(.035f));
            g.fillRoundedRectangle(area, 7.0f);
        }
        return;
    }

    const auto primary = role == "primary";
    const auto secondary = role == "secondary";
    auto top = primary ? violet : secondary ? juce::Colour(0xff241a44) : surfaceRaised;
    auto bottom = primary ? juce::Colour(0xff5b3fd6) : secondary ? juce::Colour(0xff1b1336)
                                                                 : surfaceRaised.darker(.16f);
    if (down)
    {
        top = top.darker(.12f);
        bottom = bottom.darker(.12f);
    }
    else if (highlighted)
    {
        top = top.brighter(.07f);
        bottom = bottom.brighter(.04f);
    }

    g.setGradientFill(juce::ColourGradient(top.withMultipliedAlpha(alpha), area.getTopLeft(),
                                           bottom.withMultipliedAlpha(alpha), area.getBottomLeft(), false));
    g.fillRoundedRectangle(area, 8.0f);
    g.setColour((primary ? violetBright.withAlpha(.6f)
                         : secondary ? juce::Colour(0xff3d2b70) : lineBright).withMultipliedAlpha(alpha));
    g.drawRoundedRectangle(area.reduced(.5f), 8.0f, 1.0f);
}

void Editor::Style::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float position,
                                     float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(w), static_cast<float>(h));
    const auto diameter = juce::jmin(bounds.getWidth(), bounds.getHeight());
    if (diameter < 8.0f)
        return;

    const auto centre = bounds.getCentre();
    const auto radius = diameter * .5f;
    const auto angle = startAngle + position * (endAngle - startAngle);
    const auto alpha = slider.isEnabled() ? 1.0f : .35f;
    constexpr auto twoPi = juce::MathConstants<float>::twoPi;

    // Dark plate the whole mechanism sits on.
    const auto plate = juce::Rectangle<float>(diameter, diameter).withCentre(centre);
    juce::ColourGradient plateGrad(juce::Colour(0xff1f1f26), plate.getTopLeft(),
                                   juce::Colour(0xff060608), plate.getBottomRight(), true);
    plateGrad.addColour(.55f, juce::Colour(0xff101015));
    g.setGradientFill(plateGrad);
    g.fillEllipse(plate);
    g.setColour(juce::Colour(0xff37373f).withMultipliedAlpha(alpha));
    g.drawEllipse(plate.reduced(.5f), 1.0f);

    // Outer dotted ring with a live orange indicator dot.
    const auto dots = 30;
    const auto dotRing = radius * .82f;
    const auto dotSize = juce::jmax(1.4f, diameter * .026f);
    auto normalised = std::fmod(angle, twoPi);
    if (normalised < 0.0f)
        normalised += twoPi;
    const auto activeDot = juce::roundToInt(normalised / twoPi * static_cast<float>(dots)) % dots;
    for (int i = 0; i < dots; ++i)
    {
        const auto a = twoPi * static_cast<float>(i) / static_cast<float>(dots);
        const auto p = centre.getPointOnCircumference(dotRing, a);
        if (i == activeDot)
        {
            g.setColour(warm.withAlpha(.26f * alpha));
            g.fillEllipse(juce::Rectangle<float>(dotSize * 2.9f, dotSize * 2.9f).withCentre(p));
            g.setColour(warm.withAlpha(alpha));
            g.fillEllipse(juce::Rectangle<float>(dotSize * 1.6f, dotSize * 1.6f).withCentre(p));
        }
        else
        {
            g.setColour(juce::Colour(0xff8a8a96).withAlpha(.5f * alpha));
            g.fillEllipse(juce::Rectangle<float>(dotSize, dotSize).withCentre(p));
        }
    }

    // Beveled metal rim between the dots and the face.
    const auto rimOuter = radius * .72f;
    const auto rimInner = radius * .585f;
    {
        juce::ColourGradient rim(juce::Colour(0xffbcbcc8).withMultipliedAlpha(alpha),
                                 plate.getTopLeft().translated(plate.getWidth() * .18f,
                                                               plate.getHeight() * .18f),
                                 juce::Colour(0xff1b1b21).withMultipliedAlpha(alpha),
                                 plate.getBottomRight().translated(-plate.getWidth() * .14f,
                                                                   -plate.getHeight() * .14f),
                                 false);
        rim.addColour(.35f, juce::Colour(0xff70707c).withMultipliedAlpha(alpha));
        rim.addColour(.64f, juce::Colour(0xff2c2c34).withMultipliedAlpha(alpha));
        g.setGradientFill(rim);
        g.fillEllipse(juce::Rectangle<float>(rimOuter * 2.0f, rimOuter * 2.0f).withCentre(centre));
    }
    g.setColour(juce::Colours::white.withAlpha(.10f * alpha));
    g.drawEllipse(juce::Rectangle<float>(rimOuter * 2.0f, rimOuter * 2.0f).withCentre(centre), 1.0f);
    g.setColour(juce::Colours::black.withAlpha(.55f * alpha));
    g.drawEllipse(juce::Rectangle<float>(rimInner * 2.0f + 1.0f, rimInner * 2.0f + 1.0f).withCentre(centre),
                  1.5f);

    // Brushed / conic-metal inner disc.
    const auto faceRadius = radius * .57f;
    const auto face = juce::Rectangle<float>(faceRadius * 2.0f, faceRadius * 2.0f).withCentre(centre);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(alpha);
    g.drawImage(knobFace(juce::roundToInt(faceRadius * 2.0f)), face);
    g.setOpacity(1.0f);
    g.setColour(juce::Colour(0xff050507).withAlpha(.85f * alpha));
    g.drawEllipse(face.reduced(.5f), 1.0f);

    // Orange pointer dash inside the disc.
    const auto dashInner = faceRadius * .60f;
    const auto dashOuter = faceRadius * .93f;
    const auto dashWidth = juce::jmax(1.8f, diameter * .028f);
    const auto dashStart = centre.getPointOnCircumference(dashInner, angle);
    const auto dashEnd = centre.getPointOnCircumference(dashOuter, angle);
    g.setColour(warm.withAlpha(.20f * alpha));
    g.drawLine(juce::Line<float>(dashStart, dashEnd), dashWidth * 2.6f);
    g.setColour(warm.withAlpha(alpha));
    g.drawLine(juce::Line<float>(dashStart, dashEnd), dashWidth);
}

void Editor::Style::drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                                 int, int, int, int, juce::ComboBox& box)
{
    auto area = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(.75f);
    g.setColour(surfaceSunken);
    g.fillRoundedRectangle(area, 8.0f);
    g.setColour(box.hasKeyboardFocus(false) ? violet.withAlpha(.85f) : lineColour);
    g.drawRoundedRectangle(area, 8.0f, 1.0f);

    const auto arrow = juce::Rectangle<float>(area.getRight() - 20.0f, area.getCentreY() - 2.0f, 9.0f, 5.0f);
    juce::Path chevron;
    chevron.startNewSubPath(arrow.getX(), arrow.getY());
    chevron.lineTo(arrow.getCentreX(), arrow.getY() + 4.5f);
    chevron.lineTo(arrow.getRight(), arrow.getY());
    g.setColour(isButtonDown ? violetBright : muted);
    g.strokePath(chevron, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void Editor::Style::drawLabel(juce::Graphics& g, juce::Label& label)
{
    if (auto* slider = dynamic_cast<juce::Slider*>(label.getParentComponent()))
    {
        write(g, label.getText(), label.getLocalBounds(), machina(11.0f, Weight::regular),
             slider->isEnabled() ? ink : dim, juce::Justification::centred, 1, .90f);
        return;
    }
    juce::LookAndFeel_V4::drawLabel(g, label);
}

void Editor::Style::fillTextEditorBackground(juce::Graphics& g, int width, int height, juce::TextEditor&)
{
    auto area = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(.75f);
    g.setColour(surfaceSunken);
    g.fillRoundedRectangle(area, 8.0f);
}

void Editor::Style::drawTextEditorOutline(juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    if (!editor.isEnabled()) return;
    auto area = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(.75f);
    const auto focused = editor.hasKeyboardFocus(false);
    g.setColour(focused ? violet.withAlpha(.85f) : lineColour);
    g.drawRoundedRectangle(area, 8.0f, focused ? 1.4f : 1.0f);
}

// --- Preset list ---------------------------------------------------------
int Editor::PresetListModel::getNumRows()
{
    return owner != nullptr ? owner->listCount() : 0;
}

void Editor::PresetListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height,
                                               bool selected)
{
    if (owner == nullptr) return;
    const auto program = owner->programForRow(row);
    if (!juce::isPositiveAndBelow(program, static_cast<int>(presets.size()))) return;
    const auto& preset = presets[static_cast<size_t>(program)];
    const auto accent = groupColours[static_cast<size_t>(presetGroup(program))];
    const auto active = program == owner->processor.getCurrentProgram();
    const auto face = juce::Rectangle<float>(2.0f, 3.0f, static_cast<float>(width - 8),
                                             static_cast<float>(height - 6));

    if (active)
    {
        g.setGradientFill(juce::ColourGradient(violet.withAlpha(.16f), face.getTopLeft(),
                                               juce::Colour(0xff151519), face.getBottomRight(), false));
        g.fillRoundedRectangle(face, 9.0f);
        g.setColour(violet.withAlpha(.9f));
    }
    else
    {
        g.setColour(selected ? surfaceRaised : juce::Colour(0xff18181c));
        g.fillRoundedRectangle(face, 9.0f);
        g.setColour(selected ? lineBright : lineColour);
    }
    g.drawRoundedRectangle(face.reduced(.5f), 9.0f, 1.0f);

    const auto tile = juce::Rectangle<float>(face.getX() + 6.0f, face.getCentreY() - 21.0f,
                                             42.0f, 42.0f);
    g.setGradientFill(juce::ColourGradient(accent.withAlpha(active ? .55f : .34f), tile.getTopLeft(),
                                           juce::Colour(0xff0d0d11), tile.getBottomRight(), false));
    g.fillRoundedRectangle(tile, 8.0f);
    g.setColour(juce::Colours::white.withAlpha(.06f));
    g.drawRoundedRectangle(tile.reduced(.5f), 8.0f, 1.0f);
    write(g, initialsFor(preset.name), tile.toNearestInt(), machina(15.0f, Weight::bold),
         ink.withAlpha(.94f), juce::Justification::centred);

    write(g, preset.name,
         juce::Rectangle<int>(static_cast<int>(tile.getRight()) + 12, static_cast<int>(face.getY()),
                              static_cast<int>(face.getRight() - tile.getRight()) - 24,
                              static_cast<int>(face.getHeight())),
         machina(14.0f, Weight::regular), ink, juce::Justification::centredRight, 1, .82f);
}

void Editor::PresetListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    if (owner == nullptr) return;
    const auto program = owner->programForRow(row);
    if (!juce::isPositiveAndBelow(program, static_cast<int>(presets.size()))) return;
    owner->processor.setCurrentProgram(program);
    owner->refreshPreset();
    owner->status.setText("Loaded " + owner->processor.getPresetName() + ".", juce::dontSendNotification);
}

// --- Setup ---------------------------------------------------------------
Editor::Editor(Processor& p) : AudioProcessorEditor(p), processor(p)
{
    setLookAndFeel(&style);
    setOpaque(true);
    portrait = juce::ImageCache::getFromMemory(TijawiPortrait::miniportrait_png,
                                               TijawiPortrait::miniportrait_pngSize);
    for (size_t i = 0; i < bypass; ++i)
    {
        if (std::find(choices.begin(), choices.end(), i) != choices.end()) continue;
        const auto& spec = controls[i];
        auto& knob = sliders[i];
        knob.setTitle(spec.name);
        knob.setTooltip(controlHint(static_cast<Control>(i)));
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 82, 17);
        knob.setDoubleClickReturnValue(true, spec.initial);
        addChildComponent(knob);
        sliderLinks[i] = std::make_unique<Attachment::SliderAttachment>(p.state, spec.id, knob);
    }
    for (size_t i = 0; i < choices.size(); ++i)
    {
        auto& box = choiceBoxes[i];
        const auto control = choices[i];
        const auto& list = control == sync ? divisions : (control == key ? keys : scales);
        box.setTitle(controls[control].name);
        box.addItemList(list, 1);
        addChildComponent(box);
        choiceLinks[i] = std::make_unique<Attachment::ComboBoxAttachment>(p.state, controls[control].id, box);
    }
    for (size_t i = 0; i < categoryButtons.size(); ++i)
    {
        auto& button = categoryButtons[i];
        button.setButtonText(groups[i]);
        button.onClick = [this, i] { selectGroup(static_cast<int>(i), i == artistGroup ? artistBank : 0); };
        button.setVisible(false);
        addChildComponent(button);
    }
    presetModel.owner = this;
    presetList.setModel(&presetModel);
    presetList.setRowHeight(56);
    presetList.setMultipleSelectionEnabled(false);
    presetList.setOutlineThickness(0);
    presetList.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    presetList.setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    presetList.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, lineBright);
    presetList.getVerticalScrollBar().setColour(juce::ScrollBar::trackColourId,
                                                 juce::Colours::transparentBlack);
    addAndMakeVisible(presetList);
    const char* pageNames[] { "Tones & Dynamics", "Width & Space", "Pitch / Auto-Tune", "VST3 Rack" };
    for (size_t i = 0; i < pageButtons.size(); ++i)
    {
        auto& button = pageButtons[i];
        button.setButtonText(pageNames[i]);
        button.getProperties().set(juce::Identifier("role"), "tab");
        button.setColour(juce::TextButton::textColourOffId, muted);
        button.setColour(juce::TextButton::textColourOnId, ink);
        button.onClick = [this, i] { selectPage(static_cast<int>(i)); };
        addAndMakeVisible(button);
    }
    for (size_t i = 0; i < modules.size(); ++i)
    {
        auto& button = moduleButtons[i];
        button.setButtonText(modules[i].label);
        button.setClickingTogglesState(true);
        button.getProperties().set(juce::Identifier("role"), "module");
        button.setColour(juce::TextButton::textColourOffId, muted);
        button.setColour(juce::TextButton::textColourOnId, ink);
        button.setTooltip("Toggle " + juce::String(modules[i].label));
        moduleLinks[i] = std::make_unique<Attachment::ButtonAttachment>(p.state, controls[modules[i].enabled].id, button);
        addAndMakeVisible(button);
    }
    groupButton.setButtonText(groups[group]);
    groupButton.getProperties().set(juce::Identifier("role"), "group");
    groupButton.setColour(juce::TextButton::textColourOffId, ink);
    groupButton.setTooltip("Current collection");
    groupButton.setInterceptsMouseClicks(false, false);
    modulePrev.getProperties().set(juce::Identifier("role"), "chevron-left");
    moduleNext.getProperties().set(juce::Identifier("role"), "chevron-right");
    prevArtists.getProperties().set(juce::Identifier("role"), "chevron-left");
    nextArtists.getProperties().set(juce::Identifier("role"), "chevron-right");
    modulePrev.setTooltip("More modules");
    moduleNext.setTooltip("More modules");
    modulePrev.onClick = [this]
    {
        moduleBank = juce::jmax(0, moduleBank - 1);
        layoutModules();
        repaint(mainBounds());
    };
    moduleNext.onClick = [this]
    {
        moduleBank = juce::jmin(1, moduleBank + 1);
        layoutModules();
        repaint(mainBounds());
    };
    for (auto* b : { &groupButton, &modulePrev, &moduleNext }) addAndMakeVisible(b);
    for (size_t i = 0; i < rackCards.size(); ++i)
    {
        auto& card = rackCards[i];
        card.select.onClick = [this, i] { rackMenu(i); };
        card.edit.onClick = [this, i]
        {
            if (!processor.showRackEditor(i))
                status.setText("This VST3 has no editor available.", juce::dontSendNotification);
        };
        card.power.onClick = [this, i]
        {
            processor.setRackEnabled(i, !processor.rackInfo(i).enabled);
            refreshRack();
        };
        for (auto* b : { &card.select, &card.edit, &card.power }) addChildComponent(*b);
    }
    useAntares.onClick = [this] { useAutoTune(); };
    prevArtists.onClick = [this]
    {
        selectGroup((group + static_cast<int>(groups.size()) - 1) % static_cast<int>(groups.size()), 0);
    };
    nextArtists.onClick = [this]
    {
        selectGroup((group + 1) % static_cast<int>(groups.size()), 0);
    };
    prevArtists.setTooltip("Previous collection");
    nextArtists.setTooltip("Next collection");
    const auto setDry = [this] (bool dry)
    {
        auto* parameter = processor.getBypassParameter();
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(dry ? 1.0f : 0.0f);
        parameter->endChangeGesture();
        refreshPreset();
    };
    wetButton.onClick = [setDry] { setDry(false); };
    dryButton.onClick = [setDry] { setDry(true); };
    wetButton.setTooltip("Listen to the processed vocal");
    dryButton.setTooltip("Compare the latency-aligned dry vocal");
    for (auto* b : { &wetButton, &dryButton })
    {
        b->getProperties().set(juce::Identifier("role"), "segment");
        b->setColour(juce::TextButton::textColourOffId, muted);
        b->setColour(juce::TextButton::textColourOnId, ink);
    }
    loadButton.onClick = [this] { choosePresetFile(false); };
    saveButton.onClick = [this] { choosePresetFile(true); };
    for (auto* b : { &loadButton, &saveButton })
    {
        b->getProperties().set(juce::Identifier("role"), "secondary");
        b->setColour(juce::TextButton::textColourOffId, juce::Colour(0xffd8ccff));
        b->setColour(juce::TextButton::textColourOnId, juce::Colour(0xffd8ccff));
    }
    directionButton.onClick = [this] { useDirection(); };
    directionButton.getProperties().set(juce::Identifier("role"), "primary");
    directionButton.setColour(juce::TextButton::textColourOffId, ink);
    directionButton.setColour(juce::TextButton::textColourOnId, ink);
    for (auto* button : { &wetButton, &dryButton, &loadButton, &saveButton, &directionButton, &prevArtists, &nextArtists, &useAntares })
        addAndMakeVisible(button);
    direction.setTitle("Describe a vocal sound");
    direction.setTextToShowWhenEmpty("Try Yeat, Travis Scott, or Drake in NOKIA", dim);
    direction.setFont(machina(12.0f, Weight::light));
    direction.setInputRestrictions(100);
    direction.setIndents(14, 6);
    direction.onReturnKey = [this] { useDirection(); };
    addAndMakeVisible(direction);
    status.setFont(machina(10.5f, Weight::light));
    status.setColour(juce::Label::textColourId, muted);
    status.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(status);

    setSize(1160, 752);
    selectPage(0);
    refreshPreset();
    startTimerHz(24);
}

Editor::~Editor()
{
    stopTimer();
    processor.closeRackEditors();
    setLookAndFeel(nullptr);
}

int Editor::listStart() const
{
    return group == artistGroup ? artistStart : group * 4;
}

int Editor::listCount() const
{
    return group == artistGroup ? artistCount : 4;
}

int Editor::programForRow(int row) const
{
    return listStart() + row;
}

void Editor::selectGroup(int next, int nextArtistBank)
{
    group = juce::jlimit(0, static_cast<int>(groups.size()) - 1, next);
    artistBank = nextArtistBank;
    for (size_t i = 0; i < categoryButtons.size(); ++i)
        categoryButtons[i].setToggleState(static_cast<int>(i) == group, juce::dontSendNotification);
    groupButton.setButtonText(groups[group]);
    prevArtists.setEnabled(true);
    nextArtists.setEnabled(true);
    presetList.updateContent();
    const auto row = processor.getCurrentProgram() - listStart();
    if (juce::isPositiveAndBelow(row, listCount()))
    {
        presetList.selectRow(row, true);
        presetList.scrollToEnsureRowIsOnscreen(row);
    }
    else
    {
        presetList.deselectAllRows();
    }
    repaint(sidebarBounds());
}

void Editor::selectPage(int next)
{
    page = next;
    for (size_t i = 0; i < pageButtons.size(); ++i)
        pageButtons[i].setToggleState(static_cast<int>(i) == page, juce::dontSendNotification);
    for (auto& slider : sliders) slider.setVisible(false);
    for (auto& box : choiceBoxes) box.setVisible(false);
    for (auto& card : rackCards)
        for (auto* button : { &card.select, &card.edit, &card.power }) button->setVisible(page == 3);
    useAntares.setVisible(page == 2);
    if (page == 3) refreshRack();
    for (const auto control : { input, output, mix }) sliders[control].setVisible(true);
    const auto& current = pages[static_cast<size_t>(page)];
    for (size_t i = 0; i < current.size(); ++i)
    {
        const auto control = current[i];
        const auto r = cardBounds(i);
        const auto it = std::find(choices.begin(), choices.end(), control);
        if (it == choices.end())
        {
            sliders[control].setBounds(r.getX() + 16, r.getY() + 32, 116, 92);
            sliders[control].setVisible(true);
        }
        else
        {
            auto& box = choiceBoxes[static_cast<size_t>(it - choices.begin())];
            box.setBounds(r.getX() + 14, r.getY() + 52, 120, 34);
            box.setVisible(true);
        }
    }
    repaint(mainBounds());
}

void Editor::layoutModules()
{
    const auto start = moduleStart(moduleBank);
    for (size_t i = 0; i < moduleButtons.size(); ++i)
    {
        const auto slot = static_cast<int>(i) - start;
        const auto shown = slot >= 0 && slot < moduleCount;
        moduleButtons[i].setVisible(shown);
        if (shown)
            moduleButtons[i].setBounds(moduleX + slot * (moduleChipW + moduleGap), moduleY,
                                       moduleChipW, moduleH);
    }
    modulePrev.setEnabled(moduleBank > 0);
    moduleNext.setEnabled(moduleBank < 1 && moduleOffset() > 0);
}

void Editor::openGroupMenu()
{
    juce::PopupMenu menu;
    for (size_t i = 0; i < groups.size(); ++i)
        menu.addItem(static_cast<int>(i) + 1, groups[i], true, static_cast<int>(i) == group);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&groupButton).withMinimumWidth(150),
        [safe = juce::Component::SafePointer<Editor>(this)](int picked)
        {
            if (safe != nullptr && picked > 0) safe->selectGroup(picked - 1, 0);
        });
}

void Editor::refreshPreset()
{
    const auto newProgram = processor.getCurrentProgram();
    if (newProgram != lastProgram)
    {
        lastProgram = newProgram;
        selectGroup(presetGroup(newProgram), presetPage(newProgram));
    }
    title = processor.getPresetName();
    detail = processor.getPresetDetail();
    isDry = processor.getBypassParameter()->getValue() > .5f;
    dryButton.setToggleState(isDry, juce::dontSendNotification);
    wetButton.setToggleState(!isDry, juce::dontSendNotification);
    repaint(heroBounds());
}

void Editor::timerCallback()
{
    meters = processor.getMeters();
    refreshPreset();
    if (page == 3) refreshRack();
}

void Editor::useDirection()
{
    if (processor.applyDirection(direction.getText()))
    {
        status.setText("Loaded " + processor.getPresetName() + ".", juce::dontSendNotification);
        refreshPreset();
    }
    else
        status.setText("Try Yeat, Drake in NOKIA, or a style like airy pop with delay.", juce::dontSendNotification);
}

void Editor::refreshRack()
{
    for (size_t i = 0; i < rackCards.size(); ++i)
    {
        auto& card = rackCards[i];
        const auto info = processor.rackInfo(i);
        const auto name = info.name.isEmpty() ? juce::String("Choose VST3")
                                             : (info.loaded ? info.name : "Missing " + info.name);
        card.select.setButtonText(name);
        card.select.setTooltip(name);
        card.edit.setEnabled(info.loaded);
        card.power.setEnabled(info.loaded);
        card.power.setButtonText(info.noOutput ? "Silent" : (info.enabled ? "On" : "Off"));
        card.power.setTooltip(info.noOutput ? "This plugin is receiving signal and producing silence. Click to bypass."
                                           : "Switch this plugin on or off");
        card.power.setToggleState(info.loaded && info.enabled, juce::dontSendNotification);
    }
    const auto message = processor.rackStatus();
    if (message != rackNotice)
    {
        rackNotice = message;
        if (message.isNotEmpty()) status.setText(message, juce::dontSendNotification);
    }
}

void Editor::rackMenu(size_t i)
{
    const auto plugins = Rack::installedEffects();
    juce::PopupMenu menu, installed;
    menu.addItem(1, "Browse for VST3");
    if (processor.rackInfo(i).name.isNotEmpty()) menu.addItem(2, "Remove from slot");
    for (int p = 0; p < plugins.size(); ++p)
        installed.addItem(p + 100, plugins[p].getFileNameWithoutExtension());
    if (!plugins.isEmpty())
    {
        menu.addSeparator();
        menu.addSubMenu("Installed VST3s", installed);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&rackCards[i].select),
        [safe = juce::Component::SafePointer<Editor>(this), i, plugins](int picked)
    {
        if (safe == nullptr) return;
        if (picked == 1) safe->chooseRackFile(i);
        else if (picked == 2)
        {
            safe->processor.removeRackPlugin(i);
            safe->refreshRack();
            safe->status.setText("Slot cleared.", juce::dontSendNotification);
        }
        else if (juce::isPositiveAndBelow(picked - 100, plugins.size())) safe->loadRackFile(i, plugins[picked - 100]);
    });
}

void Editor::chooseRackFile(size_t i)
{
    const auto programs = juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory);
    const auto path = programs.getChildFile("Common Files").getChildFile("VST3");
    fileChooser = std::make_unique<juce::FileChooser>("Choose a VST3 audio effect", path, "*.vst3", false);
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles |
                             juce::FileBrowserComponent::canSelectDirectories,
        [safe = juce::Component::SafePointer<Editor>(this), i](const juce::FileChooser& chooser)
    {
        if (safe != nullptr && chooser.getResult() != juce::File()) safe->loadRackFile(i, chooser.getResult());
    });
}

void Editor::loadRackFile(size_t i, const juce::File& file)
{
    const auto result = processor.loadRackPlugin(i, file);
    status.setText(result.wasOk() ? "Loaded " + processor.rackInfo(i).name + "." : result.getErrorMessage(),
                   juce::dontSendNotification);
    refreshRack();
    repaint(mainBounds());
}

void Editor::useAutoTune()
{
    const auto plugins = Rack::installedEffects();
    for (const auto& plugin : plugins)
    {
        if (plugin.getFileNameWithoutExtension().equalsIgnoreCase("Auto-Tune Pro"))
        {
            loadRackFile(Rack::tuner, plugin);
            return;
        }
    }
    chooseRackFile(Rack::tuner);
}

void Editor::choosePresetFile(bool save)
{
    auto start = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    if (save) start = start.getChildFile(juce::File::createLegalFileName(title) + ".takeform");
    fileChooser = std::make_unique<juce::FileChooser>(save ? "Save vocal preset" : "Load vocal preset", start, "*.takeform");
    const auto mode = juce::FileBrowserComponent::canSelectFiles | (save
        ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
        : juce::FileBrowserComponent::openMode);
    fileChooser->launchAsync(mode, [safe = juce::Component::SafePointer<Editor>(this), save] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr) return;
        auto target = chooser.getResult();
        if (target == juce::File()) return;
        const auto result = save ? safe->processor.savePreset(target.withFileExtension(".takeform"))
                                 : safe->processor.loadPreset(target);
        safe->status.setText(result.wasOk() ? (save ? "Preset saved." : "Preset loaded.") : result.getErrorMessage(),
                             juce::dontSendNotification);
        safe->refreshPreset();
    });
}

void Editor::resized()
{
    // Header --------------------------------------------------------------
    const int knobCentres[] { 900, 988, 1076 };
    for (int i = 0; i < 3; ++i)
        sliders[static_cast<size_t>(input + i)].setBounds(knobCentres[i] - 45, 42, 90, 74);
    wetButton.setBounds(662, 56, 84, 32);
    dryButton.setBounds(748, 56, 82, 32);

    // Sidebar -------------------------------------------------------------
    prevArtists.setBounds(40, 188, 28, 32);
    groupButton.setBounds(72, 188, 172, 32);
    nextArtists.setBounds(248, 188, 28, 32);
    presetList.setBounds(40, 242, 236, 414);
    loadButton.setBounds(40, 668, 112, 44);
    saveButton.setBounds(164, 668, 112, 44);

    // Tabs and modules ----------------------------------------------------
    layoutModules();
    for (size_t i = 0; i < pageButtons.size(); ++i)
        pageButtons[i].setBounds(contentX + static_cast<int>(i) * 199, tabsY, 199, tabsH);
    modulePrev.setBounds(contentX, moduleY, 28, moduleH);
    moduleNext.setBounds(contentX + contentW - 28, moduleY, 28, moduleH);

    // Rack cards ----------------------------------------------------------
    for (size_t i = 0; i < rackCards.size(); ++i)
    {
        const auto r = cardBounds(i);
        auto& card = rackCards[i];
        card.select.setBounds(r.getX() + 12, r.getY() + 40, r.getWidth() - 24, 30);
        card.edit.setBounds(r.getX() + 12, r.getY() + 78, 62, 26);
        card.power.setBounds(r.getX() + 74, r.getY() + 78, 62, 26);
    }
    const auto info = juce::Rectangle<int>(contentX, gridY + cardH + rowGap, contentW, cardH);
    useAntares.setBounds(info.getRight() - 220, info.getY() + 58, 196, 34);

    // Ask bar -------------------------------------------------------------
    direction.setBounds(contentX + 16, 690, contentW - 132, 26);
    directionButton.setBounds(contentX + contentW - 100, 688, 84, 28);
    status.setBounds(700, 676, contentW - 376, 12);
}

void Editor::drawMeter(juce::Graphics& g, juce::Rectangle<int> bounds, const char* name, float value,
                       float fraction, juce::Colour colour)
{
    spaced(g, name, bounds.withHeight(12), 10.5f, ink.withAlpha(.82f), Weight::light,
           juce::Justification::centredLeft, .06f);

    const auto bar = juce::Rectangle<float>(static_cast<float>(bounds.getX()),
                                            static_cast<float>(bounds.getY() + 17),
                                            static_cast<float>(bounds.getWidth() - 50), 2.0f);
    g.setColour(juce::Colours::white.withAlpha(.22f));
    g.fillRect(bar);
    const auto filled = juce::jlimit(0.0f, 1.0f, fraction);
    if (filled > .001f)
    {
        g.setColour(colour);
        g.fillRect(bar.withWidth(bar.getWidth() * filled));
    }

    const auto reading = value <= -70 ? juce::String("-inf") : juce::String(value, 1) + " dB";
    write(g, reading, { bounds.getRight() - 46, bounds.getY() + 10, 46, 16 },
         machina(10.5f, Weight::regular), ink.withAlpha(.9f), juce::Justification::centredRight);
}

void Editor::paint(juce::Graphics& g)
{
    g.fillAll(bg);

    // Separate panels -----------------------------------------------------
    panel(g, headerBounds(), juce::Colour(0xff151519), 14.0f);
    panel(g, sidebarBounds(), juce::Colour(0xff151519), 14.0f);
    panel(g, mainBounds(), juce::Colour(0xff121215), 14.0f);

    // Header --------------------------------------------------------------
    // Bare line-art face: no plate, no ring, just the mark on the panel.
    const auto logo = juce::Rectangle<int>(48, 40, 64, 64);
    if (portrait.isValid())
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(portrait, logo.getX(), logo.getY(), logo.getWidth(), logo.getHeight(),
                    0, 0, portrait.getWidth(), portrait.getHeight(), false);
    }

    {
        auto mark = machina(36.0f, Weight::bold);
        const juce::String nameA("Tijawi"), nameB("Sounds");
        const auto widthA = mark.getStringWidthFloat(nameA);
        g.setFont(mark);
        g.setColour(ink);
        g.drawText(nameA, juce::Rectangle<int>(128, 24, 320, 96), juce::Justification::centredLeft, false);
        g.setColour(violetBright);
        g.drawText(nameB, juce::Rectangle<int>(128 + juce::roundToInt(widthA), 24, 320, 96),
                   juce::Justification::centredLeft, false);
    }

    panel(g, { 660, 54, 172, 36 }, surfaceSunken, 9.0f);
    const char* knobLabels[] { "Input", "Output", "Mix" };
    for (int i = 0; i < 3; ++i)
        spaced(g, knobLabels[i], { 900 + i * 88 - 45, 28, 90, 12 }, 9.5f, muted, Weight::light,
               juce::Justification::centred, .08f);

    // Sidebar -------------------------------------------------------------
    write(g, "Preset Library", { 40, 152, 236, 24 }, machina(19.0f, Weight::regular), ink,
         juce::Justification::centred);
    g.setColour(lineColour);
    g.drawHorizontalLine(232, 40.0f, 276.0f);

    // Hero ----------------------------------------------------------------
    const auto hero = heroBounds().toFloat();
    {
        juce::ColourGradient gradient(juce::Colour(0xff150e28), hero.getTopLeft(),
                                      juce::Colour(0xff241a45), hero.getTopRight(), false);
        gradient.addColour(.22f, juce::Colour(0xff141540));
        gradient.addColour(.45f, juce::Colour(0xff0f368f));
        gradient.addColour(.62f, juce::Colour(0xff0d55c0));
        gradient.addColour(.80f, juce::Colour(0xff123f96));
        g.setGradientFill(gradient);
        g.fillRoundedRectangle(hero, 10.0f);

        juce::Path clip;
        clip.addRoundedRectangle(hero, 10.0f);
        const juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(clip);

        juce::ColourGradient purpleGlow(juce::Colour(0x668a4fd0),
                                        juce::Point<float>(hero.getX() + hero.getWidth() * .12f,
                                                           hero.getBottom()),
                                        juce::Colour(0x008a4fd0),
                                        juce::Point<float>(hero.getX() + hero.getWidth() * .67f,
                                                           hero.getBottom()),
                                        true);
        g.setGradientFill(purpleGlow);
        g.fillRect(hero);

        juce::ColourGradient blueGlow(juce::Colour(0x442f7fe8),
                                      juce::Point<float>(hero.getX() + hero.getWidth() * .58f,
                                                         hero.getY() + hero.getHeight() * .30f),
                                      juce::Colour(0x002f7fe8),
                                      juce::Point<float>(hero.getX() + hero.getWidth() * 1.08f,
                                                         hero.getY() + hero.getHeight() * .30f),
                                      true);
        g.setGradientFill(blueGlow);
        g.fillRect(hero);
    }
    g.setColour(juce::Colours::white.withAlpha(.10f));
    g.drawRoundedRectangle(hero.reduced(.5f), 10.0f, 1.0f);

    spaced(g, "Current Preset", { 340, 160, 300, 12 }, 10.0f, muted.withAlpha(.72f), Weight::light,
           juce::Justification::centredLeft, .08f);
    write(g, title, { 338, 168, 480, 58 }, machina(40.0f, Weight::light), ink,
         juce::Justification::centredLeft, 1, .78f);

    const auto inputDb = juce::Decibels::gainToDecibels(meters.inputPeak, -85.0f);
    const auto outputDb = juce::Decibels::gainToDecibels(meters.outputPeak, -85.0f);
    drawMeter(g, { 876, 160, 228, 30 }, "In", inputDb, (inputDb + 58) / 58, warm);
    drawMeter(g, { 876, 192, 228, 30 }, "Out", outputDb, (outputDb + 58) / 58, warm);
    drawMeter(g, { 876, 224, 228, 30 }, "GR", meters.reduction, meters.reduction / 18,
              juce::Colour(0xffffa24a));

    // Tabs ----------------------------------------------------------------
    panel(g, { contentX, tabsY, contentW, tabsH }, surfaceSunken, 9.0f);

    // Parameter cards -----------------------------------------------------
    const auto& current = pages[static_cast<size_t>(page)];
    for (size_t i = 0; i < current.size(); ++i)
    {
        const auto r = cardBounds(i);
        panel(g, r, juce::Colour(0xff18181c), 10.0f);
        const auto& spec = controls[current[i]];
        write(g, spec.name, { r.getX() + 14, r.getY() + 10, r.getWidth() - 28, 18 },
             machina(14.0f, Weight::regular), ink);
        if (juce::String(spec.unit).isNotEmpty())
            write(g, spec.unit, { r.getX() + 14, r.getY() + 26, r.getWidth() - 28, 11 },
                 machina(9.0f, Weight::light), dim);
    }

    if (page == 2)
    {
        const auto info = juce::Rectangle<int>(contentX, gridY + cardH + rowGap, contentW, cardH);
        panel(g, info, juce::Colour(0xff18181c), 12.0f);
        const auto engine = processor.rackInfo(Rack::tuner);
        write(g, engine.loaded && engine.enabled ? engine.name : "Built-in Vocal Tuning",
             { info.getX() + 24, info.getY() + 22, 540, 24 }, machina(15.0f, Weight::bold), ink);
        spaced(g, engine.loaded && engine.enabled ? "External Tune Slot" : "Built-in Engine",
               { info.getX() + 24, info.getY() + 50, 300, 12 }, 9.0f, violetBright,
               Weight::regular, juce::Justification::centredLeft, .10f);
        write(g, "Set the key and scale to match the song. Use a fast Retune for hard note transitions.",
             { info.getX() + 24, info.getY() + 74, 500, 18 }, machina(10.5f, Weight::light), muted);
        spaced(g, "Detected", { info.getRight() - 220, info.getY() + 24, 70, 12 }, 9.0f, dim,
               Weight::light, juce::Justification::centredLeft, .08f);
        write(g, trackNote(meters.detectedNote),
             { info.getRight() - 140, info.getY() + 20, 116, 18 }, machina(11.5f, Weight::regular),
             violetBright, juce::Justification::centredRight);
    }

    if (page == 3)
    {
        const char* stages[] { "Tune Slot", "Input FX 1", "Input FX 2", "Output FX 1", "Output FX 2",
                               "Output FX 3", "Output FX 4", "Output FX 5", "Output FX 6", "Output FX 7" };
        for (size_t i = 0; i < rackCards.size(); ++i)
        {
            const auto r = cardBounds(i);
            panel(g, r, juce::Colour(0xff18181c), 10.0f);
            write(g, stages[i], { r.getX() + 10, r.getY() + 10, r.getWidth() - 20, 16 },
                 machina(11.0f, Weight::regular),
                 i < Rack::beforeCount ? violetBright : muted, juce::Justification::centred);
        }
    }

    // Ask bar -------------------------------------------------------------
    panel(g, { contentX, askY, contentW, askH }, juce::Colour(0xff18181c), 10.0f);
    spaced(g, "Ask Tijawi", { contentX + 16, askY + 6, 200, 12 }, 9.0f, dim, Weight::light,
           juce::Justification::centredLeft, .10f);
}
}
