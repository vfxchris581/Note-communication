#pragma once
// Application model: the song, the active drum map, undo history, mute/solo, files and presets.
#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <functional>
#include <set>

#include "notecomm/DrumMap.h"
#include "notecomm/PatternLibrary.h"
#include "notecomm/Project.h"
#include "notecomm/Song.h"

class AppState : public juce::ChangeBroadcaster {
public:
    AppState();

    nc::Song song;
    nc::DrumMap map;
    juce::File projectFile;
    bool dirty = false;
    int selectedSection = 0;
    std::array<bool, nc::kArticulationCount> muted{};
    std::array<bool, nc::kArticulationCount> soloed{};
    juce::UndoManager undo{0, 100};
    juce::ApplicationProperties properties;

    // Undoable song edits. `fn` mutates a copy of the song; the result is committed as one step.
    void perform(const juce::String& name, const std::function<void(nc::Song&)>& fn, int newSelection = -1);
    // Settings changes from the control panel (not part of the undo history).
    void settingsChanged();
    std::function<void()> onSettingsEdited;  // the plugin mirrors settings into automatable parameters

    void generateNewSong(double lengthSeconds);
    void regenerateAll();
    void regenerateSection(int index);
    void applyVariation(int index, nc::VariationOp op);
    void generateSingleGroove(nc::SectionType type, int bars);
    // Re-performs every section's existing notes with the current humanization settings and
    // updates playback at once. Notes, edits and arrangement stay; no undo step (live control).
    void rehumanizeLive();
    // Sets the MIDI output channel (1-16) of the current drum map.
    void setMidiChannel(int channel);

    void selectSection(int index);
    bool hasSection() const { return selectedSection >= 0 && selectedSection < static_cast<int>(song.sections.size()); }

    bool isAudible(nc::Articulation a) const;

    // Files.
    bool saveProject(const juce::File& f);
    bool loadProject(const juce::File& f);
    void newProject();
    juce::String lastError;

    // Drum maps and presets (stored in the user's application-data folder).
    juce::File dataDir() const;
    juce::File mapsDir() const;
    juce::File presetsDir() const;
    std::vector<nc::DrumMap> availableMaps() const;  // factory + user maps
    void setMap(const nc::DrumMap& m);
    bool saveUserMap(const nc::DrumMap& m);
    juce::StringArray presetNames() const;
    bool savePreset(const juce::String& name);
    bool loadPreset(const juce::String& name);
    bool deletePreset(const juce::String& name);

    // Pattern library: factory patterns (engine) + the user's patterns and favorites.
    juce::File patternsFile() const;                 // <data>/Patterns/user-patterns.json
    std::vector<nc::PatternInfo> userPatterns;
    std::set<std::string> favoritePatterns;
    std::vector<nc::PatternInfo> allPatterns() const;  // factory first, then the user's
    bool saveSectionAsPattern(int section, const juce::String& name, const juce::String& tags);
    bool deleteUserPattern(const std::string& id);
    void setFavorite(const std::string& id, bool on);
    // Adds the pattern after the selected section (or replaces it) and selects it. Undoable.
    void insertPattern(const nc::PatternInfo& p, bool replaceSelected);

    // Time conversion with the song's tempo map.
    double tickToSeconds(nc::Tick t) const;
    nc::Tick secondsToTick(double s) const;

private:
    void changed(bool markDirty = true);
};
