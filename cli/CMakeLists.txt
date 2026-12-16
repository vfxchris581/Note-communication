add_executable(notecomm-cli main.cpp)
target_link_libraries(notecomm-cli PRIVATE notecomm_engine)
set_target_properties(notecomm-cli PROPERTIES OUTPUT_NAME notecomm)
install(TARGETS notecomm-cli RUNTIME DESTINATION bin)
