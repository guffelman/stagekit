add_subdirectory(courage_reborn)

add_library(stagekit_games STATIC src/built_in.cpp)
add_library(stagekit::games ALIAS stagekit_games)
target_include_directories(stagekit_games PUBLIC include)
target_link_libraries(stagekit_games PUBLIC stagekit::stagekit stagekit::courage)
