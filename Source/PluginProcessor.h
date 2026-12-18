// Michigan Drumline - HBCU-style marching drumline instrument (VST3 / AU / Standalone).
// The sound engine (Source/dsp) is the same one used by the Reason Rack Extension version.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "Engine.h"

// One sound of the kit, for the editor and parameter IDs.
struct SoundInfo { const char* id; const char* name; const char* key; int section; };
const std::array<SoundInfo, br::kNumInst>& soundInfo();

class MichiganProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    MichiganProcessor();
    ~MichiganProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Michigan Drumline"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // Presets (factory programs)
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- used by the editor ----
    juce::AudioProcessorValueTreeState apvts;
    void requestFill()                { fillRequested.store (true); }
    void requestStop();               // stops the groove, fills and every ringing sound
    void audition (int inst)          { auditionInst.store (inst); }
    bool loadUserSample (int inst, const juce::File& file);   // message thread
    void clearUserSample (int inst);                          // message thread
    juce::String userSampleName (int inst) const;
    // Writes the groove + a fill as a MIDI file (to drag into the DAW). Returns the file.
    // fillOnly: just the fill and its hit, starting on a bar line with the hit on the next one.
    juce::File exportGrooveMidi (int bars, bool fillOnly = false);
    // Renders the same groove + fill (or the fill alone) to a WAV file with the current sounds.
    juce::File exportGrooveAudio (int bars, bool fillOnly = false);

    std::atomic<float> shownTempo { 120.0f };
    std::atomic<int>   shownBand { 1 };
    std::atomic<bool>  shownFill { false }, shownCadence { false };
    std::array<std::atomic<float>, br::kNumInst> hitLight {};    // flashes when a sound plays

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    br::EngineParams readParams() const;
    void timerCallback() override;

    struct UserSample {
        juce::AudioBuffer<float> audio;
        double sampleRate = 44100.0;
        juce::String path, name;
    };
    static void readUser (void* ctx, int slot, int64_t start, int64_t end, float* out);
    static void readFactory (void* ctx, int slot, int64_t start, int64_t end, float* out);

    std::unique_ptr<br::Engine> engine;
    double sampleRate = 44100.0;
    std::vector<std::vector<float>> factory;            // decoded factory recordings
    std::vector<double> factoryRate;
    std::vector<float> monoRight;                       // right channel scratch for mono outputs

    // User samples: the message thread prepares them, the audio thread swaps them in.
    std::array<std::shared_ptr<UserSample>, br::kNumInst> userOwned;      // message thread
    std::array<std::atomic<UserSample*>, br::kNumInst> userPending {};    // published to audio thread
    std::array<UserSample*, br::kNumInst> userActive {};                  // audio thread only
    std::array<std::atomic<bool>, br::kNumInst> userChanged {};
    std::vector<std::pair<std::shared_ptr<UserSample>, juce::uint32>> graveyard;   // freed later
    juce::CriticalSection graveyardLock;

    std::atomic<bool> fillRequested { false }, stopRequested { false };
    std::atomic<int> auditionInst { -1 };
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MichiganProcessor)
};
