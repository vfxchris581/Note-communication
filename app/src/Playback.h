#pragma once
// Real-time playback data: the song flattened into note-on/note-off events on the musical
// (PPQ) timeline, already mapped to MIDI notes. Built on the message thread, read lock-free
// by the audio thread through an atomically swapped shared_ptr.
#include <array>
#include <memory>
#include <vector>

#include "notecomm/DrumMap.h"
#include "notecomm/Song.h"

struct PlayEvent {
    nc::Tick tick;
    int note;           // MIDI note (mapped)
    int velocity;       // 0 = note-off
    nc::Articulation art;
};

struct PlaybackData {
    std::vector<PlayEvent> events;       // sorted by tick, note-offs first at equal ticks
    nc::Tick length = 0;                // song length in ticks
    std::vector<std::pair<nc::Tick, double>> tempo;  // section tempo map (used when not host-synced)
    int channel = 10;
    std::array<int, nc::kArticulationCount> noteOf{};  // mapped note per articulation (-1 = none)
    std::array<int, 128> articulationOf{};               // reverse map for MIDI input (-1 = none)
    nc::Tick loopStart = 0, loopEnd = 0;  // loop region (selected section); empty = no loop
    double tickToSeconds(nc::Tick t) const;
    double ticksForSeconds(nc::Tick from, double seconds) const;  // fractional ticks at the tempo in force at `from`
    size_t firstEventAtOrAfter(nc::Tick t) const;
};

std::shared_ptr<const PlaybackData> buildPlayback(const nc::Song& song, const nc::DrumMap& map,
                                                  const std::array<bool, nc::kArticulationCount>& audible,
                                                  int loopSection);
