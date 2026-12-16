#pragma once
// Note-editing operations used by the MIDI editor (kept in the engine so they are unit-tested
// and identical in every front end). Indices refer to positions in the hit vector.
#include <vector>

#include "notecomm/Humanizer.h"
#include "notecomm/Types.h"

namespace nc {
namespace edit {

// Add a user note at a grid position (replaces an existing note of the same articulation there).
size_t addNote(std::vector<Hit>& hits, Tick tick, Articulation art, int velocity, int length = kPPQ / 8);
void removeNotes(std::vector<Hit>& hits, std::vector<size_t> indices);
// Move notes in time (and optionally to another articulation row). Clamped to [0, maxTick).
void moveNotes(std::vector<Hit>& hits, const std::vector<size_t>& indices, Tick delta, Tick maxTick);
void setArticulation(std::vector<Hit>& hits, const std::vector<size_t>& indices, Articulation art);
void setVelocity(std::vector<Hit>& hits, const std::vector<size_t>& indices, int velocity);
void scaleVelocity(std::vector<Hit>& hits, const std::vector<size_t>& indices, double factor, int offset = 0);
void setLength(std::vector<Hit>& hits, const std::vector<size_t>& indices, int length);
// Snap to grid with a strength of 0..1 (1 = hard quantize). Updates both grid and performed time.
void quantize(std::vector<Hit>& hits, const std::vector<size_t>& indices, Tick grid, double strength);
// Swing: every second grid step (the off-beat of each pair) moves later. percent = 50 is straight,
// 66.7 is a triplet (2:1) swing, 75 is a dotted (3:1) swing. Only notes on the grid move.
void swing(std::vector<Hit>& hits, const std::vector<size_t>& indices, Tick grid, double percent);
// Re-run the humanizer on the selected notes only (others keep their timing and velocity).
void humanize(std::vector<Hit>& hits, const std::vector<size_t>& indices, const HumanizeContext& ctx);
// Clipboard: notes are stored relative to the earliest selected note.
std::vector<Hit> copy(const std::vector<Hit>& hits, const std::vector<size_t>& indices);
std::vector<size_t> paste(std::vector<Hit>& hits, const std::vector<Hit>& clip, Tick at, Tick maxTick);
// A run of hits on one drum, e.g. "3 kicks", "8 snare 16ths with a crescendo", "12 tom 32nds".
struct HitRun {
    Articulation art = Articulation::Kick;
    int count = 3;                   // 1..256
    Tick start = 0;                  // position of the first hit (section ticks)
    Tick spacing = kSixteenth;       // distance between hits
    int velocity = 110;              // 1..127
    int accentEvery = 0;             // 0 = none, else every Nth hit (starting with the first) is accented
    int accentBoost = 14;
    int crescendo = 0;               // velocity change from the first hit to the last (-60..60)
    enum class Feet { Alternate, RightOnly, LeftOnly } feet = Feet::Alternate;  // kicks only
    bool leadRight = true;           // which hand/foot starts an alternating run
    bool replace = true;             // remove this drum's other notes inside the run first
};
// Adds the run as user notes (kept by regeneration of other notes, never removed by the
// physical model). Hits past maxTick are not written. Returns the indices of the new notes.
std::vector<size_t> addRun(std::vector<Hit>& hits, const HitRun& run, Tick maxTick);

// Re-sorts and returns the new positions of the given hits (useful after edits).
void sortKeepingSelection(std::vector<Hit>& hits, std::vector<size_t>& selection);

}  // namespace edit
}  // namespace nc
