#include "PluginEditor.h"

#include "BinaryData.h"
#include "notecomm/Analysis.h"
#include "notecomm/Midi.h"

using namespace nc;

namespace {
constexpr int kTopH = 52, kSideW = 212, kStatusH = 26;
}

NoteCommEditor::NoteCommEditor(NoteCommProcessor& p) : AudioProcessorEditor(p), proc(p) {
    background = juce::ImageCache::getFromMemory(NoteCommArt::background_jpg, NoteCommArt::background_jpgSize);
    setLookAndFeel(&sharedLnf->lnf);
    for (juce::Component* c : std::initializer_list<juce::Component*>{&sidebar, &projectBtn, &playBtn, &stopBtn, &undoBtn, &redoBtn,
                                                                     &loopBtn, &hostBtn, &midiBtn, &hostInfo})
        addAndMakeVisible(c);
    hostInfo.setFont(juce::FontOptions(12.0f));
    hostInfo.setColour(juce::Label::textColourId, theme::textDim);
    hostInfo.setJustificationType(juce::Justification::centredRight);

    playBtn.setColour(juce::TextButton::buttonColourId, theme::accentDark);
    playBtn.setTooltip("Play (Space). Sends MIDI to the drum instrument from the start, or from the selected section when looping.");
    playBtn.onClick = [this] {
        Tick from = 0;
        if (proc.loopSelection.load() && proc.state.hasSection()) from = proc.state.song.sectionStart(static_cast<size_t>(proc.state.selectedSection));
        proc.play(from);
    };
    stopBtn.onClick = [this] { proc.stop(); };
    stopBtn.setTooltip("Stop and release every sounding note");
    undoBtn.onClick = [this] { proc.state.undo.undo(); };
    redoBtn.onClick = [this] { proc.state.undo.redo(); };
    projectBtn.onClick = [this] { showProjectMenu(); };
    loopBtn.setToggleState(proc.loopSelection.load(), juce::dontSendNotification);
    loopBtn.onClick = [this] { proc.loopSelection = loopBtn.getToggleState(); };
    loopBtn.setTooltip("Loop the selected section");
    hostBtn.setToggleState(proc.followHost.load(), juce::dontSendNotification);
    hostBtn.onClick = [this] { proc.followHost = hostBtn.getToggleState(); proc.syncTempoFromHost = hostBtn.getToggleState(); };
    hostBtn.setTooltip("Play in sync with the DAW transport and follow its tempo and time signature");
    hostBtn.setVisible(!proc.isStandalone());
    midiBtn.setToggleState(proc.midiOut.load(), juce::dontSendNotification);
    midiBtn.onClick = [this] { proc.midiOut = midiBtn.getToggleState(); };
    midiBtn.setTooltip("Send the drums to the drum instrument as MIDI. The light flashes for every note sent.");

    sidebar.onSelect = [this](PageId id) { showPage(id); };
    const int saved = proc.state.properties.getUserSettings()->getIntValue("page", 0);
    showPage(static_cast<PageId>(juce::jlimit(0, kPageCount - 1, saved)));

    proc.state.addChangeListener(this);
    changeListenerCallback(nullptr);
    setResizable(true, true);
    setResizeLimits(1180, 720, 3200, 2200);
    setSize(1480, 900);
    startTimerHz(30);
}

NoteCommEditor::~NoteCommEditor() {
    proc.state.removeChangeListener(this);
    for (auto& pg : pages) pg.reset();
    setLookAndFeel(nullptr);
}

Page* NoteCommEditor::page(PageId id) {
    auto& pg = pages[static_cast<size_t>(id)];
    if (!pg) {
        pg = createPage(id, proc);
        addChildComponent(*pg);
        pg->setBounds(getLocalBounds().withTrimmedTop(kTopH).withTrimmedLeft(kSideW).withTrimmedBottom(kStatusH));
    }
    return pg.get();
}

void NoteCommEditor::showPage(PageId id) {
    auto* shown = page(id);
    for (auto& pg : pages) if (pg) pg->setVisible(pg.get() == shown);
    sidebar.setCurrent(id);
    proc.state.properties.getUserSettings()->setValue("page", static_cast<int>(id));
}

void NoteCommEditor::changeListenerCallback(juce::ChangeBroadcaster*) {
    undoBtn.setEnabled(proc.state.undo.canUndo());
    redoBtn.setEnabled(proc.state.undo.canRedo());
    const auto& s = proc.state.song.settings;
    statusText = juce::String(genreName(s.genre)) + "   |   " + humanizeProfileName(s.humanize.profile) + " " +
                 juce::String(juce::roundToInt(s.humanize.amount * 100)) + " %   |   Map: " + juce::String(proc.state.map.name) +
                 ", channel " + juce::String(proc.state.map.channel);
    repaint();
}

void NoteCommEditor::timerCallback() {
    const Tick t = proc.playheadTick.load();
    const bool playing = proc.internalPlaying.load() || (proc.hostPlaying.load() && proc.followHost.load() && !proc.isStandalone());
    if (auto* pg = pages[static_cast<size_t>(sidebar.getCurrent())].get()) pg->setPlayhead(playing ? t : -1);
    playBtn.setToggleState(proc.internalPlaying.load(), juce::dontSendNotification);
    // The same switches are on the MIDI Routing page: keep both in step.
    midiBtn.setToggleState(proc.midiOut.load(), juce::dontSendNotification);
    hostBtn.setToggleState(proc.followHost.load(), juce::dontSendNotification);
    loopBtn.setToggleState(proc.loopSelection.load(), juce::dontSendNotification);
    juce::String info;
    const auto& s = proc.state.song;
    info << juce::String(s.settings.bpm, 1) << " BPM  " << s.settings.timeSig.num << "/" << s.settings.timeSig.den;
    if (!proc.isStandalone()) {
        const double hb = proc.hostBpm.load();
        info << (hb > 0 ? "   DAW: " + juce::String(hb, 1) + " BPM " + juce::String(proc.hostNum.load()) + "/" + juce::String(proc.hostDen.load())
                        : juce::String("   DAW: no tempo"));
        if (proc.hostPlaying.load()) info << juce::String::fromUTF8("  \xe2\x96\xb6");
    }
    if (!s.sections.empty()) {
        const int secs = static_cast<int>(s.durationSeconds());
        info << "   " << secs / 60 << ":" << juce::String(secs % 60).paddedLeft('0', 2);
    }
    hostInfo.setText(info, juce::dontSendNotification);
    // MIDI activity light.
    const uint64_t sent = proc.monitor.totalSent();
    const float before = midiGlow;
    if (sent != lastSent) { midiGlow = 1.0f; lastSent = sent; }
    else midiGlow = juce::jmax(0.0f, midiGlow - 0.12f);
    if (std::abs(midiGlow - before) > 1e-4f) {
        repaint(midiBtn.getRight(), 0, 16, kTopH);
        repaint(getLocalBounds().removeFromBottom(kStatusH));  // notes-sent count
    }
}

void NoteCommEditor::paint(juce::Graphics& g) {
    g.fillAll(theme::bg);
    if (background.isValid()) {
        // Artwork behind the page area, darkened so it never competes with the controls.
        const auto area = getLocalBounds().withTrimmedLeft(kSideW).toFloat();
        const float side = area.getHeight();
        const juce::Rectangle<float> art(area.getCentreX() - side * 0.5f, 0.0f, side, side);
        g.drawImage(background, art, juce::RectanglePlacement::stretchToFit);
        const float fade = side * 0.12f;
        g.setGradientFill(juce::ColourGradient(theme::bg, art.getX(), 0, theme::bg.withAlpha(0.0f), art.getX() + fade, 0, false));
        g.fillRect(art.withWidth(fade));
        g.setGradientFill(juce::ColourGradient(theme::bg.withAlpha(0.0f), art.getRight() - fade, 0, theme::bg, art.getRight(), 0, false));
        g.fillRect(art.withLeft(art.getRight() - fade));
        g.setColour(juce::Colours::black.withAlpha(0.7f));
        g.fillAll();
    }
    // Top bar.
    g.setColour(theme::panel.darker(0.3f));
    g.fillRect(0, 0, getWidth(), kTopH);
    g.setColour(theme::outline);
    g.fillRect(0, kTopH, getWidth(), 1);
    g.setColour(theme::accent);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("NOTE COMMUNICATION", 16, 8, kSideW - 16, 22, juce::Justification::centredLeft);
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("METAL MIDI DRUM GENERATOR", 16, 29, kSideW - 16, 14, juce::Justification::centredLeft);
    auto& st = proc.state;
    juce::String t = st.projectFile.existsAsFile() ? st.projectFile.getFileNameWithoutExtension() : juce::String(st.song.title);
    if (st.dirty) t << " *";
    g.setColour(theme::text);
    g.setFont(juce::FontOptions(12.5f));
    g.drawText(t, projectBtn.getX() - 2, kTopH - 16, 260, 14, juce::Justification::centredLeft, true);
    // MIDI activity light next to the MIDI out switch.
    const auto led = juce::Rectangle<float>(static_cast<float>(midiBtn.getRight() + 2), kTopH * 0.5f - 5.0f, 10.0f, 10.0f);
    g.setColour(theme::bg);
    g.fillEllipse(led);
    g.setColour(theme::accent.withAlpha(proc.midiOut.load() ? 0.2f + 0.8f * midiGlow : 0.08f));
    g.fillEllipse(led.reduced(1.5f));
    // Status line.
    auto sb = getLocalBounds().removeFromBottom(kStatusH);
    g.setColour(theme::panel.darker(0.3f));
    g.fillRect(sb);
    g.setColour(theme::outline);
    g.fillRect(sb.removeFromTop(1));
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(11.5f));
    const juce::String out = proc.midiOut.load() ? "MIDI out ON" : "MIDI out OFF";
    g.drawText(out + "   |   " + juce::String(static_cast<juce::int64>(proc.monitor.totalSent())) + " notes sent   |   " + statusText,
               sb.reduced(14, 0), juce::Justification::centredLeft, true);
    g.drawText("v" NOTECOMM_VERSION, sb.reduced(14, 0), juce::Justification::centredRight);
}

void NoteCommEditor::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(kTopH).reduced(10, 10);
    top.removeFromLeft(kSideW - 10);
    auto place = [&](juce::Component& c, int w) { c.setBounds(top.removeFromLeft(w).withTrimmedBottom(10)); top.removeFromLeft(6); };
    place(projectBtn, 80);
    place(undoBtn, 54);
    place(redoBtn, 54);
    top.removeFromLeft(18);
    place(playBtn, 64);
    place(stopBtn, 64);
    place(loopBtn, 104);
    if (hostBtn.isVisible()) place(hostBtn, 104);
    top.removeFromLeft(10);
    place(midiBtn, 84);
    top.removeFromLeft(20);
    hostInfo.setBounds(top.withTrimmedBottom(10));
    r.removeFromBottom(kStatusH);
    sidebar.setBounds(r.removeFromLeft(kSideW));
    for (auto& pg : pages) if (pg) pg->setBounds(r);
}

bool NoteCommEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress::spaceKey) {
        if (proc.internalPlaying.load()) proc.stop();
        else playBtn.onClick();
        return true;
    }
    if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'S') {
        if (proc.state.projectFile.existsAsFile()) proc.state.saveProject(proc.state.projectFile);
        else showProjectMenu();
        return true;
    }
    return false;
}

void NoteCommEditor::showProjectMenu() {
    juce::PopupMenu m;
    auto& st = proc.state;
    m.addItem("New Project", [this] { proc.stop(); proc.state.newProject(); });
    m.addItem("Open Project...", [this] {
        chooser = std::make_unique<juce::FileChooser>("Open Note Communication project", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.mdm");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            proc.stop();
            if (!proc.state.loadProject(fc.getResult()))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Open project", proc.state.lastError);
        });
    });
    m.addItem("Save Project", st.projectFile.existsAsFile(), false, [this] { proc.state.saveProject(proc.state.projectFile); });
    m.addItem("Save Project As...", [this] {
        chooser = std::make_unique<juce::FileChooser>("Save Note Communication project",
                                                      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(juce::String(proc.state.song.title) + ".mdm"), "*.mdm");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            if (!proc.state.saveProject(fc.getResult().withFileExtension("mdm")))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save project", proc.state.lastError);
        });
    });
    m.addSeparator();
    m.addItem("Import MIDI into selected section...", st.hasSection(), false, [this] {
        chooser = std::make_unique<juce::FileChooser>("Import MIDI drums (uses the current drum map)", juce::File(), "*.mid;*.midi");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            try {
                auto info = readMidi(readFileBytes(fc.getResult().getFullPathName().toStdString()));
                auto hits = hitsFromMidi(info, proc.state.map);
                const int i = proc.state.selectedSection;
                proc.state.perform("Import MIDI", [i, hits](Song& s) {
                    auto& sec = s.sections[static_cast<size_t>(i)];
                    const Tick len = s.sectionLength(static_cast<size_t>(i));
                    sec.hits.clear();
                    for (auto h : hits) if (h.gridTick < len) sec.hits.push_back(h);
                    assignDefaultLimbs(sec.hits, s.settings.leadRightFoot);
                    sortHits(sec.hits);
                });
            } catch (const std::exception& e) {
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Import MIDI", e.what());
            }
        });
    });
    m.addItem("Check playability of selected section", st.hasSection(), false, [this] {
        const auto& s = proc.state.song;
        const size_t i = static_cast<size_t>(proc.state.selectedSection);
        auto a = analyzeHits(s.sections[i].hits, s.bpmOf(i), s.settings.skill, s.settings.kit);
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Performance analysis", juce::String(a.text()));
    });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&projectBtn));
}

