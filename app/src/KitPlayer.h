#pragma once
// Sample playback for user kits: velocity layers, round robins (never the same sample twice in
// a row), per-drum gain/pan/tune/decay, hi-hat and crash choking, click-free voice stealing.
// Kits load on a background thread and are swapped in without locking the audio thread.
#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <memory>

#include "DrumMixer.h"
#include "notecomm/SampleKit.h"

struct LoadedKit {
    struct Sample { juce::AudioBuffer<float> audio; double sampleRate = 44100; std::string path; };
    struct Layer { int velLo, velHi; std::vector<std::shared_ptr<const Sample>> rr; };
    struct Slot { std::vector<Layer> layers; float gain = 1, pan = 0; double rate = 1; double decay = 1; };
    nc::SampleKitDef def;
    std::array<Slot, nc::kArticulationCount> slots;
    std::array<int, nc::kArticulationCount> resolved{};  // articulation actually used (-1 = none)
    juce::StringArray missing;                             // files that could not be read
    int64_t bytes = 0;
};

// Loads every file of a kit definition (shared files are read once). Runs off the audio thread.
// Samples already in `previous` are reused, so mix changes (gain/pan/tune/decay) are instant.
std::shared_ptr<const LoadedKit> loadKit(const nc::SampleKitDef& def, juce::AudioFormatManager& formats,
                                        std::shared_ptr<const LoadedKit> previous = nullptr);

class KitPlayer {
public:
    void prepare(double sampleRate);
    void setKit(std::shared_ptr<const LoadedKit> kit);           // message thread
    std::shared_ptr<const LoadedKit> kit() const { return latest; }  // message thread
    bool canPlay(nc::Articulation a) const;                     // audio thread, after beginBlock()
    void beginBlock();                                           // audio thread: picks up a new kit
    void trigger(nc::Articulation a, int velocity, int offset); // audio thread
    void render(mix::DrumMixer& mixer, int num);  // each drum into its mixer channel
    void reset();
    float gain = 0.8f;
    void collect();  // message thread: frees kits the audio thread no longer uses (never freed on the audio thread)

private:
    struct Voice {
        const LoadedKit::Sample* sample = nullptr;
        double pos = 0, rate = 1;
        float gl = 1, gr = 1;
        float fade = 1, fadeStep = 0;
        double fadeStart = 1e18;     // sample position where the decay fade begins
        double fadeLen = 1;
        int delay = 0;
        nc::Articulation art{};
        bool active = false;
        int age = 0;
    };
    void choke(nc::KitPiece piece, nc::Articulation except, double ms);

    double sr = 44100;
    // Lock-free kit hand-over: the message thread owns every kit (owned) and publishes the newest
    // in `live`; the audio thread announces the kit it plays from in `inUse` (a hazard pointer),
    // so collect() never frees a kit that voices may still read.
    std::vector<std::shared_ptr<const LoadedKit>> owned;  // message thread
    std::shared_ptr<const LoadedKit> latest;               // message thread
    std::atomic<const LoadedKit*> live{nullptr};
    std::atomic<const LoadedKit*> inUse{nullptr};
    const LoadedKit* current = nullptr;                    // audio thread only
    std::array<Voice, 64> voices{};
    std::array<std::array<int, 16>, nc::kArticulationCount> lastRR{};
    juce::Random rnd{77};
};
