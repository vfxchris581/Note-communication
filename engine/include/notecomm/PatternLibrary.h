#pragma once
// Pattern library: a factory collection of original drum patterns (written by this engine from
// curated per-genre recipes, so no third-party MIDI is involved) plus the user's own patterns,
// with search, filters and favorites.
#include <set>
#include <string>
#include <vector>

#include "notecomm/Json.h"
#include "notecomm/Song.h"

namespace nc {

struct PatternInfo {
    std::string id;                  // stable: favorites refer to it
    std::string name;
    Genre genre = Genre::Death;
    double bpm = 180;
    TimeSignature timeSig;
    SkillLevel skill = SkillLevel::Professional;
    SectionType section = SectionType::Verse;
    GrooveStyle groove = GrooveStyle::StraightBeat;
    std::string technique;           // e.g. "Gravity Blast", "Triple-Kick Bursts", "Tom Run fill"
    std::vector<std::string> tags;   // extra search words
    int bars = 2;
    bool user = false;

    // Factory patterns: the recipe the engine writes them from.
    SectionParams params;
    PerformanceControls controls;
    uint64_t seed = 1;
    // User patterns: the notes themselves (ticks relative to the pattern start).
    std::vector<Hit> hits;
};

// The factory library: several hundred patterns across every genre, section type, groove,
// meter and difficulty. Built once; identical on every platform.
const std::vector<PatternInfo>& factoryPatterns();

// Writes the pattern's notes. `base` supplies the kit, humanization and lead foot.
// For a factory pattern the result is regenerated deterministically from its recipe.
std::vector<Hit> renderPattern(const PatternInfo& p, const GenerationSettings& base);
// A one-section song holding the pattern (for preview, insertion and MIDI export).
Song patternSong(const PatternInfo& p, const GenerationSettings& base);

// Puts the pattern into `song` as a section at `at` (or in place of section `at` when `replace`).
// The section keeps the pattern's notes, tempo and meter (as section overrides where they differ
// from the song) and is locked, so "regenerate all" keeps it. The section before it is rewritten
// (unless locked) so its transition fill leads into the pattern.
void insertPattern(Song& song, const PatternInfo& p, size_t at, bool replace);

// A user pattern from a section of a song (its notes, tempo, meter, type and resolved style).
PatternInfo patternFromSection(const Song& song, size_t index, const std::string& name, const std::vector<std::string>& tags = {});

Json patternToJson(const PatternInfo& p);
PatternInfo patternFromJson(const Json& j);  // throws JsonError on malformed data
Json patternsToJson(const std::vector<PatternInfo>& list);
std::vector<PatternInfo> patternsFromJson(const Json& j);

struct PatternQuery {
    std::string text;                // words matched against name, genre, section, groove, technique, tags
    int genre = -1;                  // -1 = any
    int section = -1;
    int groove = -1;
    int skill = -1;
    int meterNum = 0, meterDen = 0;  // 0 = any
    double bpmMin = 0, bpmMax = 1000;
    enum class Source { All, Factory, User } source = Source::All;
    bool favoritesOnly = false;
    std::set<std::string> favorites;
};
// Indices into `all` of the patterns that match, in library order.
std::vector<size_t> searchPatterns(const std::vector<PatternInfo>& all, const PatternQuery& q);

}  // namespace nc
