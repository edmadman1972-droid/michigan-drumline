#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

using namespace br;

// ---------------------------------------------------------------------------
// The kit
// ---------------------------------------------------------------------------
const std::array<SoundInfo, kNumInst>& soundInfo()
{
    static const std::array<SoundInfo, kNumInst> s {{
        {"bass1", "BASS 1", "C1", kSecBass},   {"bass2", "BASS 2", "C#1", kSecBass},
        {"bass3", "BASS 3", "D1", kSecBass},   {"bass4", "BASS 4", "D#1", kSecBass},
        {"bass5", "BASS 5", "E1", kSecBass},
        {"snare", "SNARE", "F#1", kSecSnare},  {"rim", "RIMSHOT", "G1", kSecSnare},
        {"click", "CLICK", "A1", kSecSnare},   {"buzz", "BUZZ", "G#1", kSecSnare},
        {"tenor1", "TENOR 1", "B1", kSecTenor}, {"tenor2", "TENOR 2", "C2", kSecTenor},
        {"tenor3", "TENOR 3", "C#2", kSecTenor}, {"tenor4", "TENOR 4", "D2", kSecTenor},
        {"spock1", "SPOCK 1", "D#2", kSecTenor}, {"spock2", "SPOCK 2", "E2", kSecTenor},
        {"crash", "CRASH", "F2", kSecCymbal},  {"choke", "CHOKE", "F#2", kSecCymbal},
        {"tap", "CYM TAP", "G2", kSecCymbal},
    }};
    return s;
}

// ---------------------------------------------------------------------------
// Parameters
// ---------------------------------------------------------------------------
namespace {
juce::NormalisableRange<float> skewed (float lo, float hi, float centre)
{
    juce::NormalisableRange<float> r (lo, hi); r.setSkewForCentre (centre); return r;
}
const juce::StringArray kPatterns { "Auto", "Slow Drag", "Stand Tune", "Cadence A", "Cadence B", "Battle 1", "Battle 2" };

// Factory presets: parameter id -> value (in the parameter's own units)
struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Init", {} },
        { "Stadium Saturday", { {"rev_mix", 0.30f}, {"rev_size", 0.90f}, {"rev_decay", 3.5f}, {"rev_predelay", 40.0f},
                                {"rev_lowcut", 250.0f}, {"players_snare", 7}, {"players_tenor", 3}, {"players_cym", 3},
                                {"tension", 0.80f}, {"tightness", 0.85f} } },
        { "Practice Room", { {"rev_mix", 0.14f}, {"rev_size", 0.22f}, {"rev_decay", 0.8f}, {"rev_predelay", 5.0f},
                             {"rev_lowcut", 150.0f}, {"players_bass", 1}, {"players_snare", 1}, {"players_tenor", 1},
                             {"players_cym", 1}, {"humanize", 0.35f} } },
        { "Stand Tune", { {"cadence_pattern", 2}, {"rev_mix", 0.25f}, {"rev_size", 0.70f}, {"rev_decay", 2.4f},
                          {"players_snare", 5}, {"players_tenor", 2}, {"humanize", 0.60f}, {"fill_length", 2} } },
        { "Battle of the Bands", { {"tension", 0.92f}, {"players_bass", 2}, {"players_snare", 9}, {"players_tenor", 4},
                                   {"players_cym", 3}, {"tightness", 0.92f}, {"fill_intensity", 1.0f}, {"fill_accent", 0.9f},
                                   {"sec_snare", 0.90f}, {"sec_tenor", 0.85f}, {"rev_mix", 0.20f}, {"rev_size", 0.80f},
                                   {"rev_decay", 2.2f}, {"fill_style", 3} } },
        { "Deep Basses", { {"tension", 0.55f}, {"sec_bass", 1.0f}, {"players_bass", 1}, {"tune", -2},
                           {"rev_lowcut", 320.0f}, {"rev_mix", 0.22f} } },
        { "Field Show", { {"rev_mix", 0.35f}, {"rev_size", 1.0f}, {"rev_decay", 4.5f}, {"rev_predelay", 70.0f},
                          {"rev_lowcut", 300.0f}, {"players_snare", 8}, {"players_tenor", 4}, {"players_cym", 4},
                          {"tightness", 0.75f}, {"cadence_pattern", 3} } },
        { "Homecoming", { {"rev_mix", 0.32f}, {"rev_size", 0.95f}, {"rev_decay", 3.8f}, {"rev_predelay", 50.0f},
                          {"rev_lowcut", 260.0f}, {"players_bass", 2}, {"players_snare", 10}, {"players_tenor", 5},
                          {"players_cym", 4}, {"tightness", 0.88f}, {"tension", 0.82f}, {"cadence_pattern", 3},
                          {"fill_intensity", 0.9f} } },
        { "Fifth Quarter", { {"tension", 0.9f}, {"players_snare", 9}, {"players_tenor", 4}, {"players_cym", 3},
                             {"tightness", 0.9f}, {"fill_style", 3}, {"fill_intensity", 1.0f}, {"fill_accent", 0.95f},
                             {"cadence_pattern", 5}, {"rev_mix", 0.18f}, {"rev_size", 0.7f}, {"rev_decay", 1.8f} } },
        { "Zero Quarter", { {"tension", 0.88f}, {"players_bass", 2}, {"players_snare", 8}, {"players_tenor", 4},
                            {"tightness", 0.92f}, {"cadence_pattern", 6}, {"fill_style", 3}, {"fill_length", 3},
                            {"fill_intensity", 1.0f}, {"rev_mix", 0.24f}, {"rev_size", 0.85f}, {"rev_decay", 2.8f} } },
        { "Stand Battle", { {"tension", 0.95f}, {"players_snare", 8}, {"players_tenor", 3}, {"players_cym", 2},
                            {"tightness", 0.95f}, {"cadence_pattern", 6}, {"fill_style", 3}, {"fill_length", 1},
                            {"fill_accent", 1.0f}, {"rev_mix", 0.16f}, {"rev_size", 0.6f}, {"rev_decay", 1.6f},
                            {"sec_snare", 0.9f} } },
        { "Halftime Show", { {"rev_mix", 0.34f}, {"rev_size", 1.0f}, {"rev_decay", 4.0f}, {"rev_predelay", 60.0f},
                             {"rev_lowcut", 280.0f}, {"players_snare", 9}, {"players_tenor", 4}, {"players_cym", 4},
                             {"fill_length", 3}, {"cadence_pattern", 4}, {"tightness", 0.82f} } },
        { "Parade Route", { {"rev_mix", 0.10f}, {"rev_size", 0.45f}, {"rev_decay", 1.0f}, {"rev_predelay", 15.0f},
                            {"players_snare", 6}, {"players_tenor", 3}, {"players_cym", 3}, {"tightness", 0.7f},
                            {"humanize", 0.65f}, {"cadence_pattern", 4} } },
        { "Tunnel Entrance", { {"rev_mix", 0.42f}, {"rev_size", 0.8f}, {"rev_decay", 5.5f}, {"rev_predelay", 30.0f},
                               {"rev_tone", 0.45f}, {"rev_lowcut", 220.0f}, {"cadence_pattern", 1}, {"fill_style", 1},
                               {"players_snare", 8}, {"players_tenor", 4} } },
        { "Band Room", { {"rev_mix", 0.08f}, {"rev_size", 0.15f}, {"rev_decay", 0.5f}, {"rev_predelay", 0.0f},
                         {"players_bass", 1}, {"players_snare", 2}, {"players_tenor", 1}, {"players_cym", 1},
                         {"humanize", 0.4f} } },
        { "Drum Major Strut", { {"cadence_pattern", 1}, {"fill_style", 1}, {"fill_length", 1}, {"tension", 0.7f},
                                {"sec_bass", 1.0f}, {"players_bass", 2}, {"players_snare", 6}, {"rev_mix", 0.26f},
                                {"rev_size", 0.8f}, {"rev_decay", 2.8f} } },
        { "Street Beat", { {"cadence_pattern", 4}, {"humanize", 0.7f}, {"tightness", 0.72f}, {"rev_mix", 0.12f},
                           {"rev_size", 0.4f}, {"rev_decay", 1.1f}, {"players_snare", 4}, {"players_tenor", 2},
                           {"players_cym", 2} } },
        { "Crispy Snares", { {"tension", 1.0f}, {"sec_snare", 1.0f}, {"players_snare", 10}, {"tightness", 0.95f},
                             {"sec_bass", 0.7f}, {"rev_mix", 0.2f}, {"rev_tone", 0.75f}, {"rev_size", 0.7f} } },
        { "Boom Line", { {"sec_bass", 1.0f}, {"players_bass", 3}, {"tension", 0.5f}, {"rev_lowcut", 400.0f},
                         {"sec_snare", 0.7f}, {"sec_tenor", 0.65f}, {"cadence_pattern", 3}, {"rev_mix", 0.22f} } },
        { "Small Line", { {"players_bass", 1}, {"players_snare", 2}, {"players_tenor", 1}, {"players_cym", 1},
                          {"tightness", 0.8f}, {"rev_mix", 0.18f}, {"rev_size", 0.5f}, {"rev_decay", 1.5f} } },
        { "Ballad Feel", { {"fill_style", 1}, {"fill_length", 1}, {"fill_intensity", 0.6f}, {"fill_accent", 0.45f},
                           {"humanize", 0.4f}, {"cadence_pattern", 1}, {"rev_mix", 0.3f}, {"rev_size", 0.85f},
                           {"rev_decay", 3.2f}, {"vel_sens", 1.0f} } },
        { "Loose Pep Band", { {"tightness", 0.35f}, {"humanize", 0.85f}, {"players_snare", 7}, {"players_tenor", 3},
                              {"players_cym", 3}, {"cadence_pattern", 2}, {"rev_mix", 0.2f}, {"rev_size", 0.65f} } },
        { "Synth Line", { {"kit_source", 1}, {"players_snare", 6}, {"rev_mix", 0.25f}, {"rev_size", 0.8f},
                          {"rev_decay", 2.6f}, {"tension", 0.8f} } },
    };
    return p;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout MichiganProcessor::createLayout()
{
    using F = juce::AudioParameterFloat; using B = juce::AudioParameterBool;
    using C = juce::AudioParameterChoice; using I = juce::AudioParameterInt;
    using ID = juce::ParameterID;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [&] (const char* id, const char* name, float def) { l.add (std::make_unique<F> (ID { id, 1 }, name, 0.0f, 1.0f, def)); };

    pct ("master", "Master Volume", 0.8f);
    pct ("sec_bass", "Bass Section Level", 0.85f);
    pct ("sec_snare", "Snare Section Level", 0.8f);
    pct ("sec_tenor", "Tenor Section Level", 0.75f);
    pct ("sec_cymbal", "Cymbal Section Level", 0.6f);
    l.add (std::make_unique<I> (ID { "tune", 1 }, "Tune", -12, 12, 0));
    pct ("tension", "Head Tension", 0.75f);
    pct ("humanize", "Humanize", 0.5f);
    l.add (std::make_unique<C> (ID { "kit_source", 1 }, "Drum Sounds", juce::StringArray { "Recorded", "Synth" }, 0));
    pct ("vel_sens", "Velocity Sensitivity", 0.85f);
    l.add (std::make_unique<F> (ID { "vel_curve", 1 }, "Velocity Curve", -1.0f, 1.0f, 0.0f));
    l.add (std::make_unique<C> (ID { "fill_style", 1 }, "Fill Style", juce::StringArray { "Auto", "Slow", "Mid", "Fast" }, 0));
    l.add (std::make_unique<C> (ID { "fill_length", 1 }, "Fill Length", juce::StringArray { "1 Beat", "2 Beats", "1 Bar", "2 Bars" }, 2));
    l.add (std::make_unique<C> (ID { "fill_timing", 1 }, "Fill Timing", juce::StringArray { "Land on 1", "Next Beat", "Now" }, 0));
    pct ("fill_intensity", "Fill Intensity", 0.8f);
    pct ("fill_accent", "Fill Accents", 0.6f);
    l.add (std::make_unique<B> (ID { "fill_hit", 1 }, "Hit on the One", true));
    l.add (std::make_unique<B> (ID { "cadence_on", 1 }, "Cadence", false));
    l.add (std::make_unique<C> (ID { "cadence_pattern", 1 }, "Cadence Pattern", kPatterns, 0));
    l.add (std::make_unique<I> (ID { "players_bass", 1 }, "Bass Players per Drum", 1, 4, 1));
    l.add (std::make_unique<I> (ID { "players_snare", 1 }, "Snare Players", 1, 12, 6));
    l.add (std::make_unique<I> (ID { "players_tenor", 1 }, "Tenor Players", 1, 8, 3));
    l.add (std::make_unique<I> (ID { "players_cym", 1 }, "Cymbal Players", 1, 8, 3));
    pct ("tightness", "Section Tightness", 0.8f);
    l.add (std::make_unique<B> (ID { "rev_on", 1 }, "Reverb On", true));
    l.add (std::make_unique<B> (ID { "rev_freeze", 1 }, "Reverb Freeze", false));
    pct ("rev_mix", "Reverb Mix", 0.22f);
    pct ("rev_size", "Reverb Size", 0.6f);
    l.add (std::make_unique<F> (ID { "rev_decay", 1 }, "Reverb Decay", skewed (0.2f, 12.0f, 2.0f), 2.5f));
    pct ("rev_tone", "Reverb Tone", 0.6f);
    l.add (std::make_unique<F> (ID { "rev_predelay", 1 }, "Reverb Pre-Delay", 0.0f, 250.0f, 20.0f));
    l.add (std::make_unique<F> (ID { "rev_lowcut", 1 }, "Reverb Low Cut", skewed (20.0f, 800.0f, 150.0f), 180.0f));
    for (auto& s : soundInfo())
    {
        const juce::String id (s.id);
        l.add (std::make_unique<B> (ID { id + "_on", 1 }, juce::String (s.name) + " On", true));
        pct ((id + "_level").toRawUTF8(), (juce::String (s.name) + " Level").toRawUTF8(), 0.8f);
        l.add (std::make_unique<B> (ID { id + "_smp", 1 }, juce::String (s.name) + " Use Sample", true));
    }
    return l;
}


// ---------------------------------------------------------------------------
MichiganProcessor::MichiganProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MichiganDrumline", createLayout())
{
    for (auto& h : hitLight) h.store (0.0f);
    for (auto& p : userPending) p.store (nullptr);
    for (auto& c : userChanged) c.store (false);
    userActive.fill (nullptr);

    // Decode the factory recordings once (they are embedded in the plugin).
    factory.resize (kNumFactorySlots);
    factoryRate.assign (kNumFactorySlots, 44100.0);
    juce::WavAudioFormat wav;
    for (int i = 0; i < kNumFactorySlots; ++i)
    {
        juce::String resName = juce::String (kFactoryFiles[i]).replaceCharacter ('.', '_').replaceCharacter ('-', '_');
        int size = 0;
        const char* data = BinaryData::getNamedResource (resName.toRawUTF8(), size);
        if (data == nullptr) continue;
        std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (new juce::MemoryInputStream (data, (size_t) size, false), true));
        if (r == nullptr) continue;
        juce::AudioBuffer<float> b ((int) r->numChannels, (int) r->lengthInSamples);
        r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
        factory[(size_t) i].assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
        factoryRate[(size_t) i] = r->sampleRate;
    }
    engine = std::make_unique<Engine>();
    engine->init (44100.0f);
    startTimer (500);
}

MichiganProcessor::~MichiganProcessor() { stopTimer(); }

bool MichiganProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void MichiganProcessor::readFactory (void* ctx, int slot, int64_t start, int64_t end, float* out)
{
    auto* self = static_cast<MichiganProcessor*> (ctx);
    const auto& d = self->factory[(size_t) slot];
    for (int64_t i = start; i < end; ++i) *out++ = i < (int64_t) d.size() ? d[(size_t) i] : 0.0f;
}

void MichiganProcessor::readUser (void* ctx, int, int64_t start, int64_t end, float* out)
{
    auto* u = static_cast<UserSample*> (ctx);
    const int ch = u->audio.getNumChannels(), n = u->audio.getNumSamples();
    for (int64_t i = start; i < end; ++i)
        for (int c = 0; c < ch; ++c) *out++ = i < n ? u->audio.getSample (c, (int) i) : 0.0f;
}

void MichiganProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    monoRight.assign ((size_t) std::max (samplesPerBlock, 8192), 0.0f);
    engine->init ((float) sr);                      // allocates: fine here, never while playing
    for (int i = 0; i < kNumFactorySlots; ++i)
    {
        if (factory[(size_t) i].empty()) continue;
        SampleSlot s; s.loaded = true; s.channels = 1; s.sampleRate = factoryRate[(size_t) i];
        s.frames = (int64_t) factory[(size_t) i].size(); s.read = &readFactory; s.ctx = this; s.slotIndex = i;
        engine->setFactorySample (i, s);
    }
    for (int i = 0; i < kNumInst; ++i) { userActive[(size_t) i] = nullptr; userChanged[(size_t) i].store (true); }
    engine->setParams (readParams());
}

EngineParams MichiganProcessor::readParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    EngineParams p;
    p.master = v ("master");
    p.sectionLevel[kSecBass] = v ("sec_bass");   p.sectionLevel[kSecSnare] = v ("sec_snare");
    p.sectionLevel[kSecTenor] = v ("sec_tenor"); p.sectionLevel[kSecCymbal] = v ("sec_cymbal");
    p.tuneSemis = v ("tune");
    p.tension = v ("tension");
    p.humanize = v ("humanize");
    p.recorded = v ("kit_source") < 0.5f;
    p.velSens = v ("vel_sens");
    p.velCurve = v ("vel_curve");
    static const int lengths[4] = { 1, 2, 4, 8 };
    p.fill.style = (int) v ("fill_style");
    p.fill.lengthBeats = lengths[juce::jlimit (0, 3, (int) v ("fill_length"))];
    p.fill.timing = (int) v ("fill_timing");
    p.fill.intensity = v ("fill_intensity");
    p.fill.accent = v ("fill_accent");
    p.fill.hitOnOne = v ("fill_hit") > 0.5f;
    p.cadenceOn = v ("cadence_on") > 0.5f;
    p.cadencePattern = (int) v ("cadence_pattern");
    p.players[kSecBass] = (int) v ("players_bass");   p.players[kSecSnare] = (int) v ("players_snare");
    p.players[kSecTenor] = (int) v ("players_tenor"); p.players[kSecCymbal] = (int) v ("players_cym");
    p.tightness = v ("tightness");
    p.reverb.enabled = v ("rev_on") > 0.5f;
    p.reverb.freeze = v ("rev_freeze") > 0.5f;
    p.reverb.mix = v ("rev_mix");
    p.reverb.size = v ("rev_size");
    p.reverb.decay = v ("rev_decay");
    p.reverb.tone = v ("rev_tone");
    p.reverb.predelayMs = v ("rev_predelay");
    p.reverb.lowCutHz = v ("rev_lowcut");
    for (int i = 0; i < kNumInst; ++i)
    {
        const juce::String id (soundInfo()[(size_t) i].id);
        p.soundOn[i] = v ((id + "_on").toRawUTF8()) > 0.5f;
        p.soundLevel[i] = v ((id + "_level").toRawUTF8());
        p.useSample[i] = v ((id + "_smp").toRawUTF8()) > 0.5f;
    }
    return p;
}

void MichiganProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    // Swap in user samples that the message thread prepared.
    for (int i = 0; i < kNumInst; ++i)
    {
        if (! userChanged[(size_t) i].exchange (false)) continue;
        UserSample* u = userPending[(size_t) i].load();
        userActive[(size_t) i] = u;
        SampleSlot s;
        if (u != nullptr)
        {
            s.loaded = true; s.channels = u->audio.getNumChannels(); s.sampleRate = u->sampleRate;
            s.frames = u->audio.getNumSamples(); s.read = &readUser; s.ctx = u; s.slotIndex = i;
        }
        engine->setSample (i, s);
    }

    engine->setParams (readParams());

    // Song position and tempo from the host.
    bool playing = false; double ppq = 0.0, bpm = 120.0; int beatsPerBar = 4;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            if (auto ts = pos->getTimeSignature()) beatsPerBar = ts->numerator;
        }
    engine->setTransport (playing, ppq, bpm, beatsPerBar);

    if (stopRequested.exchange (false)) { engine->reset(); fillRequested.store (false); }
    if (fillRequested.exchange (false) && ! engine->fillActive()) engine->triggerFill();
    const int aud = auditionInst.exchange (-1);
    if (aud >= 0) engine->noteOn (noteForInst (aud), 110);

    uint32_t before[kNumInst];
    std::copy (std::begin (engine->hits), std::end (engine->hits), before);

    // Render, splitting the block at each MIDI note for sample-accurate timing.
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1)
             : ((size_t) n <= monoRight.size() ? monoRight.data() : L);   // mono output: fold down below
    int pos = 0;
    auto renderTo = [&] (int until)
    {
        while (pos < until)
        {
            const int len = std::min (64, until - pos);
            engine->render (L + pos, R + pos, len);
            pos += len;
        }
    };
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        renderTo (juce::jlimit (0, n, meta.samplePosition));
        if (m.isNoteOn()) engine->noteOn (m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) engine->noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine->reset();
    }
    renderTo (n);
    if (buffer.getNumChannels() < 2 && R != L) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);

    // Panel feedback
    shownTempo.store ((float) engine->tempo());
    shownBand.store (engine->tempoBand());
    shownFill.store (engine->fillActive());
    shownCadence.store (engine->cadenceActive());
    for (int i = 0; i < kNumInst; ++i)
        if (engine->hits[i] != before[i]) hitLight[(size_t) i].store (1.0f);
}

// ---------------------------------------------------------------------------
// User samples (drag a WAV/AIFF/FLAC/MP3 onto a sound)
// ---------------------------------------------------------------------------
bool MichiganProcessor::loadUserSample (int inst, const juce::File& file)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file));
    if (r == nullptr || r->lengthInSamples <= 0) return false;
    auto u = std::make_shared<UserSample>();
    const int len = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 20.0));   // max 20 s
    const int ch = (int) std::min (2u, r->numChannels);
    u->audio.setSize (ch, len);
    r->read (&u->audio, 0, len, 0, true, ch > 1);
    u->sampleRate = r->sampleRate;
    u->path = file.getFullPathName();
    u->name = file.getFileNameWithoutExtension();
    {
        const juce::ScopedLock sl (graveyardLock);
        if (userOwned[(size_t) inst] != nullptr) graveyard.push_back ({ userOwned[(size_t) inst], juce::Time::getMillisecondCounter() });
    }
    userOwned[(size_t) inst] = u;
    userPending[(size_t) inst].store (u.get());
    userChanged[(size_t) inst].store (true);
    return true;
}

void MichiganProcessor::clearUserSample (int inst)
{
    {
        const juce::ScopedLock sl (graveyardLock);
        if (userOwned[(size_t) inst] != nullptr) graveyard.push_back ({ userOwned[(size_t) inst], juce::Time::getMillisecondCounter() });
    }
    userOwned[(size_t) inst] = nullptr;
    userPending[(size_t) inst].store (nullptr);
    userChanged[(size_t) inst].store (true);
}

juce::String MichiganProcessor::userSampleName (int inst) const
{
    return userOwned[(size_t) inst] != nullptr ? userOwned[(size_t) inst]->name : juce::String();
}

// Old samples are freed a few seconds after they were replaced (the audio thread may
// still have been reading them).
void MichiganProcessor::timerCallback()
{
    const juce::ScopedLock sl (graveyardLock);
    const auto now = juce::Time::getMillisecondCounter();
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(),
                                     [now] (auto& g) { return now - g.second > 3000; }), graveyard.end());
}

// ---------------------------------------------------------------------------
// Presets
// ---------------------------------------------------------------------------
int MichiganProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String MichiganProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void MichiganProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

// ---------------------------------------------------------------------------
// State: parameters + your samples (by file path)
// ---------------------------------------------------------------------------
void MichiganProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    for (int i = 0; i < kNumInst; ++i)
        state.setProperty (juce::Identifier (juce::String ("sample_") + soundInfo()[(size_t) i].id),
                           userOwned[(size_t) i] != nullptr ? userOwned[(size_t) i]->path : juce::String(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void MichiganProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid()) return;
    apvts.replaceState (state);
    currentProgram = state.getProperty ("program", 0);
    for (int i = 0; i < kNumInst; ++i)
    {
        const juce::String path = state.getProperty (juce::Identifier (juce::String ("sample_") + soundInfo()[(size_t) i].id)).toString();
        if (path.isNotEmpty() && juce::File (path).existsAsFile()) loadUserSample (i, juce::File (path));
        else clearUserSample (i);
    }
}

// ---------------------------------------------------------------------------
// Drag MIDI: the groove with a fill landing on the last bar, as a MIDI file
// ---------------------------------------------------------------------------
juce::File MichiganProcessor::exportGrooveMidi (int bars, bool fillOnly)
{
    const EngineParams p = readParams();
    ConductorParams cp;
    cp.fill = p.fill; cp.fill.humanize = p.humanize; cp.fill.timing = kTimingLand;
    cp.cadenceOn = ! fillOnly; cp.cadencePattern = p.cadencePattern;
    if (fillOnly) bars = (p.fill.lengthBeats + 3) / 4;          // the bar(s) the fill sits in
    const double bpm = juce::jlimit (40.0, 240.0, (double) shownTempo.load());
    Conductor c; c.setParams (cp);

    const float sr = 48000.0f; const int block = 64; const double ppqPerBlock = block * bpm / 60.0 / sr;
    const int ticksPerQuarter = 960;
    juce::MidiMessageSequence seq;
    Strike strikes[Conductor::kMaxStrikes];
    const double total = bars * 4.0;
    const double fillAt = fillOnly ? 0.0 : total - 4.0 - cp.fill.lengthBeats + 0.5;   // press during the bar before the last
    bool pressed = false;
    for (double ppq = 0.0; ppq < total + 1.0; ppq += ppqPerBlock)
    {
        c.setTransport (true, ppq, bpm, 4);
        if (! pressed && ppq >= std::max (0.0, fillAt)) { c.triggerFill (0.85f); pressed = true; }
        const int ns = c.advance (block, sr, strikes);
        for (int i = 0; i < ns; ++i)
        {
            const double at = ppq + strikes[i].offset * bpm / 60.0 / sr;
            if (at >= total + 0.25) continue;               // keep the final hit, nothing after it
            const int note = noteForInst (strikes[i].inst);
            const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) std::lround (strikes[i].vel * 127.0f));
            const double tick = std::max (0.0, at) * ticksPerQuarter;
            seq.addEvent (juce::MidiMessage::noteOn (10, note, vel), tick);
            seq.addEvent (juce::MidiMessage::noteOff (10, note), tick + 60.0);
        }
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote (ticksPerQuarter);
    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / bpm)), 0.0);
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
    mf.addTrack (meta); mf.addTrack (seq);

    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Michigan Drumline").getChildFile ("MIDI");
    dir.createDirectory();
    const juce::String patternName = fillOnly ? "Fill" : kPatterns[cp.cadencePattern].replace (" ", "");
    auto file = dir.getNonexistentChildFile ("Michigan Drumline " + patternName + " " + juce::String ((int) std::lround (bpm)) + "bpm", ".mid");
    juce::FileOutputStream out (file);
    if (out.openedOk()) mf.writeTo (out);
    return file;
}

// ---------------------------------------------------------------------------
// STOP
// ---------------------------------------------------------------------------
void MichiganProcessor::requestStop()
{
    if (auto* p = apvts.getParameter ("cadence_on")) p->setValueNotifyingHost (0.0f);
    stopRequested.store (true);
}

// ---------------------------------------------------------------------------
// Drag AUDIO: the groove with a fill, rendered with the current sounds to a WAV file
// ---------------------------------------------------------------------------
juce::File MichiganProcessor::exportGrooveAudio (int bars, bool fillOnly)
{
    const double sr = 48000.0;
    auto e = std::make_unique<Engine>();               // a separate engine: the live one keeps playing
    e->init ((float) sr);
    for (int i = 0; i < kNumFactorySlots; ++i)
    {
        if (factory[(size_t) i].empty()) continue;
        SampleSlot s; s.loaded = true; s.channels = 1; s.sampleRate = factoryRate[(size_t) i];
        s.frames = (int64_t) factory[(size_t) i].size(); s.read = &readFactory; s.ctx = this; s.slotIndex = i;
        e->setFactorySample (i, s);
    }
    for (int i = 0; i < kNumInst; ++i)
        if (auto u = userOwned[(size_t) i])
        {
            SampleSlot s; s.loaded = true; s.channels = u->audio.getNumChannels(); s.sampleRate = u->sampleRate;
            s.frames = u->audio.getNumSamples(); s.read = &readUser; s.ctx = u.get(); s.slotIndex = i;
            e->setSample (i, s);
        }
    EngineParams p = readParams();
    p.cadenceOn = ! fillOnly; p.fill.timing = kTimingLand;
    e->setParams (p);
    if (fillOnly) bars = (p.fill.lengthBeats + 3) / 4;          // the bar(s) the fill sits in

    const double bpm = juce::jlimit (40.0, 240.0, (double) shownTempo.load());
    const double total = bars * 4.0;
    const double fillAt = fillOnly ? 0.0 : std::max (0.0, total - 4.0 - p.fill.lengthBeats + 0.5);
    const int tail = (int) (sr * 2.5);
    const int length = (int) std::ceil ((total + 0.25) * 60.0 / bpm * sr) + tail;
    juce::AudioBuffer<float> out (2, length);
    out.clear();
    bool pressed = false, stopped = false;
    double ppq = 0.0;
    for (int pos = 0; pos < length; pos += 64)
    {
        const int n = std::min (64, length - pos);
        e->setTransport (true, ppq, bpm, 4);
        if (! pressed && ppq >= fillAt) { e->triggerFill(); pressed = true; }
        if (! stopped && ppq >= total + 0.25) { p.cadenceOn = false; e->setParams (p); stopped = true; }   // end after the hit
        e->render (out.getWritePointer (0, pos), out.getWritePointer (1, pos), n);
        ppq += n * bpm / 60.0 / sr;
    }
    // trim the silent end of the tail
    int last = length - 1;
    while (last > 0 && std::abs (out.getSample (0, last)) < 1.0e-4f && std::abs (out.getSample (1, last)) < 1.0e-4f) --last;
    const int keep = std::min (length, last + (int) (0.05 * sr));

    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Michigan Drumline").getChildFile ("Audio");
    dir.createDirectory();
    const juce::String patternName = fillOnly ? "Fill" : kPatterns[p.cadencePattern].replace (" ", "");
    auto file = dir.getNonexistentChildFile ("Michigan Drumline " + patternName + " " + juce::String ((int) std::lround (bpm)) + "bpm", ".wav");
    juce::WavAudioFormat wav;
    if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0)))
        w->writeFromAudioSampleBuffer (out, 0, keep);
    return file;
}

juce::AudioProcessorEditor* MichiganProcessor::createEditor() { return new MichiganEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MichiganProcessor(); }
