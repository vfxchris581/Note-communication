// Pattern library: the factory collection, rendering, user patterns, search and favorites.
#include <cmath>
#include <map>
#include <set>

#include "TestHelpers.h"
#include "notecomm/Genre.h"
#include "notecomm/PatternLibrary.h"

using namespace nc;
using th::validateSection;

TEST("pattern library: a substantial factory collection covering every genre, section, groove, meter and skill") {
    const auto& lib = factoryPatterns();
    CHECK_MSG(lib.size() >= 300, "factory patterns: " << lib.size());
    std::set<std::string> ids;
    std::map<int, int> perGenre;
    std::set<int> sections, grooves, skills, blasts, kicks, fills;
    std::set<std::pair<int, int>> meters;
    for (const auto& p : lib) {
        CHECK_MSG(ids.insert(p.id).second, "duplicate id " << p.id);
        CHECK(!p.name.empty() && !p.technique.empty() && !p.user && p.bars >= 1);
        const auto& prof = genreProfile(p.genre);
        CHECK_MSG(p.bpm >= prof.bpmMin - 0.5 && p.bpm <= prof.bpmMax + 0.5, p.id << " tempo " << p.bpm);
        perGenre[static_cast<int>(p.genre)]++;
        sections.insert(static_cast<int>(p.section));
        grooves.insert(static_cast<int>(p.groove));
        skills.insert(static_cast<int>(p.skill));
        meters.insert({p.timeSig.num, p.timeSig.den});
        if (p.groove == GrooveStyle::Blast) blasts.insert(static_cast<int>(p.params.blast));
        if (p.params.kick != KickPattern::Auto) kicks.insert(static_cast<int>(p.params.kick));
        if (p.params.fill != FillStyle::Auto) fills.insert(static_cast<int>(p.params.fill));
    }
    for (int g = 0; g < kGenreCount; ++g) CHECK_MSG(perGenre[g] >= 10, genreName(static_cast<Genre>(g)) << ": " << perGenre[g]);
    CHECK(sections.size() >= 6);
    CHECK_MSG(grooves.size() >= 13, "grooves covered " << grooves.size());
    CHECK(skills.size() == 4);
    CHECK(meters.size() >= 4);
    CHECK(blasts.size() >= 6);
    CHECK(kicks.size() >= 6);
    CHECK(fills.size() >= 8);
    // Stable: the same library every time (favorites refer to ids).
    CHECK(factoryPatterns()[0].id == lib[0].id && factoryPatterns().back().id == lib.back().id);
}

TEST("pattern library: every factory pattern renders a valid, playable part, deterministically") {
    GenerationSettings base;
    base.humanize.amount = 0.6;
    for (const auto& p : factoryPatterns()) {
        Song song = patternSong(p, base);
        CHECK(song.sections.size() == 1 && song.sections[0].bars == p.bars);
        CHECK_MSG(song.sections[0].hits.size() >= static_cast<size_t>(p.bars) * 4, p.id << " has " << song.sections[0].hits.size() << " notes");
        validateSection(song, 0);
        CHECK(song.bpmOf(0) == p.bpm);
        CHECK(song.timeSigOf(0).num == p.timeSig.num && song.timeSigOf(0).den == p.timeSig.den);
    }
    const auto& p = factoryPatterns()[17];
    const auto a = renderPattern(p, base), b = renderPattern(p, base);
    CHECK(a.size() == b.size());
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) CHECK(a[i].tick == b[i].tick && a[i].velocity == b[i].velocity && a[i].art == b[i].art);
    // Fill patterns are fills; blast patterns blast; double-bass patterns use their kick pattern.
    for (const auto& q : factoryPatterns()) {
        if (q.params.fill != FillStyle::Auto) {
            int fill = 0;
            for (const auto& h : renderPattern(q, base)) fill += h.has(kFlagFill);
            CHECK_MSG(fill >= 3, q.id << " fill notes " << fill);
        }
        if (q.groove == GrooveStyle::Blast) CHECK(patternSong(q, base).sections[0].summary.find(blastStyleName(q.params.blast)) != std::string::npos);
    }
}

TEST("pattern library: user patterns from a section, saved and loaded with their notes") {
    GenerationSettings s;
    s.genre = Genre::Thrash;
    s.seed = 4;
    Song song = Generator::autoArrange(s, 60);
    Generator::generateAll(song);
    PatternInfo p = patternFromSection(song, 1, "My Skank", {"riff A", "live"});
    CHECK(p.user && p.name == "My Skank" && p.genre == Genre::Thrash && p.bars == song.sections[1].bars);
    CHECK(p.hits.size() == song.sections[1].hits.size() && !p.hits.empty());
    CHECK(p.id.rfind("user-my-skank", 0) == 0);
    auto back = patternsFromJson(Json::parse(patternsToJson({p}).dump()));
    CHECK(back.size() == 1);
    const auto& q = back[0];
    CHECK(q.id == p.id && q.name == p.name && q.genre == p.genre && q.bpm == p.bpm && q.bars == p.bars && q.user);
    CHECK(q.timeSig.num == p.timeSig.num && q.section == p.section && q.groove == p.groove && q.tags.size() == 2);
    CHECK(q.hits.size() == p.hits.size());
    for (size_t i = 0; i < q.hits.size(); ++i) CHECK(q.hits[i].tick == p.hits[i].tick && q.hits[i].velocity == p.hits[i].velocity && q.hits[i].art == p.hits[i].art);
    // A user pattern plays back exactly its notes.
    Song ps = patternSong(q, s);
    CHECK(ps.sections[0].hits.size() == q.hits.size());
    bool threw = false;
    try { patternsFromJson(Json::parse("{\"format\":\"x\"}")); } catch (const JsonError&) { threw = true; }
    CHECK(threw);
}

TEST("pattern library: search by words, genre, section, groove, skill, meter, tempo, source and favorites") {
    std::vector<PatternInfo> all = factoryPatterns();
    GenerationSettings s;
    s.genre = Genre::Doom;
    Song song = Generator::autoArrange(s, 60);
    Generator::generateAll(song);
    all.push_back(patternFromSection(song, 1, "Funeral Crawl", {"slow"}));

    PatternQuery q;
    CHECK(searchPatterns(all, q).size() == all.size());
    q.text = "gravity blast";
    auto r = searchPatterns(all, q);
    CHECK(!r.empty());
    for (size_t i : r) CHECK(all[i].technique.find("Gravity") != std::string::npos || all[i].name.find("Gravity") != std::string::npos);
    q = {};
    q.genre = static_cast<int>(Genre::NuMetal);
    q.section = static_cast<int>(SectionType::Breakdown);
    for (size_t i : searchPatterns(all, q)) CHECK(all[i].genre == Genre::NuMetal && all[i].section == SectionType::Breakdown);
    CHECK(!searchPatterns(all, q).empty());
    q = {};
    q.groove = static_cast<int>(GrooveStyle::Shuffle);
    r = searchPatterns(all, q);
    CHECK(r.size() >= 4);
    for (size_t i : r) CHECK(all[i].groove == GrooveStyle::Shuffle);
    q = {};
    q.meterNum = 7;
    q.meterDen = 8;
    r = searchPatterns(all, q);
    CHECK(r.size() >= 4);
    for (size_t i : r) CHECK(all[i].timeSig.num == 7 && all[i].timeSig.den == 8);
    q = {};
    q.bpmMin = 240;
    for (size_t i : searchPatterns(all, q)) CHECK(all[i].bpm >= 240);
    q = {};
    q.skill = static_cast<int>(SkillLevel::Intermediate);
    r = searchPatterns(all, q);
    CHECK(r.size() >= static_cast<size_t>(kGenreCount));
    q = {};
    q.source = PatternQuery::Source::User;
    r = searchPatterns(all, q);
    CHECK(r.size() == 1 && all[r[0]].name == "Funeral Crawl");
    q.source = PatternQuery::Source::All;
    q.text = "funeral slow";
    CHECK(searchPatterns(all, q).size() == 1);
    q = {};
    q.favoritesOnly = true;
    CHECK(searchPatterns(all, q).empty());
    q.favorites = {all[3].id, all[40].id};
    r = searchPatterns(all, q);
    CHECK(r.size() == 2 && r[0] == 3 && r[1] == 40);
    q.text = "zzzz-nothing";
    CHECK(searchPatterns(all, q).empty());
}

TEST("pattern library: inserting a pattern into a song keeps its notes, tempo and meter") {
    GenerationSettings s;
    s.genre = Genre::Death;
    s.bpm = 200;
    s.seed = 9;
    Song song = Generator::autoArrange(s, 60);
    Generator::generateAll(song);
    const size_t n = song.sections.size();
    // A 7/8 prog pattern at its own tempo, after section 1.
    PatternQuery q;
    q.genre = static_cast<int>(Genre::Progressive);
    q.meterNum = 7;
    q.meterDen = 8;
    const auto r = searchPatterns(factoryPatterns(), q);
    CHECK(!r.empty());
    const auto& p = factoryPatterns()[r[0]];
    insertPattern(song, p, 2, false);
    CHECK(song.sections.size() == n + 1);
    const auto& sec = song.sections[2];
    CHECK(sec.locked && sec.generated && sec.bars == p.bars && sec.summary.find(p.name) != std::string::npos);
    CHECK(song.bpmOf(2) == p.bpm && song.timeSigOf(2).num == 7 && song.timeSigOf(2).den == 8);
    const auto expect = renderPattern(p, song.settings);
    CHECK(sec.hits.size() == expect.size());
    validateSection(song, 2);
    // Regenerate-all keeps it; replace swaps a section.
    const auto before = sec.hits;
    Generator::generateAll(song);
    CHECK(song.sections[2].hits.size() == before.size());
    PatternQuery fq;
    fq.text = "death metal tom run fill";
    const auto fr = searchPatterns(factoryPatterns(), fq);
    CHECK(!fr.empty());
    if (fr.empty()) return;
    const auto& fill = factoryPatterns()[fr[0]];
    insertPattern(song, fill, 0, true);
    CHECK(song.sections.size() == n + 1 && song.sections[0].bars == 1 && song.sections[0].summary.find(fill.name) != std::string::npos);
    for (size_t i = 0; i < song.sections.size(); ++i) validateSection(song, i);
}
