#include "PluginEditor.h"
#include "ArtData.h"

using namespace mdcol;

// ---------------------------------------------------------------------------
// Look
// ---------------------------------------------------------------------------
MichiganLook::MichiganLook()
{
    setColour (juce::Slider::textBoxTextColourId, cream);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff24222e));
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff5a5a6e));
    setColour (juce::ComboBox::arrowColourId, gold);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff24222e));
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, gold);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::Label::textColourId, cream);
    setColour (juce::TextButton::textColourOffId, cream);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
}

void MichiganLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float size = std::min (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (size, size);
    g.setColour (juce::Colour (0xff1e1e26)); g.fillEllipse (r);
    g.setColour (juce::Colour (0xff9696a0)); g.drawEllipse (r, 1.5f);
    juce::Path arc; arc.addCentredArc (r.getCentreX(), r.getCentreY(), size * 0.5f - 1.0f, size * 0.5f - 1.0f, 0.0f, start, start + pos * (end - start), true);
    g.setColour (gold); g.strokePath (arc, juce::PathStrokeType (3.0f));
    g.setColour (red); g.fillEllipse (r.reduced (size * 0.16f));
    const float a = start + pos * (end - start);
    const auto c = r.getCentre();
    g.setColour (juce::Colour (0xffffe696));
    g.drawLine (c.x, c.y, c.x + std::sin (a) * size * 0.36f, c.y - std::cos (a) * size * 0.36f, 3.0f);
}

void MichiganLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    if (b.getProperties()["round"])          // the big FILL button
    {
        auto c = r.withSizeKeepingCentre (std::min (r.getWidth(), r.getHeight()), std::min (r.getWidth(), r.getHeight())).reduced (4.0f);
        g.setColour (down ? gold : (over ? red.brighter (0.15f) : red)); g.fillEllipse (c);
        g.setColour (cream); g.drawEllipse (c, 4.0f);
        return;
    }
    if (b.getProperties()["stop"])
    {
        g.setColour (down ? red : (over ? juce::Colour (0xff3a2228) : juce::Colour (0xff2a1a1e))); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (red); g.drawRoundedRectangle (r, 6.0f, 2.0f);
        auto sq = r.withWidth (12.0f).withHeight (12.0f).withX (r.getX() + 16.0f).withY (r.getCentreY() - 6.0f);
        g.fillRect (sq);                                    // stop symbol
        return;
    }
    juce::Colour on = b.findColour (juce::TextButton::buttonOnColourId);
    juce::Colour c = b.getToggleState() ? on : juce::Colour (0xff32323a);
    if (over) c = c.brighter (0.15f);
    if (down) c = c.darker (0.2f);
    g.setColour (c); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

// ---------------------------------------------------------------------------
juce::Font MichiganLook::getTextButtonFont (juce::TextButton& b, int h)
{
    if (b.getProperties()["round"]) return juce::Font (juce::FontOptions (40.0f, juce::Font::bold));
    return juce::Font (juce::FontOptions (std::min (15.0f, h * 0.55f), juce::Font::bold));
}

LabelledKnob::LabelledKnob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text, bool small)
{
    knob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    knob.setPopupDisplayEnabled (true, true, nullptr);
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (small ? 11.0f : 12.5f, juce::Font::bold));
    addAndMakeVisible (knob); addAndMakeVisible (label);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, knob);
}
void LabelledKnob::resized() { auto r = getLocalBounds(); label.setBounds (r.removeFromBottom (16)); knob.setBounds (r); }

// ---------------------------------------------------------------------------
// Sound strip
// ---------------------------------------------------------------------------
static juce::Colour sectionColour (int sec)
{
    switch (sec) { case br::kSecBass: return juce::Colour (0xff782828); case br::kSecSnare: return juce::Colour (0xff284678);
                   case br::kSecTenor: return juce::Colour (0xff286440); default: return juce::Colour (0xff785f1e); }
}

SoundStrip::SoundStrip (MichiganProcessor& p, int i) : proc (p), inst (i)
{
    const juce::String id (soundInfo()[(size_t) i].id);
    onBtn.setClickingTogglesState (true);
    onBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff5adc6e));
    smpBtn.setClickingTogglesState (true);
    smpBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff5aaaff));
    smpBtn.setTooltip ("On: plays the sample you dropped here. Off: the built-in sound.");
    level.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    level.setPopupDisplayEnabled (true, true, nullptr);
    addAndMakeVisible (onBtn); addAndMakeVisible (smpBtn); addAndMakeVisible (level);
    onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, id + "_on", onBtn);
    smpAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, id + "_smp", smpBtn);
    levelAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id + "_level", level);
}

void SoundStrip::resized()
{
    auto r = getLocalBounds().reduced (3, 4);
    nameArea = r.removeFromTop (34);
    onBtn.setBounds (r.removeFromTop (22).reduced (2, 0)); r.removeFromTop (4);
    level.setBounds (r.removeFromTop (46)); r.removeFromTop (4);
    smpBtn.setBounds (r.removeFromBottom (22).reduced (2, 0)); r.removeFromBottom (4);
    r.removeFromBottom (14);   // key name
    dropArea = r;
}

void SoundStrip::paint (juce::Graphics& g)
{
    const auto& s = soundInfo()[(size_t) inst];
    const auto col = sectionColour (s.section);
    auto b = getLocalBounds().toFloat().reduced (1.5f);
    g.setColour (col.darker (0.55f)); g.fillRoundedRectangle (b, 7.0f);
    g.setColour (col); g.drawRoundedRectangle (b, 7.0f, 1.5f);
    // name (lights up when the sound plays; click to hear it)
    auto n = nameArea.toFloat().reduced (1.0f);
    g.setColour (col.interpolatedWith (gold, light).withAlpha (0.35f + 0.65f * light)); g.fillRoundedRectangle (n, 5.0f);
    g.setColour (cream); g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawFittedText (s.name, nameArea, juce::Justification::centred, 2);
    // drop zone
    auto d = dropArea.toFloat();
    g.setColour (hover ? gold.withAlpha (0.25f) : juce::Colour (0xff0c0c10)); g.fillRoundedRectangle (d, 5.0f);
    g.setColour (hover ? gold : juce::Colour (0xffc8c8d2).withAlpha (0.7f));
    g.drawRoundedRectangle (d, 5.0f, 1.2f);
    const juce::String loaded = proc.userSampleName (inst);
    g.setFont (juce::FontOptions (10.5f, loaded.isEmpty() ? juce::Font::plain : juce::Font::bold));
    g.setColour (loaded.isEmpty() ? dim : gold);
    g.drawFittedText (loaded.isEmpty() ? "DROP\nSAMPLE\nHERE" : loaded + "\n\n(right-click\nto remove)", dropArea.reduced (3), juce::Justification::centred, 6);
    g.setColour (dim); g.setFont (juce::FontOptions (10.5f));
    g.drawText (s.key, dropArea.getX(), dropArea.getBottom(), dropArea.getWidth(), 14, juce::Justification::centred);
}

void SoundStrip::mouseUp (const juce::MouseEvent& e)
{
    if (nameArea.contains (e.getPosition())) { proc.audition (inst); return; }
    if (dropArea.contains (e.getPosition()))
    {
        if (e.mods.isPopupMenu() && proc.userSampleName (inst).isNotEmpty()) { proc.clearUserSample (inst); repaint(); return; }
        auto chooser = std::make_shared<juce::FileChooser> ("Choose a sample for " + juce::String (soundInfo()[(size_t) inst].name),
                                                            juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        juce::Component::SafePointer<SoundStrip> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [chooser, safe] (const juce::FileChooser& fc)
                              {
                                  if (safe == nullptr || fc.getResult() == juce::File()) return;
                                  safe->proc.loadUserSample (safe->inst, fc.getResult());
                                  safe->repaint();
                              });
    }
}

void SoundStrip::filesDropped (const juce::StringArray& files, int, int)
{
    hover = false;
    if (! files.isEmpty()) proc.loadUserSample (inst, juce::File (files[0]));
    repaint();
}

// ---------------------------------------------------------------------------
// Editor
// ---------------------------------------------------------------------------
static constexpr int kW = 1240, kH = 830;

juce::ComboBox* MichiganEditor::combo (const juce::String& id, const juce::String& title)
{
    auto* c = combos.add (new juce::ComboBox());
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->addItemList (p->choices, 1);
    addAndMakeVisible (c);
    comboAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, *c));
    auto* t = comboTitles.add (new juce::Label());
    t->setText (title, juce::dontSendNotification);
    t->setFont (juce::FontOptions (12.0f, juce::Font::bold));
    t->setColour (juce::Label::textColourId, gold);
    addAndMakeVisible (t);
    byId[id] = c; byId[id + "#title"] = t;
    return c;
}

juce::TextButton* MichiganEditor::toggle (const juce::String& id, const juce::String& text, juce::Colour on)
{
    auto* b = toggles.add (new juce::TextButton (text));
    b->setClickingTogglesState (true);
    b->setColour (juce::TextButton::buttonOnColourId, on);
    addAndMakeVisible (b);
    toggleAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, *b));
    byId[id] = b;
    return b;
}

MichiganEditor::MichiganEditor (MichiganProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    logo = juce::ImageCache::getFromMemory (ArtData::outcold_logo_png, ArtData::outcold_logo_pngSize);
    auto knob = [&] (const char* id, const char* text, bool small = false)
    {
        auto* k = knobs.add (new LabelledKnob (proc.apvts, id, text, small));
        addAndMakeVisible (k); byId[id] = k;
    };
    // Fill
    fillButton.getProperties().set ("round", true);
    fillButton.setColour (juce::TextButton::textColourOffId, cream);
    fillButton.onClick = [this] { proc.requestFill(); };
    addAndMakeVisible (fillButton);
    combo ("fill_style", "STYLE"); combo ("fill_length", "LENGTH"); combo ("fill_timing", "TIMING");
    toggle ("fill_hit", "HIT ON 1", gold);
    knob ("fill_intensity", "INTENSITY"); knob ("fill_accent", "ACCENTS");
    // Cadence
    toggle ("cadence_on", "CADENCE", juce::Colour (0xff5adc6e));
    combo ("cadence_pattern", "PATTERN");
    const char* tips[4] = {
        "Drag into your DAW: 4 bars of the groove with a fill, as MIDI. Click to save it (Music > Michigan Drumline > MIDI).",
        "Drag into your DAW: 4 bars of the groove with a fill, as audio with your current sounds. Click to save it (Music > Michigan Drumline > Audio).",
        "Drag into your DAW: just the fill, as MIDI. It starts on a bar line and its hit lands on the next bar line. Click to save it.",
        "Drag into your DAW: just the fill, as audio. It starts on a bar line and its hit lands on the next bar line. Click to save it." };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = dragButtons[i];
        b.setTooltip (tips[i]);
        b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3c3c50));
        b.onClick = [this, i]
        {
            if (dragged[i]) { dragged[i] = false; return; }   // that was a drag, not a click
            exportFor (i).revealToUser();
        };
        b.addMouseListener (this, false);
        addAndMakeVisible (b);
    }
    stopButton.setTooltip ("Stops the groove, any fill and every ringing sound.");
    stopButton.getProperties().set ("stop", true);
    stopButton.onClick = [this] { proc.requestStop(); };
    addAndMakeVisible (stopButton);
    // Sound
    knob ("sec_bass", "BASSES"); knob ("sec_snare", "SNARES"); knob ("sec_tenor", "TENORS"); knob ("sec_cymbal", "CYMBALS");
    knob ("tune", "TUNE"); knob ("tension", "TENSION"); knob ("master", "MASTER");
    // Reverb
    knob ("rev_mix", "MIX", true); knob ("rev_size", "SIZE", true); knob ("rev_decay", "DECAY", true);
    knob ("rev_tone", "TONE", true); knob ("rev_predelay", "PRE-DELAY", true); knob ("rev_lowcut", "LOW CUT", true);
    toggle ("rev_on", "REVERB", juce::Colour (0xff5adc6e)); toggle ("rev_freeze", "FREEZE", juce::Colour (0xff5aaaff));
    // Section size + feel
    knob ("players_bass", "BASS / DRUM"); knob ("players_snare", "SNARES"); knob ("players_tenor", "TENORS");
    knob ("players_cym", "CYMBALS"); knob ("tightness", "TIGHTNESS");
    knob ("vel_sens", "VEL SENS"); knob ("vel_curve", "VEL CURVE"); knob ("humanize", "HUMANIZE");
    combo ("kit_source", "DRUM SOUNDS");
    // Presets
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);
    // Sound strip
    for (int i = 0; i < br::kNumInst; ++i) addAndMakeVisible (strips.add (new SoundStrip (proc, i)));

    setSize (kW, kH);
    startTimerHz (30);
}

MichiganEditor::~MichiganEditor() { setLookAndFeel (nullptr); }

void MichiganEditor::resized()
{
    auto place = [&] (const juce::String& id, int x, int y, int w, int h) { if (auto* c = byId[id]) c->setBounds (x, y, w, h); };
    auto placeCombo = [&] (const juce::String& id, int x, int y, int w)
    { place (id + "#title", x, y, w, 16); place (id, x, y + 17, w, 26); };

    presetBox.setBounds (kW - 290, 16, 270, 28);
    logoSmall = { kW - 430, 3, 52, 52 };
    logoBig = { 1112, 418, 112, 112 };
    // boxes: fill, fill settings, cadence, sound, reverb, section size/feel
    boxes[0] = { 10, 66, 230, 334 };  boxes[1] = { 248, 66, 272, 334 }; boxes[2] = { 528, 66, 232, 334 };
    boxes[3] = { 768, 66, 262, 334 }; boxes[4] = { 1038, 66, 192, 334 }; boxes[5] = { 10, 408, 1220, 150 };

    tempoArea = { 22, 96, 206, 48 }; bandArea = { 22, 150, 206, 24 };
    fillButton.setBounds (55, 182, 140, 140);
    fillLed = { 66, 330, 14, 14 };
    stopButton.setBounds (50, 352, 150, 36);

    placeCombo ("fill_style", 262, 94, 244); placeCombo ("fill_length", 262, 146, 244); placeCombo ("fill_timing", 262, 198, 244);
    place ("fill_hit", 262, 262, 80, 30);
    place ("fill_intensity", 352, 250, 74, 90); place ("fill_accent", 432, 250, 74, 90);

    place ("cadence_on", 548, 96, 192, 40);
    cadLed = { 637, 142, 14, 14 };
    placeCombo ("cadence_pattern", 548, 168, 192);
    for (int i = 0; i < 4; ++i)   // columns: groove, fill only; rows: MIDI, audio
        dragButtons[i].setBounds (548 + (i / 2) * 100, 276 + (i % 2) * 34, 92, 30);

    const int kw = 62, kh = 84;
    place ("sec_bass", 778, 96, kw, kh); place ("sec_snare", 840, 96, kw, kh); place ("sec_tenor", 902, 96, kw, kh); place ("sec_cymbal", 964, 96, kw, kh);
    place ("tune", 800, 220, kw, kh); place ("tension", 868, 220, kw, kh); place ("master", 936, 220, kw, kh);

    place ("rev_mix", 1046, 92, 58, 74); place ("rev_size", 1104, 92, 58, 74); place ("rev_decay", 1162, 92, 58, 74);
    place ("rev_tone", 1046, 176, 58, 74); place ("rev_predelay", 1104, 176, 58, 74); place ("rev_lowcut", 1162, 176, 58, 74);
    place ("rev_on", 1048, 300, 84, 30); place ("rev_freeze", 1138, 300, 84, 30);

    const int ky = 434;
    const char* row[] = { "players_bass", "players_snare", "players_tenor", "players_cym", "tightness" };
    for (int i = 0; i < 5; ++i) place (row[i], 30 + i * 92, ky, 80, 108);
    const char* feel[] = { "vel_sens", "vel_curve", "humanize" };
    for (int i = 0; i < 3; ++i) place (feel[i], 560 + i * 92, ky, 80, 108);
    placeCombo ("kit_source", 900, 450, 200);

    const int sx = 10, sw = (kW - 20) / br::kNumInst;
    for (int i = 0; i < strips.size(); ++i) strips[i]->setBounds (sx + i * sw, 566, sw, kH - 566 - 8);
}

void MichiganEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (maroon); g.fillRect (0, 0, kW, 58);
    g.setColour (gold); g.fillRect (0, 56, kW, 3);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold)); g.drawText ("MICHIGAN DRUMLINE", 20, 10, 420, 38, juce::Justification::centredLeft);
    g.setColour (cream); g.setFont (juce::FontOptions (18.0f)); g.drawText ("HBCU STYLE", 400, 14, 200, 32, juce::Justification::centredLeft);
    g.setColour (dim); g.setFont (juce::FontOptions (12.0f)); g.drawText ("PRESET", kW - 360, 16, 64, 28, juce::Justification::centredRight);
    if (logo.isValid())
        g.drawImage (logo, logoSmall.toFloat(), juce::RectanglePlacement::centred);

    const char* titles[] = { "TEMPO FROM DAW", "FILL SETTINGS", "CADENCE (GROOVE)", "SECTIONS", "STADIUM REVERB", "SECTION SIZE (PLAYERS)                                                                    VELOCITY & FEEL" };
    for (int i = 0; i < 6; ++i)
    {
        auto b = boxes[i].toFloat();
        g.setColour (panel); g.fillRoundedRectangle (b, 9.0f);
        g.setColour (i == 0 || i == 2 || i == 4 ? gold : juce::Colour (0xff5a5a6e)); g.drawRoundedRectangle (b, 9.0f, 1.5f);
        g.setColour (gold); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (titles[i], boxes[i].getX() + 12, boxes[i].getY() + 6, boxes[i].getWidth() - 24, 18, i == 5 ? juce::Justification::centredLeft : juce::Justification::centred);
    }
    g.setColour (dim); g.setFont (juce::FontOptions (11.0f));
    g.drawText ("SOUND", 778, 196, 248, 16, juce::Justification::centred);
    g.drawText ("hold C#3 to groove", 548, 232, 192, 16, juce::Justification::centred);
    g.drawText ("FILL PLAYING  -  or play C3", 84, 329, 150, 16, juce::Justification::centredLeft);
    g.drawText ("drag into your DAW", 548, 344, 192, 16, juce::Justification::centred);
    g.setColour (gold); g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText ("DRAG GROOVE", 548, 258, 92, 16, juce::Justification::centred);
    g.drawText ("DRAG FILL", 648, 258, 92, 16, juce::Justification::centred);

    if (logo.isValid())
    {
        g.drawImage (logo, logoBig.toFloat(), juce::RectanglePlacement::centred);
        g.setColour (dim); g.setFont (juce::FontOptions (10.5f));
        g.drawText ("by Outcold Records", logoBig.getX() - 20, logoBig.getBottom() + 2, logoBig.getWidth() + 40, 14, juce::Justification::centred);
    }

    // tempo display + band lights
    g.setColour (juce::Colour (0xff080a08)); g.fillRoundedRectangle (tempoArea.toFloat(), 6.0f);
    g.setColour (gold); g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText (juce::String (proc.shownTempo.load(), 1) + " BPM", tempoArea, juce::Justification::centred);
    const char* bands[] = { "SLOW", "MID", "FAST" };
    for (int i = 0; i < 3; ++i)
    {
        auto r = bandArea.withWidth (66).withX (bandArea.getX() + i * 70).toFloat();
        const bool lit = proc.shownBand.load() == i;
        g.setColour (lit ? gold : juce::Colour (0xff28241e)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (lit ? juce::Colours::black : dim); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (bands[i], r, juce::Justification::centred);
    }
    g.setColour (proc.shownFill.load() ? juce::Colour (0xffff3c3c) : juce::Colour (0xff3c1414)); g.fillEllipse (fillLed.toFloat());
    g.setColour (proc.shownCadence.load() ? juce::Colour (0xff5adc6e) : juce::Colour (0xff143c1e)); g.fillEllipse (cadLed.toFloat());
}

void MichiganEditor::mouseDrag (const juce::MouseEvent& e)
{
    for (int i = 0; i < 4; ++i)
        if (e.eventComponent == &dragButtons[i] && e.getDistanceFromDragStart() > 8 && ! dragged[i])
        {
            dragged[i] = true;
            auto f = exportFor (i);
            if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        }
}

juce::File MichiganEditor::exportFor (int which)
{
    const bool fillOnly = which >= 2;
    return (which % 2 == 0) ? proc.exportGrooveMidi (4, fillOnly) : proc.exportGrooveAudio (4, fillOnly);
}

void MichiganEditor::timerCallback()
{
    for (int i = 0; i < strips.size(); ++i)
    {
        auto& light = proc.hitLight[(size_t) i];
        float v = light.load();
        if (v > 0.0f) { strips[i]->light = v; strips[i]->refresh(); light.store (std::max (0.0f, v - 0.15f)); }
        else if (strips[i]->light > 0.0f) { strips[i]->light = 0.0f; strips[i]->refresh(); }
    }
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    repaint (0, 60, 240, 340);
    repaint (cadLed.expanded (4));
}
