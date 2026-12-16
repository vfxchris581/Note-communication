#include "Pages.h"

#include <algorithm>

#include "ControlPanel.h"
#include "DrumGrid.h"
#include "ExportBar.h"
#include "HumanizePage.h"
#include "KitEditor.h"
#include "MapMenu.h"
#include "MappingEditor.h"
#include "MidiMonitor.h"
#include "MixerView.h"
#include "SectionInspector.h"
#include "Theme.h"
#include "Timeline.h"
#include "notecomm/Genre.h"

using namespace nc;

namespace {

struct PageText { const char* title; const char* subtitle; };
const PageText kPageText[kPageCount] = {
    {"Main Beat Generator", "Tempo, meter, song length and how the drummer plays, then generate a song or a single part."},
    {"Genre Selection", "Each genre has its own grooves, blasts, double bass, fills, tempo range and feel."},
    {"Drum Control Center", "Every drum on its own: how much it is used, the kit, test hits, mute and solo."},
    {"Humanization", "Choose a drummer, set how human (0-100 %) and fine-tune timing, dynamics and technique."},
    {"MIDI Editor", "Every generated note. Select, move, add, delete, change velocity and timing, quantize."},
    {"MIDI Routing", "Where the MIDI goes: output on/off, channel, DAW sync, and a live monitor of every note sent."},
    {"Song Arranger", "Build the song from sections. Drag to reorder, right-click to insert, duplicate or regenerate."},
    {"MIDI Mapping", "Which MIDI note plays each sound in your drum library. Presets, custom maps, import and export."},
    {"Preset Browser", "Your saved generation settings. Search, load, save and delete."},
    {"MIDI Export", "Standard MIDI files (type 0 or 1), whole song or parts, single or split drum tracks, or drag into the DAW."},
    {"Settings", "The preview kit you hear in the plug-in (built-in or your samples) and its mixer."},
};

juce::Label& dimLabel(juce::Label& l, const juce::String& text, float size = 12.5f) {
    l.setText(text, juce::dontSendNotification);
    l.setFont(juce::FontOptions(size));
    l.setColour(juce::Label::textColourId, theme::textDim);
    l.setJustificationType(juce::Justification::topLeft);
    return l;
}

void card(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title = {}) {
    g.setColour(theme::glassPanel);
    g.fillRoundedRectangle(r.toFloat(), 8.0f);
    g.setColour(theme::outline);
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 8.0f, 1.0f);
    if (title.isNotEmpty()) {
        g.setColour(theme::accent);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(title, r.reduced(12, 8).removeFromTop(16), juce::Justification::centredLeft);
    }
}

// ================================================================== 1. Main Beat Generator
class GeneratorPage : public Page {
public:
    explicit GeneratorPage(NoteCommProcessor& p)
        : Page(PageId::Generator), controls(p.state, ControlPanel::Song | ControlPanel::Drummer | ControlPanel::Fills), timeline(p.state), grid(p.state) {
        addAndMakeVisible(controls);
        addAndMakeVisible(timeline);
        addAndMakeVisible(grid);
        grid.onAudition = [&p](int a, int v) { p.audition(static_cast<Articulation>(a), v); };
        timeline.onSeek = [&p](Tick t) { p.play(t); };
    }
    void resized() override {
        auto r = content();
        controls.setBounds(r.removeFromLeft(330));
        r.removeFromLeft(10);
        timeline.setBounds(r.removeFromTop(96));
        r.removeFromTop(6);
        grid.setBounds(r);
    }
    void setPlayhead(Tick t) override { timeline.setPlayhead(t); grid.setPlayhead(t); }

private:
    ControlPanel controls;
    Timeline timeline;
    DrumGrid grid;
};

// ================================================================== 2. Genre Selection
const char* genreBlurb(Genre g) {
    switch (g) {
        case Genre::HeavyMetal: return "Straight 8th backbeats, open hats and ride, tom fills, crashes on the phrase.";
        case Genre::Thrash: return "Fast skank beats, gallops and 16th double bass, short snare-roll fills.";
        case Genre::Death: return "Blast beats against double-bass verses, tremolo-speed fills, little ghosting.";
        case Genre::TechDeath: return "Gravity, hyper and technical blasts, odd-grouped fills, 32nd double bass.";
        case Genre::Progressive: return "Polyrhythmic cymbals, odd groupings, ghost notes, long melodic tom fills.";
        case Genre::Metalcore: return "Half-time choruses, double-time verses, china accents and breakdowns.";
        case Genre::Deathcore: return "Slams and breakdowns locked to the riff, blasts, bombs and chinas.";
        case Genre::Black: return "Relentless traditional blasts with ride or crash wash, sparse fills.";
        case Genre::Power: return "Galloping double bass, driving 8ths, big crashes and triumphant fills.";
        case Genre::Groove: return "Mid-tempo, riff-locked kicks, swaggering snare, syncopated accents.";
        case Genre::Djent: return "Polymetric kick motifs over a steady 4/4 backbeat, tight and machine-like.";
        case Genre::Industrial: return "Mechanical straight beats, consistent dynamics, stab cymbals.";
        case Genre::Doom: return "Slow half-time, cymbal washes, big tom fills and long decays.";
        case Genre::MeloDeath: return "Double bass under melodic grooves, skank and blast sections, ride work.";
        case Genre::Grindcore: return "Short, fast and chaotic: hammer and bomb blasts, d-beat, sudden stops.";
        case Genre::Hardcore: return "D-beat and two-step grooves, crash-ride drive, breakdowns.";
        case Genre::Count: break;
    }
    return "";
}

class GenrePage : public Page, private juce::ChangeListener {
public:
    explicit GenrePage(AppState& s) : Page(PageId::Genre), state(s) {
        generate.setColour(juce::TextButton::buttonColourId, theme::accent);
        generate.onClick = [this] { state.generateNewSong(180); };
        generate.setTooltip("Write a full song in the selected genre at its default tempo");
        addAndMakeVisible(generate);
        state.addChangeListener(this);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    ~GenrePage() override { state.removeChangeListener(this); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { repaint(); }
    void resized() override {
        auto r = content();
        generate.setBounds(r.removeFromBottom(36).removeFromRight(240));
        grid = r.withTrimmedBottom(8);
    }
    juce::Rectangle<int> cell(int i) const {
        const int cols = 4, rows = (kGenreCount + cols - 1) / cols;
        const int w = (grid.getWidth() - 8 * (cols - 1)) / cols, h = (grid.getHeight() - 8 * (rows - 1)) / rows;
        return {grid.getX() + (i % cols) * (w + 8), grid.getY() + (i / cols) * (h + 8), w, h};
    }
    void paint(juce::Graphics& g) override {
        Page::paint(g);
        for (int i = 0; i < kGenreCount; ++i) {
            const auto gen = static_cast<Genre>(i);
            const auto& prof = genreProfile(gen);
            auto r = cell(i);
            const bool sel = state.song.settings.genre == gen;
            g.setColour(sel ? theme::accentDark.withAlpha(0.85f) : (i == hover ? theme::panelLight : theme::glassPanel));
            g.fillRoundedRectangle(r.toFloat(), 8.0f);
            g.setColour(sel ? theme::accent : theme::outline);
            g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 8.0f, sel ? 2.0f : 1.0f);
            auto t = r.reduced(12, 8);
            g.setColour(theme::text);
            g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
            g.drawText(genreName(gen), t.removeFromTop(20), juce::Justification::centredLeft);
            g.setColour(sel ? theme::text : theme::accent);
            g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
            g.drawText(juce::String(static_cast<int>(prof.bpmMin)) + "-" + juce::String(static_cast<int>(prof.bpmMax)) + " BPM", t.removeFromTop(16),
                       juce::Justification::centredLeft);
            // Signature grooves: the three the genre uses most.
            std::vector<int> idx;
            for (int k = 1; k < kGrooveStyleCount; ++k) idx.push_back(k);
            std::sort(idx.begin(), idx.end(), [&](int a, int b) { return prof.grooveWeights[static_cast<size_t>(a)] > prof.grooveWeights[static_cast<size_t>(b)]; });
            juce::String sig;
            for (int k = 0; k < 3; ++k) sig << (k ? ", " : "") << grooveStyleName(static_cast<GrooveStyle>(idx[static_cast<size_t>(k)]));
            g.setColour(theme::text.withAlpha(0.8f));
            g.setFont(juce::FontOptions(11.5f));
            g.drawText(sig, t.removeFromTop(16), juce::Justification::centredLeft, true);
            g.setColour(sel ? theme::text.withAlpha(0.85f) : theme::textDim);
            g.drawFittedText(genreBlurb(gen), t.withTrimmedTop(2), juce::Justification::topLeft, 3, 0.9f);
        }
    }
    void mouseMove(const juce::MouseEvent& e) override {
        int h = -1;
        for (int i = 0; i < kGenreCount; ++i) if (cell(i).contains(e.getPosition())) h = i;
        if (h != hover) { hover = h; repaint(); }
    }
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp(const juce::MouseEvent& e) override {
        for (int i = 0; i < kGenreCount; ++i) {
            if (!cell(i).contains(e.getPosition())) continue;
            auto& set = state.song.settings;
            set.genre = static_cast<Genre>(i);
            set.bpm = genreProfile(set.genre).bpmDefault;
            state.settingsChanged();
        }
    }

private:
    AppState& state;
    juce::TextButton generate{"Generate Song in This Genre"};
    juce::Rectangle<int> grid;
    int hover = -1;
};

// ================================================================== 3. Drum Control Center
class DrumColumn : public juce::Component, private juce::ChangeListener {
public:
    DrumColumn(NoteCommProcessor& p, TrackGroup g, std::vector<std::pair<juce::String, double PerformanceControls::*>> amounts)
        : proc(p), group(g) {
        for (auto& [name, field] : amounts) {
            auto a = std::make_unique<Amount>();
            a->field = field;
            dimLabel(a->label, name, 12.0f);
            a->slider.setSliderStyle(juce::Slider::LinearHorizontal);
            a->slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 18);
            a->slider.setRange(0, 100, 1);
            a->slider.setTooltip(name + " used when generating (press Regenerate to hear it)");
            auto* raw = a.get();
            a->slider.onValueChange = [this, raw] {
                if (refreshing) return;
                proc.state.song.settings.controls.*(raw->field) = raw->slider.getValue() / 100.0;
                proc.state.settingsChanged();
            };
            addAndMakeVisible(a->label);
            addAndMakeVisible(a->slider);
            amountRows.push_back(std::move(a));
        }
        dimLabel(velLabel, "Test velocity", 12.0f);
        testVel.setSliderStyle(juce::Slider::LinearHorizontal);
        testVel.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 18);
        testVel.setRange(1, 127, 1);
        testVel.setValue(110, juce::dontSendNotification);
        testVel.setTooltip("Velocity sent by the Test buttons below");
        addAndMakeVisible(velLabel);
        addAndMakeVisible(testVel);
        for (int i = 0; i < kArticulationCount; ++i) {
            const auto a = static_cast<Articulation>(i);
            if (groupOf(a) != group) continue;
            auto r = std::make_unique<ArtRow>();
            r->art = a;
            // The sound's button sends it: e.g. "Rimshot" in the Snare column.
            juce::String label(articulationName(a));
            for (const char* prefix : {"Snare ", "Hi-Hat "})
                if (label.startsWith(prefix)) label = label.fromFirstOccurrenceOf(prefix, false, false);
            r->test.setButtonText(label);
            r->note.setFont(juce::FontOptions(11.0f));
            r->note.setColour(juce::Label::textColourId, theme::textDim);
            r->note.setJustificationType(juce::Justification::centredRight);
            r->test.setTooltip(juce::String("Send ") + articulationName(a) + " to the drum instrument now (MIDI out and preview kit)");
            r->test.onClick = [this, a] { proc.audition(a, static_cast<int>(testVel.getValue())); };
            r->mute.setClickingTogglesState(true);
            r->solo.setClickingTogglesState(true);
            r->mute.setTooltip("Mute: not sent during playback");
            r->solo.setTooltip("Solo: only soloed sounds are sent during playback");
            r->mute.setColour(juce::TextButton::buttonOnColourId, theme::accent);
            r->solo.setColour(juce::TextButton::buttonOnColourId, theme::evil);
            r->mute.onClick = [this, a, raw = r.get()] { proc.state.muted[static_cast<size_t>(a)] = raw->mute.getToggleState(); proc.state.sendChangeMessage(); };
            r->solo.onClick = [this, a, raw = r.get()] { proc.state.soloed[static_cast<size_t>(a)] = raw->solo.getToggleState(); proc.state.sendChangeMessage(); };
            for (juce::Component* c : std::initializer_list<juce::Component*>{&r->note, &r->test, &r->mute, &r->solo}) addAndMakeVisible(c);
            rows.push_back(std::move(r));
        }
        proc.state.addChangeListener(this);
        refresh();
    }
    ~DrumColumn() override { proc.state.removeChangeListener(this); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void refresh() {
        refreshing = true;
        for (auto& a : amountRows) a->slider.setValue(proc.state.song.settings.controls.*(a->field) * 100.0, juce::dontSendNotification);
        for (auto& r : rows) {
            const int n = proc.state.map.noteFor(r->art);
            r->note.setText(n >= 0 ? juce::String(n) : juce::String("-"), juce::dontSendNotification);
            r->mute.setToggleState(proc.state.muted[static_cast<size_t>(r->art)], juce::dontSendNotification);
            r->solo.setToggleState(proc.state.soloed[static_cast<size_t>(r->art)], juce::dontSendNotification);
        }
        refreshing = false;
    }
    void paint(juce::Graphics& g) override {
        card(g, getLocalBounds());
        auto r = getLocalBounds().reduced(12, 8);
        g.setColour(theme::forGroup(group));
        g.fillRoundedRectangle(r.removeFromTop(4).toFloat(), 2.0f);
        g.setColour(theme::text);
        g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
        g.drawText(juce::String(groupName(group)).toUpperCase(), r.removeFromTop(24), juce::Justification::centredLeft);
        g.setColour(theme::textDim);
        g.setFont(juce::FontOptions(11.0f));
        g.drawText("Sound (click to test)", soundsHeader, juce::Justification::centredLeft);
        g.drawText("Note", soundsHeader.withTrimmedRight(50), juce::Justification::centredRight);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(12, 8).withTrimmedTop(32);
        for (auto& a : amountRows) {
            a->label.setBounds(r.removeFromTop(16));
            a->slider.setBounds(r.removeFromTop(24));
            r.removeFromTop(4);
        }
        velLabel.setBounds(r.removeFromTop(16));
        testVel.setBounds(r.removeFromTop(24));
        r.removeFromTop(8);
        soundsHeader = r.removeFromTop(16);
        for (auto& row : rows) {
            auto x = r.removeFromTop(26);
            row->solo.setBounds(x.removeFromRight(22).reduced(0, 2));
            x.removeFromRight(2);
            row->mute.setBounds(x.removeFromRight(22).reduced(0, 2));
            x.removeFromRight(4);
            row->note.setBounds(x.removeFromRight(28));
            x.removeFromRight(2);
            row->test.setBounds(x.reduced(0, 2));
        }
    }
    int preferredHeight() const { return 48 + static_cast<int>(amountRows.size()) * 44 + 48 + 24 + static_cast<int>(rows.size()) * 26; }

private:
    struct Amount { juce::Label label; juce::Slider slider; double PerformanceControls::*field; };
    struct ArtRow { Articulation art; juce::Label note; juce::TextButton test, mute{"M"}, solo{"S"}; };
    NoteCommProcessor& proc;
    TrackGroup group;
    std::vector<std::unique_ptr<Amount>> amountRows;
    std::vector<std::unique_ptr<ArtRow>> rows;
    juce::Label velLabel;
    juce::Slider testVel;
    juce::Rectangle<int> soundsHeader;
    bool refreshing = false;
};

class DrumControlPage : public Page {
public:
    explicit DrumControlPage(NoteCommProcessor& p) : Page(PageId::DrumControl), proc(p), kit(p.state, ControlPanel::Kit) {
        using PC = PerformanceControls;
        columns.push_back(std::make_unique<DrumColumn>(p, TrackGroup::Kick, std::vector<std::pair<juce::String, double PC::*>>{{"Double bass", &PC::doubleBass}, {"Blast beats", &PC::blast}}));
        columns.push_back(std::make_unique<DrumColumn>(p, TrackGroup::Snare, std::vector<std::pair<juce::String, double PC::*>>{{"Snare complexity", &PC::snareComplexity}, {"Fill intensity", &PC::fillIntensity}}));
        columns.push_back(std::make_unique<DrumColumn>(p, TrackGroup::HiHat, std::vector<std::pair<juce::String, double PC::*>>{{"Cymbal activity", &PC::cymbalActivity}}));
        columns.push_back(std::make_unique<DrumColumn>(p, TrackGroup::Toms, std::vector<std::pair<juce::String, double PC::*>>{{"Tom activity", &PC::tomActivity}, {"Fill frequency", &PC::fillFrequency}}));
        columns.push_back(std::make_unique<DrumColumn>(p, TrackGroup::Cymbals, std::vector<std::pair<juce::String, double PC::*>>{{"Cymbal activity", &PC::cymbalActivity}}));
        for (auto& c : columns) addAndMakeVisible(*c);
        addAndMakeVisible(kit);
        regen.setColour(juce::TextButton::buttonColourId, theme::accent);
        regen.setTooltip("Write the song again with these drum settings (locked sections are kept)");
        regen.onClick = [this] { proc.state.regenerateAll(); };
        addAndMakeVisible(regen);
        dimLabel(hint, "Amount sliders shape the next generation. Test, mute and solo act on the MIDI output immediately.");
        addAndMakeVisible(hint);
    }
    void resized() override {
        auto r = content();
        auto top = r.removeFromTop(30);
        regen.setBounds(top.removeFromRight(200));
        hint.setBounds(top);
        r.removeFromTop(8);
        kit.setBounds(r.removeFromRight(260));
        r.removeFromRight(10);
        const int w = (r.getWidth() - 8 * 4) / 5;
        for (auto& c : columns) { c->setBounds(r.removeFromLeft(w)); r.removeFromLeft(8); }
    }

private:
    NoteCommProcessor& proc;
    std::vector<std::unique_ptr<DrumColumn>> columns;
    ControlPanel kit;
    juce::TextButton regen{"Regenerate Song"};
    juce::Label hint;
};

// ================================================================== 4. Humanization
class HumanizationPage : public Page {
public:
    explicit HumanizationPage(AppState& s) : Page(PageId::Humanize), page(s) { addAndMakeVisible(page); }
    void resized() override { page.setBounds(content()); }

private:
    HumanizePage page;
};

// ================================================================== 5. MIDI Editor
class EditorPage : public Page {
public:
    explicit EditorPage(NoteCommProcessor& p) : Page(PageId::Editor), timeline(p.state), grid(p.state), inspector(p.state) {
        addAndMakeVisible(timeline);
        addAndMakeVisible(grid);
        addAndMakeVisible(inspector);
        grid.onAudition = [&p](int a, int v) { p.audition(static_cast<Articulation>(a), v); };
        timeline.onSeek = [&p](Tick t) { p.play(t); };
    }
    void resized() override {
        auto r = content();
        inspector.setBounds(r.removeFromRight(290));
        r.removeFromRight(8);
        timeline.setBounds(r.removeFromTop(64));
        r.removeFromTop(6);
        grid.setBounds(r);
    }
    void setPlayhead(Tick t) override { timeline.setPlayhead(t); grid.setPlayhead(t); }

private:
    Timeline timeline;
    DrumGrid grid;
    SectionInspector inspector;
};

// ================================================================== 6. MIDI Routing
class RoutingPage : public Page, private juce::ChangeListener, private juce::Timer {
public:
    explicit RoutingPage(NoteCommProcessor& p) : Page(PageId::Routing), proc(p), monitor(p) {
        midiOut.setButtonText("Send MIDI to the drum instrument");
        midiOut.setTooltip("Turn the plug-in's MIDI output on or off");
        midiOut.onClick = [this] { proc.midiOut = midiOut.getToggleState(); };
        follow.setButtonText("Follow DAW transport and position");
        follow.setTooltip("Play in sync with the DAW: starts, stops, locates and loops with it");
        follow.onClick = [this] { proc.followHost = follow.getToggleState(); };
        tempo.setButtonText("Use the DAW's tempo and time signature");
        tempo.setTooltip("Physical limits and humanization follow the DAW tempo, including tempo changes");
        tempo.onClick = [this] { proc.syncTempoFromHost = tempo.getToggleState(); };
        loop.setButtonText("Loop the selected section");
        loop.onClick = [this] { proc.loopSelection = loop.getToggleState(); };
        for (int c = 1; c <= 16; ++c) channel.addItem("Channel " + juce::String(c) + (c == 10 ? "  (GM drums)" : ""), c);
        channel.setTooltip("MIDI channel of every note sent (and exported). Most drum instruments listen on all channels or on 10.");
        channel.onChange = [this] { if (!refreshing && channel.getSelectedId() > 0) proc.state.setMidiChannel(channel.getSelectedId()); };
        mapBox.onChange = [this] {
            const int i = mapBox.getSelectedId() - 1;
            if (!refreshing && i >= 0 && i < static_cast<int>(maps.size())) proc.state.setMap(maps[static_cast<size_t>(i)]);
        };
        mapBox.setTooltip("Note layout of your drum library. Edit it on the MIDI Mapping page.");
        dimLabel(channelLabel, "MIDI channel", 12.0f);
        dimLabel(mapLabel, "Drum map", 12.0f);
        status.setFont(juce::FontOptions(12.5f));
        status.setColour(juce::Label::textColourId, theme::text);
        status.setJustificationType(juce::Justification::topLeft);
        dimLabel(guide,
                 "Load Note Communication on an instrument or MIDI track and send its MIDI output to your drum instrument "
                 "(Superior Drummer 3, EZdrummer, SSD, GetGood, Addictive Drums, Kontakt...).\n\n"
                 "Reaper: send MIDI (All > All) from this track to the drum library's track.\n"
                 "Cubase / Nuendo: set the drum track's MIDI input to this plug-in's MIDI output.\n"
                 "Studio One: choose this plug-in as the drum instrument track's input.\n"
                 "FL Studio: set the same MIDI port number here (wrapper settings) and on the drum library.\n"
                 "Ableton Live: plug-in MIDI output is limited; drag MIDI from the Export page instead.\n"
                 "Logic Pro does not load VST3 plug-ins.\n\n"
                 "DAWs differ in how they route VST3 MIDI output. When live routing is not available, "
                 "drag and drop (MIDI Export page) works everywhere. Details: docs/DAW_GUIDE.md.",
                 12.0f);
        for (juce::Component* c : std::initializer_list<juce::Component*>{&midiOut, &follow, &tempo, &loop, &channel, &mapBox, &channelLabel,
                                                                         &mapLabel, &status, &guide, &monitor})
            addAndMakeVisible(c);
        follow.setVisible(!proc.isStandalone());
        tempo.setVisible(!proc.isStandalone());
        proc.state.addChangeListener(this);
        refresh();
        startTimerHz(5);
    }
    ~RoutingPage() override { proc.state.removeChangeListener(this); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override {
        // The top bar has the same switches: keep both in step.
        midiOut.setToggleState(proc.midiOut.load(), juce::dontSendNotification);
        follow.setToggleState(proc.followHost.load(), juce::dontSendNotification);
        tempo.setToggleState(proc.syncTempoFromHost.load(), juce::dontSendNotification);
        loop.setToggleState(proc.loopSelection.load(), juce::dontSendNotification);
        refreshStatus();
    }
    void refresh() {
        refreshing = true;
        midiOut.setToggleState(proc.midiOut.load(), juce::dontSendNotification);
        follow.setToggleState(proc.followHost.load(), juce::dontSendNotification);
        tempo.setToggleState(proc.syncTempoFromHost.load(), juce::dontSendNotification);
        loop.setToggleState(proc.loopSelection.load(), juce::dontSendNotification);
        channel.setSelectedId(proc.state.map.channel, juce::dontSendNotification);
        maps = proc.state.availableMaps();
        bool found = false;
        for (const auto& m : maps) found |= m.id == proc.state.map.id;
        if (!found) maps.push_back(proc.state.map);
        fillMapCombo(mapBox, maps, proc.state.map.id);
        refreshing = false;
        refreshStatus();
    }
    void refreshStatus() {
        juce::String s;
        if (proc.isStandalone()) s << "Standalone application: MIDI goes to the MIDI output chosen in Settings > Audio/MIDI.\n";
        else {
            const double bpm = proc.hostBpm.load();
            s << "DAW: " << (bpm > 0 ? juce::String(bpm, 2) + " BPM, " + juce::String(proc.hostNum.load()) + "/" + juce::String(proc.hostDen.load())
                                     : juce::String("no tempo received yet"))
              << (proc.hostPlaying.load() ? ", playing" : ", stopped") << "\n";
        }
        s << "Output: " << (proc.midiOut.load() ? "on" : "OFF") << ", channel " << proc.state.map.channel << ", map " << juce::String(proc.state.map.name);
        status.setText(s, juce::dontSendNotification);
    }
    void paint(juce::Graphics& g) override {
        Page::paint(g);
        card(g, optionsArea, "OUTPUT AND SYNC");
        card(g, guideArea, "ROUTING IN YOUR DAW");
    }
    void resized() override {
        auto r = content();
        auto left = r.removeFromLeft(420);
        r.removeFromLeft(10);
        monitor.setBounds(r);
        optionsArea = left.removeFromTop(300);
        auto o = optionsArea.reduced(12, 8).withTrimmedTop(24);
        midiOut.setBounds(o.removeFromTop(26));
        if (follow.isVisible()) follow.setBounds(o.removeFromTop(26));
        if (tempo.isVisible()) tempo.setBounds(o.removeFromTop(26));
        loop.setBounds(o.removeFromTop(26));
        o.removeFromTop(6);
        auto ch = o.removeFromTop(26);
        channelLabel.setBounds(ch.removeFromLeft(100));
        channel.setBounds(ch);
        o.removeFromTop(6);
        auto mp = o.removeFromTop(26);
        mapLabel.setBounds(mp.removeFromLeft(100));
        mapBox.setBounds(mp);
        o.removeFromTop(8);
        status.setBounds(o);
        left.removeFromTop(10);
        guideArea = left;
        guide.setBounds(guideArea.reduced(12, 8).withTrimmedTop(24));
    }

private:
    NoteCommProcessor& proc;
    MidiMonitor monitor;
    juce::ToggleButton midiOut, follow, tempo, loop;
    juce::ComboBox channel, mapBox;
    juce::Label channelLabel, mapLabel, status, guide;
    std::vector<DrumMap> maps;
    juce::Rectangle<int> optionsArea, guideArea;
    bool refreshing = false;
};

// ================================================================== 7. Song Arranger
class SectionTable : public juce::Component, private juce::ListBoxModel, private juce::ChangeListener {
public:
    explicit SectionTable(AppState& s) : state(s) {
        list.setModel(this);
        list.setRowHeight(24);
        list.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        addAndMakeVisible(list);
        state.addChangeListener(this);
        changeListenerCallback(nullptr);
    }
    ~SectionTable() override { state.removeChangeListener(this); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override {
        list.updateContent();
        if (state.hasSection()) list.selectRow(state.selectedSection, true, true);
        list.repaint();
    }
    int getNumRows() override { return static_cast<int>(state.song.sections.size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row >= getNumRows()) return;
        const auto i = static_cast<size_t>(row);
        const auto& sec = state.song.sections[i];
        if (selected) { g.setColour(theme::accentDark.withAlpha(0.7f)); g.fillRect(0, 0, w, h); }
        g.setColour(theme::forSection(static_cast<int>(sec.type)));
        g.fillRect(0, 3, 4, h - 6);
        const auto ts = state.song.timeSigOf(i);
        const int bars = static_cast<int>(state.song.sectionLength(i) / ts.ticksPerBar());
        g.setFont(juce::FontOptions(12.5f));
        juce::Rectangle<int> r(10, 0, w - 10, h);
        g.setColour(theme::text);
        g.drawText(juce::String(row + 1) + ".", r.removeFromLeft(26), juce::Justification::centredLeft);
        g.drawText(sectionTypeName(sec.type), r.removeFromLeft(110), juce::Justification::centredLeft);
        g.drawText(juce::String(bars) + " bars", r.removeFromLeft(70), juce::Justification::centredLeft);
        g.drawText(juce::String(state.song.bpmOf(i), 0) + " BPM", r.removeFromLeft(70), juce::Justification::centredLeft);
        g.drawText(juce::String(ts.num) + "/" + juce::String(ts.den), r.removeFromLeft(44), juce::Justification::centredLeft);
        g.setColour(theme::textDim);
        g.drawText((sec.locked ? "[locked] " : "") + juce::String(sec.summary), r, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged(int row) override {
        if (row >= 0 && row != state.selectedSection) state.selectSection(row);
    }
    void resized() override { list.setBounds(getLocalBounds()); }

private:
    AppState& state;
    juce::ListBox list;
};

class ArrangerPage : public Page {
public:
    explicit ArrangerPage(NoteCommProcessor& p) : Page(PageId::Arranger), proc(p), timeline(p.state), table(p.state), inspector(p.state) {
        addAndMakeVisible(timeline);
        addAndMakeVisible(table);
        addAndMakeVisible(inspector);
        timeline.onSeek = [&p](Tick t) { p.play(t); };
        length.setSliderStyle(juce::Slider::LinearHorizontal);
        length.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
        length.setRange(20, 600, 5);
        length.setValue(180, juce::dontSendNotification);
        length.setTextValueSuffix(" s");
        length.setTooltip("Target length of an automatic arrangement");
        dimLabel(lengthLabel, "Song length", 12.0f);
        autoBtn.setColour(juce::TextButton::buttonColourId, theme::accent);
        autoBtn.setTooltip("Build a typical song form for the genre (intro, verses, choruses, breakdown, solo, outro) and write every section");
        autoBtn.onClick = [this] { proc.state.generateNewSong(length.getValue()); };
        regenAll.onClick = [this] { proc.state.regenerateAll(); };
        regenAll.setTooltip("New take of every unlocked section, same arrangement");
        dimLabel(hint, "Drag a section in the strip to move it, drag its right edge to change its length. Right-click for insert, "
                       "duplicate, variations, lock and delete. Alt-click to play from that point.", 12.0f);
        for (juce::Component* c : std::initializer_list<juce::Component*>{&length, &lengthLabel, &autoBtn, &regenAll, &hint}) addAndMakeVisible(c);
    }
    void paint(juce::Graphics& g) override { Page::paint(g); card(g, tableArea, "SECTIONS"); }
    void resized() override {
        auto r = content();
        inspector.setBounds(r.removeFromRight(290));
        r.removeFromRight(10);
        auto top = r.removeFromTop(30);
        regenAll.setBounds(top.removeFromRight(150));
        top.removeFromRight(8);
        autoBtn.setBounds(top.removeFromRight(200));
        top.removeFromRight(8);
        lengthLabel.setBounds(top.removeFromLeft(86).withTrimmedTop(6));
        length.setBounds(top.removeFromLeft(260));
        r.removeFromTop(8);
        timeline.setBounds(r.removeFromTop(120));
        r.removeFromTop(6);
        hint.setBounds(r.removeFromTop(34));
        r.removeFromTop(4);
        tableArea = r;
        table.setBounds(r.reduced(8, 8).withTrimmedTop(22));
    }
    void setPlayhead(Tick t) override { timeline.setPlayhead(t); }

private:
    NoteCommProcessor& proc;
    Timeline timeline;
    SectionTable table;
    SectionInspector inspector;
    juce::Slider length;
    juce::Label lengthLabel, hint;
    juce::TextButton autoBtn{"Auto-Arrange Song"}, regenAll{"Regenerate All"};
    juce::Rectangle<int> tableArea;
};

// ================================================================== 8. MIDI Mapping
class MappingPage : public Page {
public:
    explicit MappingPage(NoteCommProcessor& p)
        : Page(PageId::Mapping), editor(p.state, [&p](Articulation a, int v) { p.audition(a, v); }) {
        addAndMakeVisible(editor);
    }
    void resized() override { editor.setBounds(content()); }

private:
    MappingEditor editor;
};

// ================================================================== 9. Preset Browser
class PresetPage : public Page, private juce::ListBoxModel, private juce::ChangeListener {
public:
    explicit PresetPage(AppState& s) : Page(PageId::Presets), state(s) {
        search.setTextToShowWhenEmpty("Search presets...", theme::textDim);
        search.onTextChange = [this] { rebuild(); };
        list.setModel(this);
        list.setRowHeight(28);
        list.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        load.onClick = [this] { loadSelected(); };
        load.setColour(juce::TextButton::buttonColourId, theme::accent);
        save.onClick = [this] { saveAs(); };
        del.onClick = [this] {
            const int r = list.getSelectedRow();
            if (r < 0 || r >= names.size()) return;
            state.deletePreset(names[r]);
            rebuild();
        };
        load.setTooltip("Use the selected preset's genre, tempo, drummer, humanization and kit settings");
        save.setTooltip("Save the current generation settings as a preset");
        dimLabel(info, "A preset stores the generation settings: genre, tempo, meter, drummer skill, all drummer and fill "
                       "controls, humanization profile and controls, and the kit. Loading one does not change your song until "
                       "you generate.", 12.0f);
        for (juce::Component* c : std::initializer_list<juce::Component*>{&search, &list, &load, &save, &del, &info}) addAndMakeVisible(c);
        state.addChangeListener(this);
        rebuild();
    }
    ~PresetPage() override { state.removeChangeListener(this); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { rebuild(); }
    void rebuild() {
        names.clear();
        for (const auto& n : state.presetNames())
            if (search.isEmpty() || n.containsIgnoreCase(search.getText())) names.add(n);
        list.updateContent();
        list.repaint();
    }
    int getNumRows() override { return names.size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (selected) { g.setColour(theme::accentDark.withAlpha(0.7f)); g.fillRect(0, 0, w, h); }
        g.setColour(theme::text);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(names[row], 12, 0, w - 24, h, juce::Justification::centredLeft, true);
    }
    void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override { loadSelected(); }
    void loadSelected() {
        const int r = list.getSelectedRow();
        if (r < 0 || r >= names.size()) return;
        if (!state.loadPreset(names[r])) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Preset", state.lastError);
    }
    void saveAs() {
        auto* w = new juce::AlertWindow("Save Preset", "Name for these generation settings:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor("name", juce::String(genreName(state.song.settings.genre)) + " " + juce::String(static_cast<int>(state.song.settings.bpm)));
        w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w](int result) {
            const auto name = w->getTextEditorContents("name").trim();
            if (result == 1 && name.isNotEmpty() && !state.savePreset(name))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Preset", state.lastError);
            rebuild();
        }), true);
    }
    void paint(juce::Graphics& g) override {
        Page::paint(g);
        card(g, listArea, "MY PRESETS");
        if (names.isEmpty()) {
            g.setColour(theme::textDim);
            g.setFont(juce::FontOptions(12.5f));
            g.drawText(search.isEmpty() ? "No presets yet. Set up a sound you like and press Save Current Settings."
                                        : "No preset matches the search.",
                       listArea, juce::Justification::centred);
        }
    }
    void resized() override {
        auto r = content();
        auto side = r.removeFromRight(300);
        r.removeFromRight(10);
        search.setBounds(r.removeFromTop(30));
        r.removeFromTop(8);
        listArea = r;
        list.setBounds(r.reduced(8, 8).withTrimmedTop(22));
        load.setBounds(side.removeFromTop(34));
        side.removeFromTop(8);
        save.setBounds(side.removeFromTop(34));
        side.removeFromTop(8);
        del.setBounds(side.removeFromTop(34));
        side.removeFromTop(16);
        info.setBounds(side.removeFromTop(160));
    }

private:
    AppState& state;
    juce::TextEditor search;
    juce::ListBox list;
    juce::StringArray names;
    juce::TextButton load{"Load Selected"}, save{"Save Current Settings..."}, del{"Delete Selected"};
    juce::Label info;
    juce::Rectangle<int> listArea;
};

// ================================================================== 10. MIDI Export
class ExportPage : public Page {
public:
    explicit ExportPage(AppState& s) : Page(PageId::Export), bar(s) {
        addAndMakeVisible(bar);
        dimLabel(help,
                 "Scope: the whole song, the selected section, only its fill, or one instrument group.\n"
                 "Tracks: one drum track, or split into Kick, Snare, Hi-Hat, Cymbals and Toms tracks.\n"
                 "Format: Type 1 (multitrack, tempo track) or Type 0 (single track) Standard MIDI File.\n"
                 "Grid: export the notes on the grid instead of the humanized performance.\n\n"
                 "Every file contains the tempo map (including section tempo changes) and the time signatures, "
                 "uses 960 ticks per quarter note, and uses the notes and channel of the current drum map.\n\n"
                 "Drag MIDI: drag the button straight into your DAW's arrangement to drop the file there.",
                 13.0f);
        addAndMakeVisible(help);
    }
    void paint(juce::Graphics& g) override {
        Page::paint(g);
        card(g, barArea, "EXPORT");
        card(g, helpArea, "OPTIONS");
    }
    void resized() override {
        auto r = content();
        barArea = r.removeFromTop(80);
        bar.setBounds(barArea.reduced(8, 8).withTrimmedTop(22));
        r.removeFromTop(10);
        helpArea = r.removeFromTop(260);
        help.setBounds(helpArea.reduced(12, 8).withTrimmedTop(24));
    }

private:
    ExportBar bar;
    juce::Label help;
    juce::Rectangle<int> barArea, helpArea;
};

// ================================================================== 11. Settings
class SettingsPage : public Page {
public:
    explicit SettingsPage(NoteCommProcessor& p) : Page(PageId::Settings), proc(p), mixer(p) {
        sound.setButtonText("Play the preview kit in the plug-in");
        sound.setTooltip("Hear the drums through Note Communication's own audio output. Your drum library is driven by MIDI out either way.");
        sound.setToggleState(proc.previewKit.load(), juce::dontSendNotification);
        sound.onClick = [this] { proc.previewKit = sound.getToggleState(); };
        dimLabel(kitLabel, "Kit", 12.0f);
        dimLabel(volLabel, "Volume", 12.0f);
        volume.setSliderStyle(juce::Slider::LinearHorizontal);
        volume.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        volume.setTooltip("Preview kit volume");
        volumeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.params, "previewVolume", volume);
        kitEdit.onClick = [this] { openKitEditor(); };
        kitEdit.setTooltip("Sample kit editor: assign samples, velocity layers, gain/pan/tune/decay");
        kitBox.onChange = [this] { onKitChosen(); };
        proc.onKitLoaded = [this] { refreshKitBox(); };
        for (juce::Component* c : std::initializer_list<juce::Component*>{&sound, &kitLabel, &kitBox, &kitEdit, &volLabel, &volume, &mixer}) addAndMakeVisible(c);
        mixer.syncFromParams();
        refreshKitBox();
    }
    ~SettingsPage() override {
        proc.onKitLoaded = nullptr;
        if (kitWindow) delete kitWindow.getComponent();
    }
    void refreshKitBox() {
        kitFiles = KitEditor::userKits();
        kitBox.clear(juce::dontSendNotification);
        kitBox.addItem("Built-in kit", 1);
        if (proc.hasSampleKit()) kitBox.addItem("Sample kit: " + juce::String(proc.sampleKitDef().name), 2);
        if (!kitFiles.isEmpty()) {
            kitBox.addSeparator();
            kitBox.addSectionHeading("My kits");
            for (int i = 0; i < kitFiles.size(); ++i) kitBox.addItem(kitFiles[i].getFileNameWithoutExtension(), 100 + i);
        }
        kitBox.addSeparator();
        kitBox.addItem("Import sample folder...", 3);
        kitBox.setSelectedId(proc.useSampleKit.load() && proc.hasSampleKit() ? 2 : 1, juce::dontSendNotification);
        kitBox.setTooltip(proc.sampleKitStatus());
    }
    void onKitChosen() {
        const int choice = kitBox.getSelectedId();
        if (choice == 1) proc.useSampleKit = false;
        else if (choice == 2) proc.useSampleKit = proc.hasSampleKit();
        else if (choice >= 100 && choice - 100 < kitFiles.size()) {
            juce::String err;
            if (!KitEditor::openKitFile(proc, kitFiles[choice - 100], err))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Open kit", err);
        } else if (choice == 3) {
            chooser = std::make_unique<juce::FileChooser>("Choose a folder of drum samples", juce::File());
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this](const juce::FileChooser& fc) {
                if (fc.getResult() == juce::File()) { refreshKitBox(); return; }
                juce::String rep;
                const bool ok = KitEditor::importFolder(proc, fc.getResult(), rep);
                juce::AlertWindow::showMessageBoxAsync(ok ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon, "Import samples",
                                                       rep + (ok ? "\n\nOpen Kit Editor to adjust, test and save the kit." : ""));
                refreshKitBox();
            });
            return;
        }
        refreshKitBox();
    }
    void openKitEditor() {
        if (kitWindow) { kitWindow->toFront(true); return; }
        juce::DialogWindow::LaunchOptions o;
        o.dialogTitle = "Sample Kit";
        o.content.setOwned(new KitEditor(proc));
        o.componentToCentreAround = this;
        o.dialogBackgroundColour = theme::panel;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = true;
        kitWindow = o.launchAsync();
    }
    void paint(juce::Graphics& g) override { Page::paint(g); card(g, soundArea, "PREVIEW SOUND"); }
    void resized() override {
        auto r = content();
        soundArea = r.removeFromTop(84);
        auto s = soundArea.reduced(12, 8).withTrimmedTop(24);
        sound.setBounds(s.removeFromLeft(270).withHeight(26));
        kitLabel.setBounds(s.removeFromLeft(30).withHeight(26).withTrimmedTop(5));
        kitBox.setBounds(s.removeFromLeft(240).withHeight(26));
        s.removeFromLeft(6);
        kitEdit.setBounds(s.removeFromLeft(110).withHeight(26));
        s.removeFromLeft(20);
        volLabel.setBounds(s.removeFromLeft(56).withHeight(26).withTrimmedTop(5));
        volume.setBounds(s.removeFromLeft(200).withHeight(26));
        r.removeFromTop(10);
        mixer.setBounds(r);
    }

private:
    NoteCommProcessor& proc;
    MixerView mixer;
    juce::ToggleButton sound;
    juce::Label kitLabel, volLabel;
    juce::ComboBox kitBox;
    juce::TextButton kitEdit{"Kit Editor..."};
    juce::Slider volume;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttachment;
    juce::Array<juce::File> kitFiles;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Component::SafePointer<juce::DialogWindow> kitWindow;
    juce::Rectangle<int> soundArea;
};

}  // namespace

// ================================================================== shared
const char* pageTitle(PageId p) { return kPageText[static_cast<int>(p)].title; }
const char* pageSubtitle(PageId p) { return kPageText[static_cast<int>(p)].subtitle; }

void Page::paint(juce::Graphics& g) {
    auto r = getLocalBounds().reduced(18, 0).withHeight(62);
    g.setColour(theme::accent);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText(juce::String(static_cast<int>(id) + 1).paddedLeft('0', 2), r.removeFromLeft(30).withTrimmedTop(14).withHeight(22),
               juce::Justification::centredLeft);
    g.setColour(theme::text);
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.drawText(pageTitle(id), r.withTrimmedTop(10).withHeight(26), juce::Justification::centredLeft);
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(12.5f));
    g.drawText(pageSubtitle(id), r.withTrimmedTop(36).withHeight(18), juce::Justification::centredLeft, true);
}

void Sidebar::paint(juce::Graphics& g) {
    g.fillAll(theme::panel.darker(0.25f).withAlpha(0.94f));
    g.setColour(theme::outline);
    g.fillRect(getWidth() - 1, 0, 1, getHeight());
    for (int i = 0; i < kPageCount; ++i) {
        juce::Rectangle<int> r(0, kTop + i * kItemH, getWidth() - 1, kItemH);
        const bool sel = static_cast<int>(current) == i;
        if (sel) {
            g.setColour(theme::accentDark.withAlpha(0.55f));
            g.fillRect(r);
            g.setColour(theme::accent);
            g.fillRect(r.removeFromLeft(3));
        } else if (hover == i) {
            g.setColour(theme::panelLight.withAlpha(0.7f));
            g.fillRect(r);
        }
        auto t = juce::Rectangle<int>(0, kTop + i * kItemH, getWidth() - 1, kItemH).reduced(14, 0);
        g.setColour(sel ? theme::accent : theme::textDim);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText(juce::String(i + 1).paddedLeft('0', 2), t.removeFromLeft(24), juce::Justification::centredLeft);
        g.setColour(sel ? theme::text : theme::text.withAlpha(0.8f));
        g.setFont(juce::FontOptions(13.5f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawText(pageTitle(static_cast<PageId>(i)), t, juce::Justification::centredLeft, true);
    }
}

int Sidebar::itemAt(juce::Point<int> p) const {
    const int i = (p.y - kTop) / kItemH;
    return p.y >= kTop && i >= 0 && i < kPageCount ? i : -1;
}

void Sidebar::mouseMove(const juce::MouseEvent& e) {
    const int h = itemAt(e.getPosition());
    if (h != hover) {
        hover = h;
        setTooltip(h >= 0 ? juce::String(pageSubtitle(static_cast<PageId>(h))) : juce::String());
        repaint();
    }
}

void Sidebar::mouseUp(const juce::MouseEvent& e) {
    const int i = itemAt(e.getPosition());
    if (i < 0) return;
    setCurrent(static_cast<PageId>(i));
    if (onSelect) onSelect(current);
}

std::unique_ptr<Page> createPage(PageId id, NoteCommProcessor& proc) {
    switch (id) {
        case PageId::Generator: return std::make_unique<GeneratorPage>(proc);
        case PageId::Genre: return std::make_unique<GenrePage>(proc.state);
        case PageId::DrumControl: return std::make_unique<DrumControlPage>(proc);
        case PageId::Humanize: return std::make_unique<HumanizationPage>(proc.state);
        case PageId::Editor: return std::make_unique<EditorPage>(proc);
        case PageId::Routing: return std::make_unique<RoutingPage>(proc);
        case PageId::Arranger: return std::make_unique<ArrangerPage>(proc);
        case PageId::Mapping: return std::make_unique<MappingPage>(proc);
        case PageId::Presets: return std::make_unique<PresetPage>(proc.state);
        case PageId::Export: return std::make_unique<ExportPage>(proc.state);
        case PageId::Settings: return std::make_unique<SettingsPage>(proc);
        case PageId::Count: break;
    }
    return nullptr;
}
