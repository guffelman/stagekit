cmake_minimum_required(VERSION 3.25)
project(Stagekit VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(Threads REQUIRED)
set(STAGEKIT_CACHE "${PROJECT_SOURCE_DIR}/.cache" CACHE PATH "Folder for the game and unpacked discs")

include(cmake/deps/dependencies.cmake)
include(cmake/modules/embed.cmake)
include(cmake/modules/plugin.cmake)
include(cmake/modules/sdk_sum.cmake)
include(cmake/modules/utf8.cmake)

stagekit_check_sdk("${PROJECT_SOURCE_DIR}/include")

file(GLOB_RECURSE _sources CONFIGURE_DEPENDS src/*.cpp)
list(FILTER _sources EXCLUDE REGEX "/(process|library|window)_[a-z]+\\.cpp$")
set(_platform $<IF:$<BOOL:${WIN32}>,windows,posix>)
add_library(stagekit SHARED
    ${_sources}
    src/play/window_$<IF:$<BOOL:${APPLE}>,macos,none>.cpp
    src/plugin/library_${_platform}.cpp
    src/utility/process_${_platform}.cpp
)
add_library(stagekit::stagekit ALIAS stagekit)
set_target_properties(stagekit PROPERTIES
    WINDOWS_EXPORT_ALL_SYMBOLS ON
    LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>"
    RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>"
)
embed_files(stagekit stagekit::embedded utility/embedded.hpp
    kBakeColors      templates/blender/bake_colors.py
    kBlenderWorker   templates/blender/worker.py
    kConvertBlend    templates/blender/convert_blend.py
    kEffectCards     templates/blender/stagekit_effects/cards.py
    kEffectPaint     templates/blender/stagekit_effects/paint.py
    kEffectSolids    templates/blender/stagekit_effects/solids.py
    kExportCharacter templates/blender/export_character.py
    kExportCreature  templates/blender/export_creature.py
    kExportMotion    templates/blender/export_motion.py
    kExportScene     templates/blender/export_scene.py
    kFlowSeen        templates/flow_seen.luau
    kImportMotion    templates/blender/import_motion.py
    kLiveLink        templates/blender/live_link.py
    kLivePanel       templates/blender/live_panel.py
    kMakeAround      templates/blender/make_around.py
    kPackBlend       templates/blender/pack_blend.py
    kStandIn         templates/stand_in.luau
    kMakeBlend       templates/blender/make_blend.py
    kMovePictures    templates/blender/move_pictures.py
    kRunEffect       templates/blender/run_effect.py
)
target_include_directories(stagekit PUBLIC include PRIVATE src)
target_compile_features(stagekit PUBLIC cxx_std_20)
target_compile_definitions(stagekit PRIVATE
    STAGEKIT_DEFAULT_CACHE="${STAGEKIT_CACHE}")
target_link_libraries(stagekit PUBLIC $<BUILD_INTERFACE:nlohmann_json::nlohmann_json>)
target_link_libraries(stagekit PRIVATE
    Threads::Threads
    $<BUILD_INTERFACE:stagekit_stb>
    $<BUILD_INTERFACE:stagekit_miniaudio>
    $<BUILD_INTERFACE:Luau.Compiler>
    $<BUILD_INTERFACE:Luau.VM>
    siphon
    $<$<BOOL:${WIN32}>:ws2_32>
    ${CMAKE_DL_LIBS}
    "$<$<BOOL:${APPLE}>:-framework ApplicationServices>"
)
target_compile_options(stagekit PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wconversion>
)

add_subdirectory(games)
add_subdirectory(cli)
