#pragma once
// MIDI drum editor for the selected section: drum grid with per-instrument rows, mute/solo,
// velocity lane, multi-selection, move/add/delete, copy/paste, quantize, humanize, note length,
// grid resolution, zoom and scroll. Every edit is a single undoable step.
#include <juce_gui_extra/juce_gui_extra.h>

#include "AppState.h"

class DrumGrid : public juce::Component, private juce::ChangeListener, private juce::ScrollBar::Listener {
public:
    explicit DrumGrid(AppState& s);
    ~DrumGrid() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void setPlayhead(nc::Tick absoluteTick);
    std::function<void(int articulation, int velocity)> onAudition;  // preview a drum when a note is placed

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void scrollBarMoved(juce::ScrollBar*, double) override { repaint(); }

    juce::Rectangle<int> headerArea() const;
    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> velocityArea() const;
    float xForTick(nc::Tick t) const;
    nc::Tick tickForX(float x) const;
    int rowForY(float y) const;
    float yForRow(int row) const;
    int rowOf(nc::Articulation a) const;
    int noteAt(juce::Point<float> p) const;
    nc::Tick gridStep() const;
    nc::Tick snap(nc::Tick t) const;
    const nc::Section* section() const;
    nc::Tick sectionLength() const;
    void commit(const juce::String& name, std::vector<nc::Hit> hits, std::vector<size_t> newSelection);
    void updateScroll();
    void selectAll();
    void deleteSelection();
    void copySelection();
    void paste();
    void quantizeSelection();
    void swingSelection();
    void humanizeSelection();
    void velocityStep(int delta);
    void applyLength(int ticks);
    std::vector<size_t> effectiveSelection() const;

    AppState& state;
    std::vector<nc::Articulation> rows;
    std::vector<size_t> selection;
    std::vector<nc::Hit> clipboard;
    int shownSection = -1;
    size_t shownCount = 0;
    double pxPerTick = 0.06;
    juce::ScrollBar hscroll{false};
    nc::Tick playhead = -1;

    // Toolbar.
    juce::ComboBox gridBox, lengthBox;
    juce::Slider zoom, strength, swingAmount;
    juce::TextButton swingBtn{"Swing"};
    juce::TextButton quantizeBtn{"Quantize"}, humanizeBtn{"Humanize"}, velUp{"Vel +"}, velDown{"Vel -"},
        delBtn{"Delete"}, copyBtn{"Copy"}, pasteBtn{"Paste"}, allBtn{"Select All"}, undoBtn{"Undo"}, redoBtn{"Redo"};

    // Interaction state.
    enum class Drag { None, Move, Band, Velocity, NewNote };
    Drag drag = Drag::None;
    juce::Point<float> downPos;
    std::vector<nc::Hit> dragHits;      // working copy while dragging
    nc::Tick dragDelta = 0;
    int dragRowDelta = 0;
    juce::Rectangle<float> band;
};
