cmake_minimum_required(VERSION 3.25)
project(Stagekit VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)
set(STAGEKIT_CACHE "${PROJECT_SOURCE_DIR}/.cache" CACHE PATH "Folder for the game and unpacked discs")

include(cmake/deps/dependencies.cmake)
include(cmake/modules/embed.cmake)

file(GLOB_RECURSE _sources CONFIGURE_DEPENDS src/*.cpp)
list(FILTER _sources EXCLUDE REGEX "/src/(cli|play)/|/process_[a-z]+\\.cpp$")
add_library(stagekit STATIC
    ${_sources}
    src/utility/process_$<IF:$<BOOL:${WIN32}>,windows,posix>.cpp
)
add_library(stagekit::stagekit ALIAS stagekit)
embed_files(stagekit stagekit::embedded
    kActors          templates/actors.txt
    kAppleLanguages  cmake/modules/apple_languages.cmake
    kBlenderWorker   templates/blender/worker.py
    kExportCharacter templates/blender/export_character.py
    kExportMotion    templates/blender/export_motion.py
    kExportScene     templates/blender/export_scene.py
    kImportMotion    templates/blender/import_motion.py
    kLiveLink        templates/blender/live_link.py
    kMakeBlend       templates/blender/make_blend.py
    kManifestPatch   patches/augment_manifest.patch
    kModScript       templates/mod.luau
    kOptions         templates/options.json
    kPhotoScript     templates/photo.luau
    kPreludeScript   templates/prelude.luau
    kProbeScript     templates/probe.luau
    kStarterProject  templates/starter_project.toml
    kStarterRoom     templates/starter_room.gltf
)
target_include_directories(stagekit PUBLIC include PRIVATE src)
target_compile_features(stagekit PUBLIC cxx_std_20)
target_compile_definitions(stagekit PRIVATE STAGEKIT_DEFAULT_CACHE="${STAGEKIT_CACHE}")
target_link_libraries(stagekit PRIVATE
    Threads::Threads
    $<BUILD_INTERFACE:nlohmann_json::nlohmann_json>
    $<BUILD_INTERFACE:tomlplusplus::tomlplusplus>
    $<BUILD_INTERFACE:stagekit_stb>
    $<BUILD_INTERFACE:stagekit_miniaudio>
    siphon
)
target_compile_options(stagekit PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wconversion>
)

add_executable(stagekit_cli
    src/cli/disc_commands.cpp
    src/cli/main.cpp
    src/cli/options.cpp
    src/cli/project_commands.cpp
)
set_target_properties(stagekit_cli PROPERTIES OUTPUT_NAME stagekit)
target_include_directories(stagekit_cli PRIVATE src)
target_link_libraries(stagekit_cli PRIVATE stagekit::stagekit)
if(MSVC)
    target_sources(stagekit_cli PRIVATE cmake/packaging/utf8.manifest)
elseif(MINGW)
    enable_language(RC)
    target_sources(stagekit_cli PRIVATE cmake/packaging/utf8.rc)
endif()

if(APPLE)
    add_library(stagekit_play STATIC
        src/play/engine.cpp
        src/play/game_home.cpp
        src/play/ingame.cpp
        src/play/photo.cpp
        src/play/probe.cpp
        src/play/trips.cpp
        src/play/window_macos.cpp
    )
    target_include_directories(stagekit_play PUBLIC src PRIVATE "${PROJECT_BINARY_DIR}/embedded")
    target_link_libraries(stagekit_play
        PUBLIC stagekit::stagekit
        PRIVATE nlohmann_json::nlohmann_json "-framework ApplicationServices"
    )
    target_sources(stagekit_cli PRIVATE src/cli/game_commands.cpp)
    target_link_libraries(stagekit_cli PRIVATE stagekit_play)
endif()
