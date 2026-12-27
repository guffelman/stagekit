add_library(stagekit_options STATIC options.cpp)
target_include_directories(stagekit_options PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(stagekit_options PUBLIC stagekit::stagekit)

add_executable(stagekit_cli main.cpp convert.cpp plugins.cpp)
set_target_properties(stagekit_cli PROPERTIES
    OUTPUT_NAME stagekit
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    BUILD_RPATH $<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>
)
target_link_libraries(stagekit_cli PRIVATE stagekit_game_commands stagekit::games)
stagekit_use_utf8(stagekit_cli)
