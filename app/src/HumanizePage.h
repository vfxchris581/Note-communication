#pragma once
// Humanization page: six drummer profiles, the 0-100 % amount, and independent controls for
// timing, dynamics, each instrument and technique. Every change re-performs the existing notes
// at once, so the MIDI the playhead reaches next already uses it.
#include <juce_gui_extra/juce_gui_extra.h>

#include "AppState.h"

class HumanizePage : public juce::Component, private juce::ChangeListener {
public:
    explicit HumanizePage(AppState& s);
    ~HumanizePage() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void refresh();
    void edited();  // a control moved: profile → Custom unless it still matches, re-perform

    struct Knob {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
        double nc::HumanizeSettings::*field;
    };
    struct Group {
        juce::String title;
        std::vector<Knob*> knobs;
        std::vector<juce::ToggleButton*> toggles;
        juce::Rectangle<int> area;
    };
    class ProfileCard;
    class Preview;

    Knob& knob(const juce::String& name, double nc::HumanizeSettings::*field, const juce::String& tip);

    AppState& state;
    std::vector<std::unique_ptr<ProfileCard>> cards;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Group> groups;
    juce::Slider amount;
    juce::Label amountLabel, profileInfo;
    juce::ToggleButton ghostToggle{"Ghost notes"}, flamToggle{"Flams and grace notes"};
    juce::TextButton newTake{"New Humanize Take"}, resetBtn{"Reset to Profile"};
    std::unique_ptr<Preview> preview;
    juce::Rectangle<int> amountArea;
    nc::HumanizeProfile lastProfile = nc::HumanizeProfile::TightStudio;
    bool refreshing = false;
};
