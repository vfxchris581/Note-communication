# Note Communication: the VST3 MIDI drum generator plug-in and the standalone application.
# Both are built from the same processor and editor. Enable with -DNOTECOMM_BUILD_APP=ON.
include(FetchContent)

set(NOTECOMM_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (leave empty to download JUCE 8.0.4)")
if(NOTECOMM_JUCE_DIR)
  add_subdirectory(${NOTECOMM_JUCE_DIR} ${CMAKE_BINARY_DIR}/juce)
else()
  FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

set(NOTECOMM_FORMATS VST3 Standalone CACHE STRING "Formats to build")

juce_add_plugin(NoteCommunication
  PRODUCT_NAME "Note Communication"
  COMPANY_NAME "vfxchris581"
  COMPANY_WEBSITE "https://github.com/vfxchris581/Note-communication"
  BUNDLE_ID "com.vfxchris581.notecommunication"
  PLUGIN_MANUFACTURER_CODE Vfxc
  PLUGIN_CODE Ncmd
  VERSION ${PROJECT_VERSION}
  FORMATS ${NOTECOMM_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE
  ICON_BIG resources/icon.png
  VST3_CATEGORIES Instrument Drum Generator
  MICROPHONE_PERMISSION_ENABLED FALSE)

set(NOTECOMM_UI_SOURCES
  src/PluginProcessor.cpp
  src/PluginEditor.cpp
  src/AppState.cpp
  src/Theme.cpp
  src/ControlPanel.cpp
  src/Timeline.cpp
  src/SectionInspector.cpp
  src/DrumGrid.cpp
  src/MappingEditor.cpp
  src/ExportBar.cpp
  src/DrumSynth.cpp
  src/KitPlayer.cpp
  src/KitEditor.cpp
  src/Playback.cpp
  src/DrumMixer.cpp
  src/MixerView.cpp
  src/Pages.cpp
  src/HumanizePage.cpp
  src/MidiMonitor.cpp)
target_sources(NoteCommunication PRIVATE ${NOTECOMM_UI_SOURCES})

target_compile_definitions(NoteCommunication PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_FLAC=1
  JUCE_USE_OGGVORBIS=0
  JUCE_MODAL_LOOPS_PERMITTED=1
  NOTECOMM_VERSION="${PROJECT_VERSION}")

juce_add_binary_data(NoteCommArt NAMESPACE NoteCommArt HEADER_NAME BinaryData.h SOURCES resources/background.jpg)
set_target_properties(NoteCommArt PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(NoteCommunication
  PRIVATE
    NoteCommArt
    notecomm_engine
    juce::juce_audio_utils
    juce::juce_gui_extra
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Headless plug-in tests: the same processor and editor classes as the VST3 and standalone.
if(NOTECOMM_BUILD_TESTS)
  add_executable(NoteCommPluginTests)
  target_sources(NoteCommPluginTests PRIVATE tests/PluginTests.cpp)
  target_compile_definitions(NoteCommPluginTests PRIVATE $<TARGET_PROPERTY:NoteCommunication,INTERFACE_COMPILE_DEFINITIONS>
                             JUCE_MODAL_LOOPS_PERMITTED=1)
  target_include_directories(NoteCommPluginTests PRIVATE $<TARGET_PROPERTY:NoteCommunication,INCLUDE_DIRECTORIES>)
  target_link_libraries(NoteCommPluginTests PRIVATE NoteCommunication notecomm_engine juce::juce_recommended_config_flags)
  add_test(NAME plugin COMMAND NoteCommPluginTests --screenshots ${CMAKE_BINARY_DIR}/screenshots)
endif()
