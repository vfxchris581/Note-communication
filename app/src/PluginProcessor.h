#pragma once
// The Note Communication audio processor: shared by the VST3 plugin and the standalone application.
// It owns the song model, plays the generated drum part as MIDI (and through the preview kit)
// locked to the host's musical timeline, and saves everything into the host project.
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

#include "AppState.h"
#include "DrumMixer.h"
#include "DrumSynth.h"
#include "KitPlayer.h"
#include "MidiMonitorFeed.h"
#include "Playback.h"

class NoteCommProcessor : public juce::AudioProcessor, private juce::ChangeListener, private juce::Timer {
public:
    NoteCommProcessor();
    ~NoteCommProcessor() override;

    void prepareToPlay(double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Note Communication"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    AppState state;
    juce::AudioProcessorValueTreeState params;

    // Transport (UI → audio).
    std::atomic<bool> internalPlaying{false};
    std::atomic<bool> loopSelection{false};
    std::atomic<bool> followHost{true};
    // Follow an external MIDI clock on the MIDI input (Start / Stop / Continue / Song Position /
    // 24 clocks per quarter note), e.g. the standalone app slaved to a hardware sequencer or DAW.
    std::atomic<bool> followMidiClock{false};
    std::atomic<double> clockBpm{0};          // measured tempo of the incoming clock (UI)
    std::atomic<bool> clockRunning{false};    // after Start/Continue, until Stop (UI)
    std::atomic<bool> previewKit{true};      // audio preview on/off
    std::atomic<bool> useSampleKit{false};   // false = built-in synth kit, true = the loaded sample kit
    std::atomic<bool> fillGapsWithSynth{true};
    mix::DrumMixer mixer;                  // console for the preview kit (UI writes its atomics)
    void setRoomReturn(float linear);      // "Built-in room" slider = room return fader
    float roomReturn() const;

    // Sample kits (message thread).
    void loadSampleKit(const nc::SampleKitDef& def, const juce::File& file = {});
    void clearSampleKit();
    const nc::SampleKitDef& sampleKitDef() const { return kitDef; }
    juce::File sampleKitFile() const { return kitFile; }
    bool hasSampleKit() const { return kitDef.sampleCount() > 0; }
    juce::String sampleKitStatus() const { return kitStatus; }
    std::function<void()> onKitLoaded;  // UI refresh hook (message thread)
    std::atomic<bool> midiOut{true};
    std::atomic<bool> syncTempoFromHost{true};
    void play(nc::Tick from);
    void stop();
    void rebuildPlayback();
    void audition(nc::Articulation a, int velocity);  // preview one drum (thread-safe)

    // Audio → UI.
    MidiMonitorFeed monitor;               // every note-on sent to the MIDI output
    std::atomic<int64_t> playheadTick{-1};
    std::atomic<double> hostBpm{0};
    std::atomic<int> hostNum{0}, hostDen{0};
    std::atomic<bool> hostPlaying{false};
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void changeListenerCallback(juce::ChangeBroadcaster*) override { rebuildPlayback(); }
    void timerCallback() override;
    bool humanizeFromHost(bool changed);
    void pushSettingsToParams();
    bool pullParamsIntoSettings();
    void emitRange(const PlaybackData& pd, nc::Tick a, nc::Tick b, int sampleStart, int sampleSpan, juce::MidiBuffer& out);
    void allNotesOff(juce::MidiBuffer& out, int samplePos, int channel);
    const PlaybackData* acquirePlayback() noexcept;  // audio thread
    void retirePlayback();                            // message thread

    // Playback data handed to the audio thread without locks or frees on that thread:
    // the message thread owns every PlaybackData (playbackOwned) and publishes the current one
    // through livePlayback. The audio thread announces the one it is reading in audioInUse
    // (a hazard pointer), so the message thread never frees it while it is in use.
    std::vector<std::shared_ptr<const PlaybackData>> playbackOwned;
    std::atomic<const PlaybackData*> livePlayback{nullptr};
    std::atomic<const PlaybackData*> audioInUse{nullptr};
    juce::MidiBuffer outBuffer;  // reused every block (pre-sized in prepareToPlay)
    int sentChannel = 10;        // channel of the notes currently sounding (audio thread)
    DrumSynth synth;
    KitPlayer sampler;
    nc::SampleKitDef kitDef;
    juce::File kitFile;
    juce::String kitStatus = "Built-in kit";
    juce::ThreadPool kitLoader{1};
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    int kitGeneration = 0;
    void previewTrigger(nc::Articulation a, int velocity, int offset);
    double sampleRate = 44100;
    double internalPos = 0;   // fractional ticks: no drift from rounding per block
    // MIDI clock follower state (audio thread).
    int64_t samplesElapsed = 0;
    int64_t lastClockSample = -1, clockAnchorSample = 0;
    double clockAnchorPpq = 0, clockTempo = 0;
    bool clockRolling = false, clockJumped = false, clockAwaitPulse = false;
    nc::Tick clockLastTick = -1;
    nc::Tick lastEnd = -1;
    bool wasPlaying = false;
    std::array<int, 128> activeNotes{};
    std::atomic<int64_t> pendingStart{-1};
    std::atomic<bool> pendingStop{false};
    bool pushingParams = false;
    juce::AbstractFifo auditionFifo{64};
    std::array<std::pair<int, int>, 64> auditionQueue{};
    std::array<int, 128> auditionOff{};  // samples until note-off for auditioned notes
};
