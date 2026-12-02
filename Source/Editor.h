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
        juce::Font getComboBoxFont(juce::ComboBox&) override;
        juce::Font getPopupMenuFont() override;
        int getDefaultScrollbarWidth() override;
        void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&,
                                  bool highlighted, bool down) override;
        void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
        void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
        void drawLabel(juce::Graphics&, juce::Label&) override;
        void fillTextEditorBackground(juce::Graphics&, int, int, juce::TextEditor&) override;
        void drawTextEditorOutline(juce::Graphics&, int, int, juce::TextEditor&) override;
    };

    struct PresetListModel final : juce::ListBoxModel
    {
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
        Editor* owner = nullptr;
    };
    struct RackCard
    {
        juce::TextButton select { "Choose VST3" }, edit { "Edit" }, power { "On" };
    };

    void timerCallback() override;
    void selectGroup(int, int artistBank = 0);
    void selectPage(int);
    void refreshPreset();
    int listStart() const;
    int listCount() const;
    int programForRow(int row) const;
    void refreshRack();
    void openGroupMenu();
    void layoutModules();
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
    PresetListModel presetModel;
    juce::ListBox presetList { "Presets", &presetModel };
    std::array<juce::TextButton, 4> pageButtons;
    std::array<juce::TextButton, modules.size()> moduleButtons;
    std::array<std::unique_ptr<Attachment::ButtonAttachment>, modules.size()> moduleLinks;
    std::array<RackCard, Rack::count> rackCards;
    juce::TextButton groupButton, modulePrev, moduleNext;
    juce::TextButton prevArtists, nextArtists, useAntares { "Use installed Auto-Tune Pro" };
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
    int group = artistGroup, artistBank = 0, page = 0, lastProgram = -1, moduleBank = 0;
    bool isDry = false;
};
}
