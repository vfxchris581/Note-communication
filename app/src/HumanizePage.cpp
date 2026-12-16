#include "HumanizePage.h"

#include "Theme.h"

using namespace nc;

// ------------------------------------------------------------------ profile card
class HumanizePage::ProfileCard : public juce::Component, public juce::SettableTooltipClient {
public:
    ProfileCard(HumanizeProfile p, std::function<void(HumanizeProfile)> pick) : profile(p), onPick(std::move(pick)) {
        setTooltip(humanizeProfileDescription(p));
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void setActive(bool a) { if (a != active) { active = a; repaint(); } }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(active ? theme::accentDark.withAlpha(0.85f) : (isMouseOver() ? theme::panelLight : theme::panel));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(active ? theme::accent : theme::outline);
        g.drawRoundedRectangle(r, 6.0f, active ? 2.0f : 1.0f);
        auto t = getLocalBounds().reduced(10, 8);
        g.setColour(theme::text);
        g.setFont(juce::FontOptions(13.5f, juce::Font::bold));
        g.drawText(humanizeProfileName(profile), t.removeFromTop(18), juce::Justification::centredLeft, true);
        g.setColour(active ? theme::text.withAlpha(0.85f) : theme::textDim);
        g.setFont(juce::FontOptions(11.5f));
        g.drawFittedText(humanizeProfileDescription(profile), t.withTrimmedTop(3), juce::Justification::topLeft, 3, 0.9f);
    }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseUp(const juce::MouseEvent& e) override { if (getLocalBounds().contains(e.getPosition())) onPick(profile); }
    HumanizeProfile profile;

private:
    std::function<void(HumanizeProfile)> onPick;
    bool active = false;
};

// ------------------------------------------------------------------ preview
// The first two bars of the selected section as performed: a velocity bar per stroke, drawn
// where the stroke actually lands, with a tick showing its grid position. Timing offsets are
// drawn 6x larger than life so a few milliseconds are visible.
class HumanizePage::Preview : public juce::Component {
public:
    explicit Preview(AppState& s) : state(s) {}
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(theme::panel.withAlpha(0.9f));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(theme::outline);
        g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        auto area = getLocalBounds().reduced(12, 8);
        g.setColour(theme::accent);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText("PERFORMANCE PREVIEW", area.removeFromTop(16), juce::Justification::centredLeft);
        g.setColour(theme::textDim);
        g.setFont(juce::FontOptions(11.0f));
        if (!state.hasSection() || state.song.sections.empty()) {
            g.drawText("Generate a song to see how the drummer plays it.", area, juce::Justification::centred);
            return;
        }
        const auto i = static_cast<size_t>(state.selectedSection);
        const auto& sec = state.song.sections[i];
        const Tick bar = state.song.timeSigOf(i).ticksPerBar();
        const Tick span = std::min<Tick>(2 * bar, state.song.sectionLength(i));
        g.drawText(juce::String(sectionTypeName(sec.type)) + ", first " + juce::String(span / bar) + " bars. Bar height = velocity, "
                       "white tick = grid, offsets shown 6x.",
                   area.removeFromTop(16), juce::Justification::centredLeft);
        area.removeFromTop(4);
        const TrackGroup lanes[] = {TrackGroup::Cymbals, TrackGroup::HiHat, TrackGroup::Toms, TrackGroup::Snare, TrackGroup::Kick};
        const int labelW = 64;
        const int laneH = area.getHeight() / 5;
        const double bpm = state.song.bpmOf(i);
        for (int l = 0; l < 5; ++l) {
            auto lane = area.withY(area.getY() + l * laneH).withHeight(laneH - 3);
            g.setColour(theme::textDim);
            g.drawText(groupName(lanes[l]), lane.removeFromLeft(labelW), juce::Justification::centredLeft);
            g.setColour(theme::bg.withAlpha(0.6f));
            g.fillRect(lane);
            const float x0 = static_cast<float>(lane.getX()), w = static_cast<float>(lane.getWidth());
            for (Tick t = 0; t <= span; t += kPPQ) {
                g.setColour(t % bar == 0 ? theme::gridBar : theme::gridBeat);
                g.fillRect(x0 + w * static_cast<float>(t) / static_cast<float>(span), static_cast<float>(lane.getY()), 1.0f, static_cast<float>(lane.getHeight()));
            }
            for (const Hit& h : sec.hits) {
                if (h.gridTick >= span || groupOf(h.art) != lanes[l]) continue;
                const float gx = x0 + w * static_cast<float>(h.gridTick) / static_cast<float>(span);
                const float off = static_cast<float>(h.tick - h.gridTick) * 6.0f;
                const float ax = juce::jlimit(x0, x0 + w - 2, x0 + w * (static_cast<float>(h.gridTick) + off) / static_cast<float>(span));
                const float hgt = static_cast<float>(lane.getHeight()) * static_cast<float>(h.velocity) / 127.0f;
                const float y = static_cast<float>(lane.getBottom()) - hgt;
                const bool ghost = h.has(kFlagGhost) || h.art == Articulation::SnareGhost;
                g.setColour(theme::forGroup(lanes[l]).withAlpha(ghost ? 0.5f : 0.95f));
                g.fillRect(ax - 1.0f, y, 3.0f, hgt);
                g.setColour(theme::accent2.withAlpha(0.7f));
                g.fillRect(gx, static_cast<float>(lane.getBottom()) - 3.0f, 1.0f, 3.0f);
            }
            juce::ignoreUnused(bpm);
        }
    }

private:
    AppState& state;
};

// ------------------------------------------------------------------ page
HumanizePage::HumanizePage(AppState& s) : state(s) {
    for (int i = 1; i < kHumanizeProfileCount; ++i) {
        cards.push_back(std::make_unique<ProfileCard>(static_cast<HumanizeProfile>(i), [this](HumanizeProfile p) {
            applyHumanizeProfile(p, state.song.settings.humanize);
            state.rehumanizeLive();
        }));
        addAndMakeVisible(*cards.back());
    }

    amount.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    amount.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 22);
    amount.setRange(0, 100, 1);
    amount.setTextValueSuffix(" %");
    amount.setTooltip("Humanization amount. 0 % plays the part exactly as programmed; 100 % is the full performance of the chosen drummer.");
    amount.onValueChange = [this] {
        if (refreshing) return;
        state.song.settings.humanize.amount = amount.getValue() / 100.0;
        state.rehumanizeLive();
    };
    addAndMakeVisible(amount);
    amountLabel.setText("AMOUNT", juce::dontSendNotification);
    amountLabel.setJustificationType(juce::Justification::centred);
    amountLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    amountLabel.setColour(juce::Label::textColourId, theme::accent);
    addAndMakeVisible(amountLabel);
    profileInfo.setFont(juce::FontOptions(12.5f));
    profileInfo.setColour(juce::Label::textColourId, theme::textDim);
    addAndMakeVisible(profileInfo);

    using H = HumanizeSettings;
    auto& tight = knob("Tightness", &H::tightness, "How closely the drummer locks to the grid. 100 % = perfectly quantized timing.");
    auto& timing = knob("Timing drift", &H::timingVariation, "Size of the drummer's micro-timing: shared tempo breathing plus per-limb drift. Fast passages always stay tighter.");
    auto& feel = knob("Groove feel", &H::grooveFeel, "Strength of the genre's feel: laid-back snare, pushed cymbals. 50 % = the genre's natural feel, 0 % = none.");
    auto& vel = knob("Velocity variation", &H::velocityVariation, "Stroke-to-stroke dynamics. Correlated, never random noise: phrases swell and settle.");
    auto& accent = knob("Accent strength", &H::accentStrength, "Contrast between accented strokes (backbeats, accents) and the strokes between them.");
    auto& ghost = knob("Ghost notes", &H::ghostDynamics, "Ghost-note level: 0 % barely there, 100 % clearly audible. Ghosts always stay below the main strokes.");
    auto& attack = knob("Intensity", &H::performanceIntensity, "Overall attack: relaxed below 50 %, digging in above.");
    auto& kick = knob("Kick consistency", &H::kickConsistency, "How even the feet are. 100 % = every kick identical (modern metal), 0 % = dynamic feet with fatigue in long runs.");
    auto& snare = knob("Snare consistency", &H::snareConsistency, "How even the backbeats are. 100 % = identical snares.");
    auto& hat = knob("Hi-hat articulation", &H::hiHatArticulation, "Hi-hat and ride shaping: shoulder strokes on the beat, lighter tip strokes on the subdivisions.");
    auto& cym = knob("Cymbal accents", &H::cymbalAccents, "How hard crashes, chinas, splashes and stacks are hit.");
    auto& flam = knob("Flam width", &H::flamWidth, "Spacing between the grace note and the main stroke: tight (0 %) to open (100 %).");
    auto& roll = knob("Roll crescendo", &H::rollShape, "How much rolls and fills build towards their landing. 0 % = flat.");

    for (auto* t : {&ghostToggle, &flamToggle}) {
        addAndMakeVisible(*t);
        t->onClick = [this] {
            if (refreshing) return;
            auto& h = state.song.settings.humanize;
            h.ghostNotes = ghostToggle.getToggleState();
            h.flams = flamToggle.getToggleState();
            state.regenerateAll();  // ghosts and flams are notes, so the parts are rewritten
        };
    }
    ghostToggle.setTooltip("Write ghost notes when generating (regenerates the song)");
    flamToggle.setTooltip("Write flams and grace notes when generating (regenerates the song)");

    groups = {{"TIMING", {&tight, &timing, &feel}, {}, {}},
              {"DYNAMICS", {&vel, &accent, &ghost, &attack}, {}, {}},
              {"INSTRUMENTS", {&kick, &snare, &hat, &cym}, {}, {}},
              {"TECHNIQUE", {&flam, &roll}, {&ghostToggle, &flamToggle}, {}}};

    newTake.setTooltip("A different human performance of the same notes (same profile and settings)");
    newTake.onClick = [this] {
        for (auto& sec : state.song.sections) sec.humanizeSalt++;
        state.rehumanizeLive();
    };
    resetBtn.setTooltip("Put every control back to the values of the last chosen profile");
    resetBtn.onClick = [this] {
        auto& h = state.song.settings.humanize;
        applyHumanizeProfile(lastProfile, h);
        state.rehumanizeLive();
    };
    addAndMakeVisible(newTake);
    addAndMakeVisible(resetBtn);

    preview = std::make_unique<Preview>(state);
    addAndMakeVisible(*preview);
    state.addChangeListener(this);
    refresh();
}

HumanizePage::~HumanizePage() { state.removeChangeListener(this); }

HumanizePage::Knob& HumanizePage::knob(const juce::String& name, double HumanizeSettings::*field, const juce::String& tip) {
    auto k = std::make_unique<Knob>();
    k->field = field;
    k->slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
    k->slider->setRange(0, 100, 1);
    k->slider->setTextValueSuffix(" %");
    k->slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 18);
    k->slider->setTooltip(tip);
    k->slider->setDoubleClickReturnValue(true, 50);
    auto* raw = k.get();
    k->slider->onValueChange = [this, raw] {
        if (refreshing) return;
        state.song.settings.humanize.*(raw->field) = raw->slider->getValue() / 100.0;
        edited();
    };
    k->label = std::make_unique<juce::Label>(name, name);
    k->label->setJustificationType(juce::Justification::centred);
    k->label->setFont(juce::FontOptions(11.5f));
    k->label->setColour(juce::Label::textColourId, theme::text);
    k->label->setTooltip(tip);
    addAndMakeVisible(*k->slider);
    addAndMakeVisible(*k->label);
    knobs.push_back(std::move(k));
    return *knobs.back();
}

void HumanizePage::edited() {
    auto& h = state.song.settings.humanize;
    h.profile = matchHumanizeProfile(h);
    state.rehumanizeLive();
}

void HumanizePage::refresh() {
    refreshing = true;
    const auto& h = state.song.settings.humanize;
    if (h.profile != HumanizeProfile::Custom) lastProfile = h.profile;
    for (auto& c : cards) c->setActive(c->profile == h.profile);
    amount.setValue(h.amount * 100.0, juce::dontSendNotification);
    for (auto& k : knobs) k->slider->setValue(h.*(k->field) * 100.0, juce::dontSendNotification);
    ghostToggle.setToggleState(h.ghostNotes, juce::dontSendNotification);
    flamToggle.setToggleState(h.flams, juce::dontSendNotification);
    profileInfo.setText(h.profile == HumanizeProfile::Custom
                            ? juce::String("Custom settings (based on ") + humanizeProfileName(lastProfile) + "). Choose a profile to start again."
                            : juce::String("Profile: ") + humanizeProfileName(h.profile) + ". Changing any control below makes it Custom.",
                        juce::dontSendNotification);
    resetBtn.setEnabled(h.profile == HumanizeProfile::Custom);
    refreshing = false;
    preview->repaint();
}

void HumanizePage::paint(juce::Graphics& g) {
    g.setColour(theme::glassPanel);
    g.fillRoundedRectangle(amountArea.toFloat(), 8.0f);
    for (const auto& gr : groups) {
        g.setColour(theme::glassPanel);
        g.fillRoundedRectangle(gr.area.toFloat(), 8.0f);
        g.setColour(theme::outline);
        g.drawRoundedRectangle(gr.area.toFloat().reduced(0.5f), 8.0f, 1.0f);
        g.setColour(theme::accent);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(gr.title, gr.area.reduced(12, 8).removeFromTop(16), juce::Justification::centredLeft);
    }
}

void HumanizePage::resized() {
    auto r = getLocalBounds();
    // Profiles.
    auto cardsRow = r.removeFromTop(78);
    const int cw = (cardsRow.getWidth() - 8 * (static_cast<int>(cards.size()) - 1)) / static_cast<int>(cards.size());
    for (auto& c : cards) { c->setBounds(cardsRow.removeFromLeft(cw)); cardsRow.removeFromLeft(8); }
    r.removeFromTop(6);
    auto infoRow = r.removeFromTop(28);
    resetBtn.setBounds(infoRow.removeFromRight(130).reduced(0, 2));
    infoRow.removeFromRight(8);
    newTake.setBounds(infoRow.removeFromRight(160).reduced(0, 2));
    profileInfo.setBounds(infoRow);
    r.removeFromTop(8);

    // Knob row on top (sized to the knobs), performance preview below with the rest.
    const int knobRowH = juce::jlimit(170, 230, r.getHeight() / 2);
    auto knobRow = r.removeFromTop(knobRowH);
    r.removeFromTop(10);
    preview->setBounds(r);
    r = knobRow;

    // Amount + four groups of knobs.
    amountArea = r.removeFromLeft(170);
    auto a = amountArea.reduced(12);
    amountLabel.setBounds(a.removeFromTop(20));
    amount.setBounds(a.withSizeKeepingCentre(a.getWidth(), juce::jmin(a.getHeight(), a.getWidth() + 30)));
    r.removeFromLeft(10);
    int totalUnits = 0;
    for (auto& gr : groups) totalUnits += static_cast<int>(gr.knobs.size());
    const int gap = 10;
    const int unitW = (r.getWidth() - gap * (static_cast<int>(groups.size()) - 1)) / juce::jmax(1, totalUnits);
    for (auto& gr : groups) {
        const int w = unitW * static_cast<int>(gr.knobs.size());
        gr.area = r.removeFromLeft(w);
        r.removeFromLeft(gap);
        auto inner = gr.area.reduced(8, 8).withTrimmedTop(22);
        if (!gr.toggles.empty()) {
            auto tg = inner.removeFromBottom(24 * static_cast<int>(gr.toggles.size()));
            for (auto* t : gr.toggles) t->setBounds(tg.removeFromTop(24).reduced(4, 1));
        }
        const int kw = inner.getWidth() / juce::jmax(1, static_cast<int>(gr.knobs.size()));
        const int kh = juce::jmin(inner.getHeight(), kw + 46);  // knob + label + value, no gap
        inner = inner.withSizeKeepingCentre(inner.getWidth(), kh);
        for (auto* k : gr.knobs) {
            auto cell = inner.removeFromLeft(kw).withHeight(kh);
            k->label->setBounds(cell.removeFromTop(18));
            k->slider->setBounds(cell.reduced(4, 0));
        }
    }
}
