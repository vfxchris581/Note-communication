#include "MidiMonitor.h"

#include "Theme.h"

using namespace nc;

MidiMonitor::MidiMonitor(NoteCommProcessor& p) : proc(p) {
    clearBtn.onClick = [this] { log.clear(); repaint(); };
    clearBtn.setTooltip("Clear the event list");
    addAndMakeVisible(clearBtn);
    startTimerHz(30);
}

void MidiMonitor::poll() {
    bool any = false;
    proc.monitor.drain([&](const MonitorEvent& e) {
        log.push_front(e);
        if (e.articulation >= 0 && e.articulation < kArticulationCount) {
            const auto g = static_cast<size_t>(groupOf(static_cast<Articulation>(e.articulation)));
            glow[g] = 1.0f;
            lastVel[g] = e.velocity;
        }
        any = true;
    });
    while (log.size() > 300) log.pop_back();
    total = proc.monitor.totalSent();
    bool fading = false;
    for (auto& v : glow) if (v > 0) { v = juce::jmax(0.0f, v - 0.08f); fading = true; }
    if (any || fading) repaint();
}

void MidiMonitor::paint(juce::Graphics& g) {
    auto r = getLocalBounds();
    g.setColour(theme::panel.withAlpha(0.9f));
    g.fillRoundedRectangle(r.toFloat(), 6.0f);
    g.setColour(theme::outline);
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 6.0f, 1.0f);
    r.reduce(12, 8);
    auto head = r.removeFromTop(20);
    g.setColour(theme::accent);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText("MIDI OUTPUT MONITOR", head, juce::Justification::centredLeft);
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(11.5f));
    g.drawText(juce::String(static_cast<juce::int64>(total)) + " notes sent", head.withTrimmedRight(70), juce::Justification::centredRight);
    r.removeFromTop(6);

    // Activity lights.
    auto lights = r.removeFromTop(46);
    const int lw = lights.getWidth() / 5;
    for (int i = 0; i < 5; ++i) {
        auto c = lights.removeFromLeft(lw).reduced(4, 2);
        const auto grp = static_cast<TrackGroup>(i);
        const auto col = theme::forGroup(grp);
        g.setColour(theme::bg);
        g.fillRoundedRectangle(c.toFloat(), 5.0f);
        g.setColour(col.withAlpha(0.15f + 0.85f * glow[static_cast<size_t>(i)]));
        g.fillRoundedRectangle(c.removeFromLeft(10).toFloat().reduced(1), 3.0f);
        g.setColour(theme::text);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(groupName(grp), c.withTrimmedLeft(8).removeFromTop(c.getHeight() / 2 + 2), juce::Justification::bottomLeft);
        g.setColour(theme::textDim);
        g.setFont(juce::FontOptions(11.0f));
        g.drawText(lastVel[static_cast<size_t>(i)] > 0 ? "vel " + juce::String(lastVel[static_cast<size_t>(i)]) : juce::String("-"),
                   c.withTrimmedLeft(8).withTrimmedTop(c.getHeight() / 2 + 2), juce::Justification::topLeft);
    }
    r.removeFromTop(8);

    // Event list.
    g.setFont(juce::FontOptions(11.5f));
    const int rowH = 17;
    auto header = r.removeFromTop(rowH);
    const int cols[] = {90, 150, 50, 40, 0};
    auto col = [&](juce::Rectangle<int>& row, int i) { return cols[i] ? row.removeFromLeft(cols[i]) : row; };
    {
        auto h = header;
        g.setColour(theme::textDim);
        const char* titles[] = {"Position", "Drum", "Note", "Ch", "Velocity"};
        for (int i = 0; i < 5; ++i) g.drawText(titles[i], col(h, i), juce::Justification::centredLeft);
    }
    g.setColour(theme::outline);
    g.fillRect(r.removeFromTop(1));
    if (log.empty()) {
        g.setColour(theme::textDim);
        g.drawText("Press Play (or start the DAW with Follow DAW on). Every note sent to the drum instrument appears here.",
                   r, juce::Justification::centred, true);
        return;
    }
    const auto& song = proc.state.song;
    for (const auto& e : log) {
        if (r.getHeight() < rowH) break;
        auto row = r.removeFromTop(rowH);
        juce::String pos = "test";
        if (e.tick >= 0) {
            // bar.beat from the start of the song (sections may change meter).
            Tick t = e.tick;
            int barNo = 1;
            for (size_t s = 0; s < song.sections.size(); ++s) {
                const Tick len = song.sectionLength(s), tpb = song.timeSigOf(s).ticksPerBar();
                if (t < len || s + 1 == song.sections.size()) {
                    barNo += static_cast<int>(t / tpb);
                    const Tick inBar = t % tpb;
                    const Tick beat = song.timeSigOf(s).ticksPerBeatUnit();
                    pos = juce::String(barNo) + "." + juce::String(static_cast<int>(inBar / beat) + 1) + "." +
                          juce::String(static_cast<int>(inBar % beat)).paddedLeft('0', 3);
                    break;
                }
                barNo += static_cast<int>(len / tpb);
                t -= len;
            }
        }
        const auto art = e.articulation >= 0 ? static_cast<Articulation>(e.articulation) : Articulation::Kick;
        g.setColour(theme::text);
        g.drawText(pos, col(row, 0), juce::Justification::centredLeft);
        g.setColour(e.articulation >= 0 ? theme::forGroup(groupOf(art)) : theme::text);
        g.drawText(e.articulation >= 0 ? articulationName(art) : "?", col(row, 1), juce::Justification::centredLeft);
        g.setColour(theme::text);
        g.drawText(juce::String(e.note), col(row, 2), juce::Justification::centredLeft);
        g.drawText(juce::String(e.channel), col(row, 3), juce::Justification::centredLeft);
        auto vb = col(row, 4).reduced(0, 4);
        g.setColour(theme::bg);
        g.fillRect(vb.withWidth(juce::jmin(vb.getWidth() - 30, 160)));
        g.setColour(theme::accent);
        g.fillRect(vb.withWidth(juce::jmin(vb.getWidth() - 30, 160) * e.velocity / 127));
        g.setColour(theme::textDim);
        g.drawText(juce::String(e.velocity), vb.withTrimmedLeft(juce::jmin(vb.getWidth() - 30, 160) + 6), juce::Justification::centredLeft);
    }
}

void MidiMonitor::resized() { clearBtn.setBounds(getWidth() - 72, 6, 60, 22); }
