#pragma once

#include "Processor.h"

namespace takeform
{
class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Style final : juce::LookAndFeel_V4
    {
        Style();
        juce::Font getTextButtonFont(juce::TextButton&, int) override;
        void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&,
                                  bool highlighted, bool down) override;
        void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    };

    struct PresetButton final : juce::Button
    {
        PresetButton() : juce::Button("Preset") {}
        int index = 0;
        bool active = false;
        void paintButton(juce::Graphics&, bool highlighted, bool down) override;
    };
    struct RackCard
    {
        juce::TextButton select { "Choose VST3" }, edit { "Edit" }, power { "On" };
    };

    void timerCallback() override;
    void selectGroup(int, int artistBank = 0);
    void selectPage(int);
    void refreshPreset();
    void refreshRack();
    void rackMenu(size_t);
    void chooseRackFile(size_t);
    void loadRackFile(size_t, const juce::File&);
    void useAutoTune();
    void useDirection();
    void choosePresetFile(bool save);
    void drawMeter(juce::Graphics&, juce::Rectangle<int>, const char*, float, float, juce::Colour);

    using Attachment = juce::AudioProcessorValueTreeState;
    Processor& processor;
    Style style;
    juce::TooltipWindow tooltips { this, 600 };
    std::array<juce::TextButton, groups.size()> categoryButtons;
    std::array<PresetButton, 4> presetButtons;
    std::array<juce::TextButton, 4> pageButtons;
    std::array<juce::TextButton, modules.size()> moduleButtons;
    std::array<std::unique_ptr<Attachment::ButtonAttachment>, modules.size()> moduleLinks;
    std::array<RackCard, Rack::count> rackCards;
    juce::TextButton prevArtists { "<" }, nextArtists { ">" }, useAntares { "Use installed Auto-Tune Pro" };
    juce::ComboBox artistPicker;
    juce::TextButton loadButton { "Load" }, saveButton { "Save" }, wetButton { "Processed" }, dryButton { "Dry" };
    juce::TextButton directionButton { "Send" };
    juce::TextEditor direction;
    juce::Label status;
    std::array<juce::Slider, controlCount> sliders;
    std::array<std::unique_ptr<Attachment::SliderAttachment>, controlCount> sliderLinks;
    std::array<juce::ComboBox, 3> choiceBoxes;
    std::array<std::unique_ptr<Attachment::ComboBoxAttachment>, 3> choiceLinks;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::Image portrait;
    juce::String title, detail, rackNotice;
    MeterValues meters;
    int group = artistGroup, artistBank = 0, page = 0, lastProgram = -1;
    bool isDry = false;
};
}
