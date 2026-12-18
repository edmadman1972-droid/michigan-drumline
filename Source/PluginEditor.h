#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace mdcol {
const juce::Colour bg { 0xff1a1722 }, panel { 0xff16161e }, gold { 0xffffc83c }, cream { 0xfff5f0e1 },
                   dim { 0xffaaa596 }, maroon { 0xff3c121e }, red { 0xffc8283c };
}

class MichiganLook : public juce::LookAndFeel_V4
{
public:
    MichiganLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

// A knob with its name under it.
struct LabelledKnob : public juce::Component
{
    LabelledKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, bool small = false);
    void resized() override;
    juce::Slider knob;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// One column of the sound strip: name (click to hear), ON, level, drop zone, SAMPLE.
class SoundStrip : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    SoundStrip (MichiganProcessor&, int inst);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { hover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { hover = false; repaint(); }
    void refresh() { repaint(); }
    float light = 0.0f;
private:
    MichiganProcessor& proc;
    int inst;
    bool hover = false;
    juce::TextButton onBtn { "ON" }, smpBtn { "SAMPLE" };
    juce::Slider level;
    juce::Rectangle<int> nameArea, dropArea;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, smpAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt;
};

class MichiganEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MichiganEditor (MichiganProcessor&);
    ~MichiganEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::ComboBox* combo (const juce::String& id, const juce::String& title);
    juce::TextButton* toggle (const juce::String& id, const juce::String& text, juce::Colour on);

    MichiganProcessor& proc;
    MichiganLook look;
    juce::OwnedArray<LabelledKnob> knobs;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<juce::Label> comboTitles;
    juce::OwnedArray<juce::TextButton> toggles;
    juce::OwnedArray<SoundStrip> strips;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAtts;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> toggleAtts;
    juce::TextButton fillButton { "FILL" }, stopButton { "STOP" };
    // Drag buttons: [0] groove MIDI, [1] groove audio, [2] fill MIDI, [3] fill audio
    juce::TextButton dragButtons[4] { juce::TextButton ("MIDI"), juce::TextButton ("AUDIO"), juce::TextButton ("MIDI"), juce::TextButton ("AUDIO") };
    bool dragged[4] { false, false, false, false };
    juce::File exportFor (int which);
    juce::ComboBox presetBox;
    juce::Rectangle<int> boxes[6];
    juce::Rectangle<int> tempoArea, bandArea, fillLed, cadLed;
    juce::Image logo;                       // Outcold Records
    juce::Rectangle<int> logoSmall, logoBig;
    std::map<juce::String, juce::Component*> byId;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MichiganEditor)
};
