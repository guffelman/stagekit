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
    kActorClasses    templates/actor_classes.luau
    kActorList       templates/actor_list.luau
    kActorScript     templates/courage_reborn/actor.luau
    kActorSettings   data/actor_settings.json
    kActorTypes      data/actor_types.luau
    kActors          templates/actors.txt
    kAppleLanguages  cmake/modules/apple_languages.cmake
    kBakeColors      templates/blender/bake_colors.py
    kBlenderWorker   templates/blender/worker.py
    kCommand         templates/command.luau
    kConsole         templates/console.luau
    kEdits           templates/edits.luau
    kEffectCards     templates/blender/stagekit_effects/cards.py
    kEffectPaint     templates/blender/stagekit_effects/paint.py
    kEffectSolids    templates/blender/stagekit_effects/solids.py
    kExportCharacter templates/blender/export_character.py
    kExportCreature  templates/blender/export_creature.py
    kExportMotion    templates/blender/export_motion.py
    kExportScene     templates/blender/export_scene.py
    kFreeze          templates/freeze.luau
    kImportMotion    templates/blender/import_motion.py
    kLifeBar         templates/life_bar.luau
    kLinkPopup       templates/link_popup.js
    kLinkMotions     templates/link_motions.luau
    kLinkScript      templates/link.luau
    kLiveLink        templates/blender/live_link.py
    kLivePanel       templates/blender/live_panel.py
    kMakeAround      templates/blender/make_around.py
    kCreature        templates/creature.luau
    kCreatureAim     templates/creature_aim.luau
    kCreatureEase    templates/creature_ease.luau
    kCreatureGait    templates/creature_gait.luau
    kCreatureLegs    templates/creature_legs.luau
    kCreaturePose    templates/creature_pose.luau
    kCreatureTrail   templates/creature_trail.luau
    kGrip            templates/grip.luau
    kHurled          templates/hurled.luau
    kShake           templates/shake.luau
    kMeshes          templates/meshes.luau
    kConvertBlend    templates/blender/convert_blend.py
    kLooks           templates/looks.luau
    kMakeBlend       templates/blender/make_blend.py
    kManifestPatch   patches/augment_manifest.patch
    kMemory          templates/memory.luau
    kMenu            templates/menu.luau
    kFire            data/fire.txt
    kItems           data/items.json
    kItemUse         templates/item_use.luau
    kMissions        data/missions.json
    kModScript       templates/mod.luau
    kMotion          templates/motion.luau
    kModules         templates/courage_reborn/modules.luau
    kOptions         templates/options.json
    kParticles       templates/particles.luau
    kPhotoScript     templates/photo.luau
    kPixelShader     templates/courage_reborn/pixel.metal
    kPlayer          templates/player.luau
    kPlaySounds      templates/sounds.luau
    kStrands         templates/strands.luau
    kPlayerSpace     templates/player_space.luau
    kPreludeScript   templates/prelude.luau
    kProbeScript     templates/probe.luau
    kTest            templates/test.luau
    kEffects         data/effects.json
    kSceneryActors   data/scenery_actors.json
    kStageEffects    data/stage_effects.json
    kReadyPieces     data/ready_pieces.json
    kReport          templates/report.luau
    kRunEffect       templates/blender/run_effect.py
    kScriptMembers   data/script_members.json
    kScriptMethods   data/script_methods.json
    kScripts         templates/courage_reborn/scripts.luau
    kStageScript     templates/courage_reborn/stage.luau
    kStarterProject  templates/starter_project.toml
    kStarterRoom     templates/starter_room.gltf
    kTravel          templates/travel.luau
    kVertexShader    templates/courage_reborn/vertex.metal
    kSurfaceKinds    data/surface_kinds.toml
    kTalk            data/talk.json
    kWatch           templates/watch.luau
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
    $<BUILD_INTERFACE:Luau.Analysis>
    $<BUILD_INTERFACE:Luau.Compiler>
    $<BUILD_INTERFACE:Luau.VM>
    siphon
    $<$<BOOL:${WIN32}>:ws2_32>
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

foreach(_tool read_steps fit_moves open_in_blender)
    add_executable(stagekit_${_tool} EXCLUDE_FROM_ALL tools/link_moves/${_tool}.cpp)
    target_link_libraries(stagekit_${_tool} PRIVATE stagekit::stagekit)
endforeach()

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
