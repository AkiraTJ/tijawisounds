#include "Editor.h"
#include <TijawiPortrait.h>

namespace takeform
{
namespace
{
const juce::Colour background { 0xff1a1423 }, panel { 0xff241934 }, tile { 0xff352345 };
const juce::Colour lineColour { 0xff5a426b }, ink { 0xfffaf0ff }, muted { 0xffc8b6d7 };
const juce::Colour accentPink { 0xffec9dff }, lilac { 0xffc6a5ff }, amber { 0xffffc695 };
const std::array groupColours { lilac, amber, juce::Colour(0xffa9baff), juce::Colour(0xffeea6f3), accentPink };
const std::array<Control, 3> choices { sync, key, scale };
const std::array<std::vector<Control>, 4> pages {{
    { highPass, body, presence, air, deEss, gate, comp, drive, ceiling },
    { doubleMix, chorus, echo, echoMs, sync, feedback, reverb, room },
    { tune, speed, key, scale, shift }, {}
}};

juce::Font font(float size, bool bold = false)
{
    return juce::Font(juce::FontOptions("Segoe UI", size,
                                       bold ? juce::Font::bold : juce::Font::plain));
}

void label(juce::Graphics& g, juce::String text, juce::Rectangle<int> r, float size, juce::Colour colour,
           bool bold = false, juce::Justification align = juce::Justification::centredLeft)
{
    g.setColour(colour);
    g.setFont(font(size, bold));
    g.drawFittedText(text, r, align, 1, .85f);
}

void surface(juce::Graphics& g, juce::Rectangle<int> r, juce::Colour colour, float radius = 12.0f)
{
    const auto face = r.toFloat();
    g.setGradientFill(juce::ColourGradient(colour.brighter(.075f), face.getTopLeft(),
                                           colour.darker(.16f), face.getBottomLeft(), false));
    g.fillRoundedRectangle(face, radius);
    g.setColour(lineColour);
    g.drawRoundedRectangle(r.toFloat().reduced(.5f), radius, 1);
}

juce::Rectangle<int> controlBounds(size_t n)
{
    return { 273 + static_cast<int>(n % 5) * 174, 403 + static_cast<int>(n / 5) * 109, 164, 100 };
}

int presetGroup(int i) { return std::min(i / 4, artistGroup); }
int presetPage(int i) { return i >= artistStart ? (i - artistStart) / 4 : 0; }

juce::String trackNote(float midi)
{
    if (midi < 0) return "No note detected";
    const auto note = juce::roundToInt(midi);
    return keys[note % 12] + juce::String(note / 12 - 1);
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
}

Editor::Style::Style()
{
    setColour(juce::TextButton::buttonColourId, tile);
    setColour(juce::TextButton::buttonOnColourId, accentPink);
    setColour(juce::TextButton::textColourOffId, ink);
    setColour(juce::TextButton::textColourOnId, background);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxTextColourId, ink);
    setColour(juce::Slider::textBoxHighlightColourId, accentPink.withAlpha(.4f));
    setColour(juce::TextEditor::backgroundColourId, background);
    setColour(juce::TextEditor::outlineColourId, lineColour);
    setColour(juce::TextEditor::focusedOutlineColourId, accentPink);
    setColour(juce::TextEditor::textColourId, ink);
    setColour(juce::TextEditor::highlightColourId, accentPink.withAlpha(.3f));
    setColour(juce::ComboBox::backgroundColourId, background);
    setColour(juce::ComboBox::outlineColourId, lineColour);
    setColour(juce::ComboBox::textColourId, ink);
    setColour(juce::ComboBox::arrowColourId, accentPink);
    setColour(juce::PopupMenu::backgroundColourId, tile);
    setColour(juce::PopupMenu::textColourId, ink);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accentPink);
    setColour(juce::PopupMenu::highlightedTextColourId, background);
    setColour(juce::TooltipWindow::backgroundColourId, tile);
    setColour(juce::TooltipWindow::textColourId, ink);
    setColour(juce::TooltipWindow::outlineColourId, lineColour);
}

juce::Font Editor::Style::getTextButtonFont(juce::TextButton&, int height)
{
    return font(height > 30 ? 14.0f : 12.5f, true);
}

void Editor::Style::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& colour,
                                         bool highlighted, bool down)
{
    auto area = b.getLocalBounds().toFloat().reduced(.75f);
    g.setColour(down ? colour.darker(.18f) : (highlighted ? colour.brighter(.13f) : colour));
    g.fillRoundedRectangle(area, 7.0f);
    g.setColour(b.hasKeyboardFocus(false) ? accentPink : (b.getToggleState() ? colour : lineColour));
    g.drawRoundedRectangle(area, 7.0f, 1.0f);
}

void Editor::Style::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float position,
                                     float startAngle, float endAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                         static_cast<float>(w), static_cast<float>(h));
    auto centre = bounds.getCentre();
    const auto radius = std::min(bounds.getWidth(), bounds.getHeight()) * .42f;
    const auto angle = startAngle + position * (endAngle - startAngle);
    juce::Path ring;
    ring.addCentredArc(centre.x, centre.y, radius, radius, 0, startAngle, endAngle, true);
    g.setColour(lineColour);
    g.strokePath(ring, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (position > .001f)
    {
        juce::Path value;
        value.addCentredArc(centre.x, centre.y, radius, radius, 0, startAngle, angle, true);
        g.setColour(accentPink);
        g.strokePath(value, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const auto wheel = juce::Rectangle<float>(radius * 1.54f, radius * 1.54f).withCentre(centre);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff927fa6), wheel.getTopLeft(),
                                           juce::Colour(0xff30213b), wheel.getBottomRight(), false));
    g.fillEllipse(wheel);
    g.setColour(lineColour.brighter(.16f));
    g.drawEllipse(wheel, 1.0f);
    auto dot = centre.getPointOnCircumference(radius * .52f, angle);
    g.setColour(ink);
    g.fillEllipse(juce::Rectangle<float>(4.0f, 4.0f).withCentre(dot));
}

void Editor::PresetButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{
    const auto& preset = presets[static_cast<size_t>(index)];
    const auto accent = groupColours[static_cast<size_t>(presetGroup(index))];
    auto r = getLocalBounds().reduced(1);
    g.setColour(active ? accent.withAlpha(.10f) : (highlighted || down ? tile : panel));
    g.fillRoundedRectangle(r.toFloat(), 8);
    g.setColour(active || hasKeyboardFocus(false) ? accent.withAlpha(.9f) : lineColour);
    g.drawRoundedRectangle(r.toFloat().reduced(.5f), 8, 1);
    g.setColour(accent.withAlpha(active ? 1.0f : .73f));
    g.fillRoundedRectangle(13.0f, 13.0f, 3.0f, static_cast<float>(r.getHeight() - 25), 1.5f);
    label(g, preset.name, r.withTrimmedLeft(25).withTrimmedTop(7).withHeight(23), 15.5f, ink, true);
    label(g, preset.hint, r.withTrimmedLeft(25).withTrimmedTop(30).withHeight(17), 12.5f, muted);
}

Editor::Editor(Processor& p) : AudioProcessorEditor(p), processor(p)
{
    setLookAndFeel(&style);
    setOpaque(true);
    portrait = juce::ImageCache::getFromMemory(TijawiPortrait::Portrait_png, TijawiPortrait::Portrait_pngSize);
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
        addAndMakeVisible(button);
    }
    for (size_t i = 0; i < presetButtons.size(); ++i)
    {
        auto& preset = presetButtons[i];
        preset.onClick = [this, i]
        {
            processor.setCurrentProgram(presetButtons[i].index);
            refreshPreset();
            status.setText("Loaded " + processor.getPresetName() + ".", juce::dontSendNotification);
        };
        addAndMakeVisible(preset);
    }
    const char* pageNames[] { "Tone & dynamics", "Width & space", "Pitch / Auto-Tune", "VST3 rack" };
    for (size_t i = 0; i < pageButtons.size(); ++i)
    {
        auto& button = pageButtons[i];
        button.setButtonText(pageNames[i]);
        button.onClick = [this, i] { selectPage(static_cast<int>(i)); };
        addAndMakeVisible(button);
    }
    for (size_t i = 0; i < modules.size(); ++i)
    {
        auto& button = moduleButtons[i];
        button.setButtonText(modules[i].label);
        button.setClickingTogglesState(true);
        button.setTooltip("Toggle " + juce::String(modules[i].label));
        moduleLinks[i] = std::make_unique<Attachment::ButtonAttachment>(p.state, controls[modules[i].enabled].id, button);
        addAndMakeVisible(button);
    }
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
    prevArtists.onClick = [this] { selectGroup(artistGroup, (artistBank + artistPageCount - 1) % artistPageCount); };
    nextArtists.onClick = [this] { selectGroup(artistGroup, (artistBank + 1) % artistPageCount); };
    prevArtists.setTooltip("Previous artist presets");
    nextArtists.setTooltip("Next artist presets");
    std::array<int, artistCount> sortedArtists {};
    for (size_t i = 0; i < sortedArtists.size(); ++i) sortedArtists[i] = artistStart + static_cast<int>(i);
    std::sort(sortedArtists.begin(), sortedArtists.end(), [] (int a, int b)
    {
        return presets[static_cast<size_t>(a)].name.compareIgnoreCase(presets[static_cast<size_t>(b)].name) < 0;
    });
    artistPicker.setTextWhenNothingSelected("Browse all artists");
    artistPicker.setTitle("Browse all artists");
    for (const auto i : sortedArtists) artistPicker.addItem(presets[static_cast<size_t>(i)].name, i + 1);
    artistPicker.onChange = [this]
    {
        const auto i = artistPicker.getSelectedId() - 1;
        if (i < artistStart) return;
        processor.setCurrentProgram(i);
        selectGroup(artistGroup, presetPage(i));
        refreshPreset();
        status.setText("Loaded " + processor.getPresetName() + ".", juce::dontSendNotification);
    };
    addAndMakeVisible(artistPicker);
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
    loadButton.onClick = [this] { choosePresetFile(false); };
    saveButton.onClick = [this] { choosePresetFile(true); };
    directionButton.onClick = [this] { useDirection(); };
    directionButton.setColour(juce::TextButton::buttonColourId, accentPink);
    directionButton.setColour(juce::TextButton::textColourOffId, background);
    for (auto* button : { &wetButton, &dryButton, &loadButton, &saveButton, &directionButton, &prevArtists, &nextArtists, &useAntares })
        addAndMakeVisible(button);
    direction.setTitle("Describe a vocal sound");
    direction.setTextToShowWhenEmpty("Try Yeat, Travis Scott, or Drake in NOKIA", muted);
    direction.setFont(font(14));
    direction.setInputRestrictions(100);
    direction.setIndents(12, 1);
    direction.onReturnKey = [this] { useDirection(); };
    addAndMakeVisible(direction);
    status.setFont(font(12.5f));
    status.setColour(juce::Label::textColourId, muted);
    addAndMakeVisible(status);

    setSize(1160, 752);
    selectPage(0);
    refreshPreset();
    if (processor.getCurrentProgram() == 0) selectGroup(artistGroup);
    startTimerHz(24);
}

Editor::~Editor()
{
    stopTimer();
    processor.closeRackEditors();
    setLookAndFeel(nullptr);
}

void Editor::selectGroup(int next, int nextArtistBank)
{
    group = next;
    if (group == artistGroup) artistBank = nextArtistBank;
    for (size_t i = 0; i < categoryButtons.size(); ++i)
    {
        categoryButtons[i].setToggleState(static_cast<int>(i) == group, juce::dontSendNotification);
    }
    for (size_t i = 0; i < presetButtons.size(); ++i)
    {
        auto& button = presetButtons[i];
        button.index = group * 4 + static_cast<int>(i) + (group == artistGroup ? 4 * artistBank : 0);
        button.setVisible(juce::isPositiveAndBelow(button.index, static_cast<int>(presets.size())));
        if (!button.isVisible()) continue;
        const auto& preset = presets[static_cast<size_t>(button.index)];
        button.active = button.index == processor.getCurrentProgram() && processor.getPresetName() == preset.name;
        button.setButtonText(preset.name);
        button.setTooltip(preset.description);
        button.repaint();
    }
    prevArtists.setVisible(group == artistGroup);
    nextArtists.setVisible(group == artistGroup);
    artistPicker.setVisible(group == artistGroup);
    repaint(18, 105, 236, 520);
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
        auto r = controlBounds(i);
        const auto it = std::find(choices.begin(), choices.end(), control);
        if (it == choices.end())
        {
            sliders[control].setBounds(r.withTrimmedTop(28).withSizeKeepingCentre(90, 70));
            sliders[control].setVisible(true);
        }
        else
        {
            auto& box = choiceBoxes[static_cast<size_t>(it - choices.begin())];
            box.setBounds(r.withTrimmedTop(15).withSizeKeepingCentre(118, 28));
            box.setVisible(true);
        }
    }
    repaint(270, 395, 875, 224);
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
    for (auto& button : presetButtons)
    {
        if (!button.isVisible()) continue;
        const auto active = button.index == newProgram && title == presets[static_cast<size_t>(button.index)].name;
        if (button.active != active)
        {
            button.active = active;
            button.repaint();
        }
    }
    isDry = processor.getBypassParameter()->getValue() > .5f;
    dryButton.setToggleState(isDry, juce::dontSendNotification);
    wetButton.setToggleState(!isDry, juce::dontSendNotification);
    repaint(270, 86, 888, 216);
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
    repaint(270, 395, 875, 224);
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
    for (size_t i = 0; i < 4; ++i)
        categoryButtons[i].setBounds(43 + static_cast<int>(i % 2) * 96, 188 + static_cast<int>(i / 2) * 33, 90, 28);
    categoryButtons[artistGroup].setBounds(43, 142, 186, 36);
    for (size_t i = 0; i < presetButtons.size(); ++i)
        presetButtons[i].setBounds(37, 276 + static_cast<int>(i) * 61, 198, 54);
    prevArtists.setBounds(43, 530, 37, 30);
    nextArtists.setBounds(192, 530, 37, 30);
    artistPicker.setBounds(43, 574, 186, 33);
    for (size_t i = 0; i < pageButtons.size(); ++i)
        pageButtons[i].setBounds(273 + static_cast<int>(i) * 217, 358, 208, 33);
    for (size_t i = 0; i < moduleButtons.size(); ++i)
        moduleButtons[i].setBounds(273 + static_cast<int>(i) * 79, 315, 73, 30);
    for (size_t i = 0; i < rackCards.size(); ++i)
    {
        const auto r = controlBounds(i);
        auto& card = rackCards[i];
        card.select.setBounds(r.getX() + 9, r.getY() + 32, r.getWidth() - 18, 26);
        card.edit.setBounds(r.getX() + 9, r.getY() + 64, 70, 25);
        card.power.setBounds(r.getX() + 85, r.getY() + 64, 70, 25);
    }
    useAntares.setBounds(891, 535, 228, 36);
    loadButton.setBounds(43, 677, 90, 35);
    saveButton.setBounds(139, 677, 90, 35);
    wetButton.setBounds(944, 34, 106, 32);
    dryButton.setBounds(1058, 34, 64, 32);
    sliders[input].setBounds(507, 24, 66, 50);
    sliders[output].setBounds(652, 24, 66, 50);
    sliders[mix].setBounds(797, 24, 66, 50);
    direction.setBounds(294, 670, 723, 31);
    directionButton.setBounds(1029, 670, 91, 31);
    status.setBounds(291, 705, 827, 18);
}

void Editor::drawMeter(juce::Graphics& g, juce::Rectangle<int> bounds, const char* name, float value,
                       float fraction, juce::Colour colour)
{
    label(g, name, bounds.withHeight(13), 11, muted, true);
    const auto reading = value <= -70 ? juce::String("-inf") : juce::String(value, 1) + " dB";
    label(g, reading, bounds.withHeight(13), 11, ink, false, juce::Justification::centredRight);
    const auto bar = bounds.withTrimmedTop(17).withHeight(4).toFloat();
    g.setColour(lineColour);
    g.fillRoundedRectangle(bar, 2);
    g.setColour(colour);
    g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * juce::jlimit(0.0f, 1.0f, fraction)), 2);
}

void Editor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff0e0a14));
    surface(g, getLocalBounds().reduced(5), juce::Colour(0xff3a2949), 22);
    surface(g, getLocalBounds().reduced(12), background, 16);
    surface(g, { 20, 20, 1121, 61 }, juce::Colour(0xff372743), 12);
    g.setColour(ink);
    g.setFont(juce::Font(juce::FontOptions("Segoe UI Semibold", 37.0f, juce::Font::plain).withKerningFactor(.016f)));
    g.drawText("tijawisounds", juce::Rectangle<int>(49, 23, 365, 53), juce::Justification::centredLeft);
    label(g, "Input", { 465, 35, 40, 20 }, 13, muted, true);
    label(g, "Output", { 602, 35, 48, 20 }, 13, muted, true);
    label(g, "Mix", { 762, 35, 34, 20 }, 13, muted, true);
    g.setColour(lineColour);
    g.drawVerticalLine(426, 33, 68);
    g.drawVerticalLine(906, 33, 68);

    surface(g, { 20, 93, 232, 637 }, panel);
    label(g, "Preset library", { 42, 108, 191, 28 }, 23, ink, true);
    g.setColour(lineColour);
    g.drawHorizontalLine(655, 42, 231);
    if (group == artistGroup)
        label(g, juce::String(artistBank + 1) + " / " + juce::String(artistPageCount),
              { 85, 532, 101, 27 }, 14, lilac, true, juce::Justification::centred);

    const juce::Rectangle<int> hero { 269, 93, 872, 205 };
    surface(g, hero, juce::Colour(0xff45235b), 14);
    const auto screen = juce::Rectangle<int>(281, 105, 657, 181);
    const auto screenF = screen.toFloat();
    juce::ColourGradient light(juce::Colour(0xff673880), screenF.getTopLeft(),
                               juce::Colour(0xff170c26), screenF.getBottomRight(), false);
    light.addColour(.6, juce::Colour(0xff311846));
    g.setGradientFill(light);
    g.fillRoundedRectangle(screenF, 9);
    g.setColour(juce::Colour(0xffb267d0).withAlpha(.42f));
    g.drawRoundedRectangle(screenF, 9, 1);
    {
        const juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(screen.reduced(8));
        g.setColour(juce::Colours::white.withAlpha(.032f));
        for (int y = screen.getY() + 4; y < screen.getBottom(); y += 4)
            g.drawHorizontalLine(y, static_cast<float>(screen.getX()), static_cast<float>(screen.getRight()));
    }
    const auto accent = groupColours[static_cast<size_t>(presetGroup(juce::jmax(0, lastProgram)))];
    label(g, lastProgram >= artistStart ? "ARTIST PRESET" : "CURRENT PRESET",
          { 306, 125, 256, 18 }, 13.5f, accent, true);
    label(g, title, { 303, 148, 406, 60 }, 52, ink, true);
    g.setColour(muted);
    g.setFont(font(15));
    g.drawFittedText(detail, { 308, 222, 379, 42 }, juce::Justification::topLeft, 2, .88f);
    g.setColour(accent.withAlpha(.28f));
    g.drawVerticalLine(712, 122, 268);
    const auto inputDb = juce::Decibels::gainToDecibels(meters.inputPeak, -85.0f);
    const auto outputDb = juce::Decibels::gainToDecibels(meters.outputPeak, -85.0f);
    drawMeter(g, { 733, 127, 182, 22 }, "IN", inputDb, (inputDb + 58) / 58, accentPink);
    drawMeter(g, { 733, 158, 182, 22 }, "OUT", outputDb, (outputDb + 58) / 58, accentPink);
    drawMeter(g, { 733, 189, 182, 22 }, "GAIN REDUCTION", meters.reduction, meters.reduction / 18, amber);
    label(g, "PITCH", { 733, 235, 62, 20 }, 11, muted, true);
    label(g, trackNote(meters.detectedNote), { 790, 235, 125, 20 }, 12, lilac, true, juce::Justification::centredRight);

    surface(g, { 951, 105, 177, 181 }, juce::Colour(0xff352441), 9);
    if (portrait.isValid())
    {
        const auto aperture = juce::Rectangle<int>(961, 115, 157, 139);
        juce::Path clip;
        clip.addRoundedRectangle(aperture.toFloat(), 6);
        const juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(clip);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(portrait, aperture.getX(), aperture.getY(), aperture.getWidth(), aperture.getHeight(),
                    50, 55, 928, 820);
    }
    label(g, "TIJAWI", { 961, 258, 157, 19 }, 12.5f, accentPink, true, juce::Justification::centred);

    const auto& current = pages[static_cast<size_t>(page)];
    for (size_t i = 0; i < current.size(); ++i)
    {
        const auto r = controlBounds(i);
        surface(g, r, panel, 9);
        const auto& spec = controls[current[i]];
        const auto name = juce::String(spec.name) + (juce::String(spec.unit).isEmpty() ? "" : "  " + juce::String(spec.unit));
        label(g, name, r.withTrimmedTop(7).withHeight(20), 13.5f, ink, true,
              juce::Justification::centred);
    }
    if (page == 2)
    {
        surface(g, { 273, 512, 860, 100 }, panel, 9);
        const auto engine = processor.rackInfo(Rack::tuner);
        label(g, engine.loaded && engine.enabled ? engine.name + "  /  External tune slot" : "Built-in vocal tuning",
              { 296, 530, 568, 23 }, 17, ink, true);
        label(g, "Set the key and scale to match the song. Use a fast Retune for hard note transitions.",
              { 296, 564, 579, 22 }, 13.5f, muted);
    }
    if (page == 3)
    {
        const char* stages[] { "Tune slot", "Input FX 1", "Input FX 2", "Output FX 1", "Output FX 2",
                                 "Output FX 3", "Output FX 4", "Output FX 5", "Output FX 6", "Output FX 7" };
        for (size_t i = 0; i < rackCards.size(); ++i)
        {
            const auto r = controlBounds(i);
            surface(g, r, panel, 9);
            label(g, stages[i], r.withTrimmedTop(7).withHeight(18), 13.5f,
                  i < Rack::beforeCount ? accentPink : muted, true, juce::Justification::centred);
        }
    }
    surface(g, { 269, 625, 872, 105 }, juce::Colour(0xff3b2350));
    label(g, "Ask Tijawi", { 296, 637, 607, 24 }, 20, ink, true);
}
}
