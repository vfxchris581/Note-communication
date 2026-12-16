#include "notecomm/Params.h"

namespace nc {

namespace {
template <typename E, size_t N>
bool lookup(const char* const (&ids)[N], const std::string& s, E& out) {
    for (size_t i = 0; i < N; ++i)
        if (s == ids[i]) { out = static_cast<E>(i); return true; }
    return false;
}

const char* const kGenreIds[] = {"heavy", "thrash", "death", "techdeath", "prog", "metalcore", "deathcore", "black",
                                 "power", "groove", "djent", "industrial", "doom", "melodeath", "grind", "hardcore",
                                 "sludge", "numetal", "symphonic", "speed", "traditional", "modern"};
const char* const kGenreNames[] = {"Heavy Metal", "Thrash Metal", "Death Metal", "Technical Death Metal",
                                   "Progressive Metal", "Metalcore", "Deathcore", "Black Metal", "Power Metal",
                                   "Groove Metal", "Djent", "Industrial Metal", "Doom Metal", "Melodic Death Metal",
                                   "Grindcore", "Hardcore", "Sludge Metal", "Nu Metal", "Symphonic Metal", "Speed Metal",
                                   "Traditional Metal", "Modern Metal"};
const char* const kSectionIds[] = {"intro", "verse", "prechorus", "chorus", "bridge", "breakdown", "solo",
                                   "interlude", "outro", "ending"};
const char* const kSectionNames[] = {"Intro", "Verse", "Pre-Chorus", "Chorus", "Bridge", "Breakdown", "Solo",
                                     "Interlude", "Outro", "Ending"};
const char* const kGrooveIds[] = {"auto", "straight", "halftime", "doubletime", "skank", "dbeat", "doublebass",
                                  "gallop", "blast", "breakdown", "djent", "polyrhythm", "doom", "tomgroove", "shuffle",
                                  "bounce"};
const char* const kGrooveNames[] = {"Auto", "Straight Beat", "Half-Time", "Double-Time", "Thrash Skank", "D-Beat",
                                    "Double Bass", "Gallop", "Blast Beat", "Breakdown", "Djent Syncopation",
                                    "Polyrhythm", "Doom", "Tom Groove", "Shuffle", "Bounce"};
const char* const kBlastIds[] = {"auto", "traditional", "alternate", "bomb", "gravity", "hyper", "kick_snare",
                                 "snare_led", "cymbal_led", "hammer", "technical"};
const char* const kBlastNames[] = {"Auto", "Traditional", "Alternate", "Bomb Blast", "Gravity Blast", "Hyper Blast",
                                   "Kick/Snare Alternating", "Snare-Led", "Cymbal-Led", "Hammer Blast",
                                   "Technical Combination"};
const char* const kKickIds[] = {"auto", "groove", "16", "32", "16t", "32t", "gallop", "reverse_gallop", "alt8",
                                "bursts", "syncopated", "kick_cymbal", "variable", "triples", "single"};
const char* const kKickNames[] = {"Auto", "Groove Kicks", "Continuous 16ths", "32nd Notes", "16th Triplets",
                                  "32nd Triplets", "Gallop", "Reverse Gallop", "Alternating 8ths", "Bursts",
                                  "Syncopated (riff-locked)", "Kick + Cymbal", "Variable Speed", "Triple-Kick Bursts",
                                  "Single Kick"};
const char* const kFootIds[] = {"auto", "alternate", "lead_on_beats", "doubles", "single_foot"};
const char* const kFootNames[] = {"Auto", "Alternating (R L R L)", "Lead Foot on Beats", "Doubles (R R L L)", "Single Foot"};
const char* const kHatOpenIds[] = {"auto", "none", "offbeats", "bar_end", "two_bar_end", "two_and_four_and"};
const char* const kHatOpenNames[] = {"Auto", "Always Closed", "Open on Every \"and\"", "Open at Bar End",
                                     "Open Every 2 Bars", "Open on 2& and 4&"};
const char* const kHatFootIds[] = {"auto", "none", "quarters", "offbeats", "splash_2_4", "splash_offbeats"};
const char* const kHatFootNames[] = {"Auto", "None", "Pedal on Beats", "Pedal on \"and\"", "Foot Splash on 2 and 4",
                                     "Foot Splash on \"and\""};
const char* const kCymbalIds[] = {"auto", "hihat", "hihat_open", "ride", "ride_bell", "china", "crash", "stack"};
const char* const kFillIds[] = {"auto", "snare_roll", "tom_run", "kick_snare", "double_bass", "16th", "32nd",
                                "triplet", "technical", "blast_transition", "cymbal_stabs", "progressive",
                                "tom_combo", "ending"};
const char* const kFillNames[] = {"Auto", "Snare Roll", "Tom Run", "Kick/Snare Linear", "Double-Bass Fill",
                                  "16th-Note Fill", "32nd-Note Fill", "Triplet Fill", "Technical", "Blast Transition",
                                  "Cymbal Stabs", "Progressive", "Tom Combination", "Ending"};
}  // namespace

static_assert(sizeof(kGenreIds) / sizeof(kGenreIds[0]) == kGenreCount, "genre ids");
static_assert(sizeof(kGenreNames) / sizeof(kGenreNames[0]) == kGenreCount, "genre names");
static_assert(sizeof(kGrooveIds) / sizeof(kGrooveIds[0]) == kGrooveStyleCount, "groove ids");
static_assert(sizeof(kGrooveNames) / sizeof(kGrooveNames[0]) == kGrooveStyleCount, "groove names");
static_assert(sizeof(kKickIds) / sizeof(kKickIds[0]) == kKickPatternCount, "kick ids");
static_assert(sizeof(kKickNames) / sizeof(kKickNames[0]) == kKickPatternCount, "kick names");
static_assert(sizeof(kFootIds) / sizeof(kFootIds[0]) == kFootPatternCount, "foot ids");
static_assert(sizeof(kHatOpenIds) / sizeof(kHatOpenIds[0]) == kHatOpeningCount, "hat opening ids");
static_assert(sizeof(kHatFootIds) / sizeof(kHatFootIds[0]) == kHatFootCount, "hat foot ids");

const char* genreId(Genre g) { return kGenreIds[static_cast<int>(g)]; }
const char* genreName(Genre g) { return kGenreNames[static_cast<int>(g)]; }
bool genreFromId(const std::string& s, Genre& o) { return lookup(kGenreIds, s, o); }
const char* sectionTypeId(SectionType t) { return kSectionIds[static_cast<int>(t)]; }
const char* sectionTypeName(SectionType t) { return kSectionNames[static_cast<int>(t)]; }
bool sectionTypeFromId(const std::string& s, SectionType& o) { return lookup(kSectionIds, s, o); }
const char* grooveStyleId(GrooveStyle g) { return kGrooveIds[static_cast<int>(g)]; }
const char* grooveStyleName(GrooveStyle g) { return kGrooveNames[static_cast<int>(g)]; }
bool grooveStyleFromId(const std::string& s, GrooveStyle& o) { return lookup(kGrooveIds, s, o); }
const char* blastStyleId(BlastStyle b) { return kBlastIds[static_cast<int>(b)]; }
const char* blastStyleName(BlastStyle b) { return kBlastNames[static_cast<int>(b)]; }
bool blastStyleFromId(const std::string& s, BlastStyle& o) { return lookup(kBlastIds, s, o); }
const char* kickPatternId(KickPattern k) { return kKickIds[static_cast<int>(k)]; }
const char* kickPatternName(KickPattern k) { return kKickNames[static_cast<int>(k)]; }
bool kickPatternFromId(const std::string& s, KickPattern& o) { return lookup(kKickIds, s, o); }
const char* footPatternId(FootPattern f) { return kFootIds[static_cast<int>(f)]; }
const char* footPatternName(FootPattern f) { return kFootNames[static_cast<int>(f)]; }
bool footPatternFromId(const std::string& s, FootPattern& o) { return lookup(kFootIds, s, o); }
const char* hatOpeningId(HatOpening h) { return kHatOpenIds[static_cast<int>(h)]; }
const char* hatOpeningName(HatOpening h) { return kHatOpenNames[static_cast<int>(h)]; }
bool hatOpeningFromId(const std::string& s, HatOpening& o) { return lookup(kHatOpenIds, s, o); }
const char* hatFootId(HatFoot h) { return kHatFootIds[static_cast<int>(h)]; }
const char* hatFootName(HatFoot h) { return kHatFootNames[static_cast<int>(h)]; }
bool hatFootFromId(const std::string& s, HatFoot& o) { return lookup(kHatFootIds, s, o); }
const char* cymbalVoiceId(CymbalVoice c) { return kCymbalIds[static_cast<int>(c)]; }
bool cymbalVoiceFromId(const std::string& s, CymbalVoice& o) { return lookup(kCymbalIds, s, o); }
const char* fillStyleId(FillStyle f) { return kFillIds[static_cast<int>(f)]; }
const char* fillStyleName(FillStyle f) { return kFillNames[static_cast<int>(f)]; }
bool fillStyleFromId(const std::string& s, FillStyle& o) { return lookup(kFillIds, s, o); }

}  // namespace nc
