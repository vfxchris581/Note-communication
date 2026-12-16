#pragma once
// Main window: top bar (project, undo, transport, MIDI out), the numbered page list on the left,
// the current page, and a status line with the MIDI output state.
#include <juce_audio_processors/juce_audio_processors.h>

#include "Pages.h"
#include "PluginProcessor.h"
#include "Theme.h"

class NoteCommEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener {
public:
    explicit NoteCommEditor(NoteCommProcessor& p);
    ~NoteCommEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    void showPage(PageId id);
    PageId currentPage() const { return sidebar.getCurrent(); }
    Page* page(PageId id);  // creates it if needed

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void showProjectMenu();

    // One look-and-feel shared by all open editors; it is the default while any editor exists
    // (so menus and dialogs match) and is released with the last editor.
    struct SharedLookAndFeel {
        theme::LookAndFeel lnf;
        juce::LookAndFeel* previous = &juce::LookAndFeel::getDefaultLookAndFeel();
        SharedLookAndFeel() { juce::LookAndFeel::setDefaultLookAndFeel(&lnf); }
        ~SharedLookAndFeel() { juce::LookAndFeel::setDefaultLookAndFeel(previous == &lnf ? nullptr : previous); }
    };
    juce::SharedResourcePointer<SharedLookAndFeel> sharedLnf;
    juce::Image background;
    NoteCommProcessor& proc;
    juce::TooltipWindow tooltips{this, 600};
    Sidebar sidebar;
    std::array<std::unique_ptr<Page>, kPageCount> pages;

    juce::TextButton projectBtn{"Project"}, playBtn{"Play"}, stopBtn{"Stop"}, undoBtn{"Undo"}, redoBtn{"Redo"};
    juce::ToggleButton loopBtn{"Loop section"}, hostBtn{"Follow DAW"}, midiBtn{"MIDI out"};
    juce::Label hostInfo;
    std::unique_ptr<juce::FileChooser> chooser;
    uint64_t lastSent = 0;
    float midiGlow = 0;
    juce::String statusText;
};
