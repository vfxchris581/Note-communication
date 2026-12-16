add_executable(notecomm_unit_tests
  main.cpp
  test_core.cpp
  test_mapping_midi.cpp
  test_project.cpp
  test_editing.cpp
  test_samplekit.cpp
  test_mapimport.cpp
  test_humanize.cpp
  test_drums.cpp
  test_genres.cpp
  test_patterns.cpp
)
target_link_libraries(notecomm_unit_tests PRIVATE notecomm_engine)
target_include_directories(notecomm_unit_tests PRIVATE ${CMAKE_SOURCE_DIR}/engine/src)

add_executable(notecomm_integration_tests
  main.cpp
  test_generation.cpp
  test_styles.cpp
)
target_link_libraries(notecomm_integration_tests PRIVATE notecomm_engine)
target_include_directories(notecomm_integration_tests PRIVATE ${CMAKE_SOURCE_DIR}/engine/src)

add_test(NAME unit COMMAND notecomm_unit_tests)
add_test(NAME integration COMMAND notecomm_integration_tests)

# End-to-end: the CLI writes MIDI files that it can read back and analyze.
if(TARGET notecomm-cli)
  add_test(NAME cli_song COMMAND notecomm-cli song --genre death --seed 11 -o ${CMAKE_CURRENT_BINARY_DIR}/cli_song.mid --project ${CMAKE_CURRENT_BINARY_DIR}/cli_song.mdm)
  add_test(NAME cli_regen COMMAND notecomm-cli regen --project ${CMAKE_CURRENT_BINARY_DIR}/cli_song.mdm --section 2 --op heavier -o ${CMAKE_CURRENT_BINARY_DIR}/cli_regen.mid)
  set_tests_properties(cli_regen PROPERTIES DEPENDS cli_song)
  add_test(NAME cli_fill COMMAND notecomm-cli fill --genre techdeath --fill technical --beats 4 --map ssd5 -o ${CMAKE_CURRENT_BINARY_DIR}/cli_fill.mid)
  add_test(NAME cli_map_validate COMMAND notecomm-cli map validate gm)
endif()
