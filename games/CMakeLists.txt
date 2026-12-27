add_subdirectory(courage_reborn)

add_library(stagekit_games STATIC src/built_in.cpp)
add_library(stagekit::games ALIAS stagekit_games)
target_include_directories(stagekit_games PUBLIC include)
target_link_libraries(stagekit_games PUBLIC stagekit::stagekit stagekit::courage)

add_library(stagekit_game_commands STATIC src/commands.cpp)
target_include_directories(stagekit_game_commands PUBLIC include)
target_link_libraries(stagekit_game_commands PUBLIC stagekit_options PRIVATE stagekit_courage_cli)
