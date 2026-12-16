#pragma once
// Drum mapping editor: choose a library preset, edit any note, test articulations, save / import /
// export maps, transpose, and apply the map to playback and export.
#include <juce_gui_extra/juce_gui_extra.h>

#include "AppState.h"

class MappingEditor : public juce::Component, private juce::ListBoxModel {
public:
    MappingEditor(AppState& s, std::function<void(nc::Articulation, int)> audition);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    int getNumRows() override { return nc::kArticulationCount; }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow(int row, bool selected, juce::Component* existing) override;
    void loadInto(const nc::DrumMap& m);
    void refreshWarnings();

    class Row;
    AppState& state;
    std::function<void(nc::Articulation, int)> audition;
    nc::DrumMap working;
    std::vector<nc::DrumMap> presets;
    juce::ComboBox presetBox;
    juce::TextEditor search;
    juce::TextButton importDaw{"Import DAW Map..."};
    juce::TextEditor nameEditor;
    juce::Slider channel;
    juce::ListBox list;
    juce::TextButton apply{"Use This Map"}, saveBtn{"Save to My Maps"}, importBtn{"Import..."}, exportBtn{"Export..."},
        downBtn{"Octave -"}, upBtn{"Octave +"};
    juce::Label warnings, sourceLabel;
    std::unique_ptr<juce::FileChooser> chooser;
};
