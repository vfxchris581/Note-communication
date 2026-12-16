#pragma once
// The application's eleven pages and the sidebar that switches between them.
// Every page works on the same AppState / processor, so a change on one page is seen at once
// on the others and in the MIDI output.
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

enum class PageId { Generator, Genre, DrumControl, Humanize, Editor, Routing, Arranger, Mapping, Presets, Export, Settings, Count };
constexpr int kPageCount = static_cast<int>(PageId::Count);
const char* pageTitle(PageId p);
const char* pageSubtitle(PageId p);

// Left navigation: numbered, labelled entries, one per page.
class Sidebar : public juce::Component, public juce::SettableTooltipClient {
public:
    std::function<void(PageId)> onSelect;
    void setCurrent(PageId p) { if (p != current) { current = p; repaint(); } }
    PageId getCurrent() const { return current; }
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp(const juce::MouseEvent&) override;
    static constexpr int kItemH = 44;
    static constexpr int kTop = 10;

private:
    int itemAt(juce::Point<int> p) const;
    PageId current = PageId::Generator;
    int hover = -1;
};

// A page: heading (number, title, one-line purpose) above its content.
class Page : public juce::Component {
public:
    explicit Page(PageId i) : id(i) {}
    void paint(juce::Graphics&) override;
    // Area below the heading.
    juce::Rectangle<int> content() const { return getLocalBounds().reduced(18, 0).withTrimmedTop(62).withTrimmedBottom(14); }
    virtual void setPlayhead(nc::Tick) {}
    const PageId id;
};

// Creates the page component for `id`.
std::unique_ptr<Page> createPage(PageId id, NoteCommProcessor& proc);
