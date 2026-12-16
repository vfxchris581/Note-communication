#pragma once
// MIDI output monitor: what the plug-in is sending to the drum instrument right now.
// Activity lights per drum group, the last few hundred note-ons and a running count.
#include <deque>

#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

class MidiMonitor : public juce::Component, private juce::Timer {
public:
    explicit MidiMonitor(NoteCommProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
    // Called by the editor's timer and by tests: takes new events from the processor.
    void poll();
    int shownCount() const { return static_cast<int>(log.size()); }

private:
    void timerCallback() override { poll(); }
    NoteCommProcessor& proc;
    std::deque<MonitorEvent> log;   // newest first
    std::array<float, 5> glow{};    // per TrackGroup, decays
    std::array<int, 5> lastVel{};
    uint64_t total = 0;
    juce::TextButton clearBtn{"Clear"};
};
