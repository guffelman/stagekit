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
    kFlow            templates/flow.luau
    kFlowSeen        templates/flow_seen.luau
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
    kModCreatures    templates/mod_creatures.luau
    kConvertBlend    templates/blender/convert_blend.py
    kLiveWords       templates/live_words.luau
    kLooks           templates/looks.luau
    kMakeBlend       templates/blender/make_blend.py
    kManifestPatch   patches/augment_manifest.patch
    kMemory          templates/memory.luau
    kMenu            templates/menu.luau
    kMenuPage        templates/menu_page.js
    kFire            data/fire.txt
    kFlameVertex     templates/flame/vertex.hlsl
    kFlamePixel      templates/flame/pixel.hlsl
    kItems           data/items.json
    kItemDefine      features/itemkit/define.luau
    kItemKit         features/itemkit/itemkit.luau
    kItemMain        features/itemkit/main.luau
    kItemNumbers     templates/item_numbers.luau
    kItemRead        features/itemkit/read.luau
    kItemRun         features/itemkit/run.luau
    kItemStarter     features/itemkit/starter.luau
    kItemUse         templates/item_use.luau
    kItemUses        data/item_uses.json
    kItemScripts     templates/courage_reborn/items.luau
    kLampScripts     templates/courage_reborn/lamps.luau
    kMenuScripts     templates/courage_reborn/menu.luau
    kSoundScripts    templates/courage_reborn/sounds.luau
    kTellScripts     templates/courage_reborn/tell.luau
    kMissions        data/missions.json
    kMissionScripts  templates/courage_reborn/missions.luau
    kModActionNames  data/mod_actions.json
    kModActions      templates/mod_actions.luau
    kModCast         templates/mod_cast.luau
    kModEffects      templates/mod_effects.luau
    kModItems        templates/mod_items.luau
    kModItemUses     templates/mod_item_uses.luau
    kModSounds       templates/mod_sounds.luau
    kModLamps        templates/mod_lamps.luau
    kModProbes       templates/mod_probes.luau
    kModRooms        templates/mod_rooms.luau
    kModScreens      templates/mod_screens.luau
    kModMusic        templates/mod_music.luau
    kScreenShader    templates/courage_reborn/screen.hlsl
    kScreenBright    templates/screen/bright.hlsl
    kScreenCorners   templates/screen/corners.hlsl
    kScreenFinish    templates/screen/finish.hlsl
    kScreenGrade     templates/screen/grade.hlsl
    kScreenSoften    templates/screen/soften.hlsl
    kScreenSpread    templates/screen/spread.hlsl
    kModMenu         templates/mod_menu.luau
    kModMissions     templates/mod_missions.luau
    kOwnItems        data/own_items.json
    kModScript       templates/mod.luau
    kMotion          templates/motion.luau
    kModules         templates/courage_reborn/modules.luau
    kOptions         templates/options.json
    kParticles       templates/particles.luau
    kPhotoScript     templates/photo.luau
    kPixelShader     templates/courage_reborn/pixel.metal
    kPlayer          templates/player.luau
    kPopup           templates/popup.luau
    kPopupPage       templates/popup.js
    kQuestions       templates/questions.luau
    kQuestionScripts templates/courage_reborn/questions.luau
    kPlaySounds      templates/sounds.luau
    kStrands         templates/strands.luau
    kPlayerSpace     templates/player_space.luau
    kPreludeScript   templates/prelude.luau
    kProbeScript     templates/probe.luau
    kTest            templates/test.luau
    kTestRunner      templates/test_runner.luau
    kProfile         templates/profile.luau
    kEffects         data/effects.json
    kSceneryActors   data/scenery_actors.json
    kStageEffects    data/stage_effects.json
    kReadyPieces     data/ready_pieces.json
    kRecord          templates/record.luau
    kReport          templates/report.luau
    kRunEffect       templates/blender/run_effect.py
    kScriptMembers   data/script_members.json
    kScriptMethods   data/script_methods.json
    kScripts         templates/courage_reborn/scripts.luau
    kMoments         templates/courage_reborn/moments.luau
    kShapes          templates/shapes.luau
    kStageScript     templates/courage_reborn/stage.luau
    kStarterProject  templates/starter_project.toml
    kStarterRoom     templates/starter_room.gltf
    kTravel          templates/travel.luau
    kUseEat          templates/uses/eat.luau
    kUseGive         templates/uses/give.luau
    kUseHold         templates/uses/hold.luau
    kUseRide         templates/uses/ride.luau
    kUseSwing        templates/uses/swing.luau
    kUseThrow        templates/uses/throw.luau
    kVertexShader    templates/courage_reborn/vertex.metal
    kSurfaceKinds    data/surface_kinds.toml
    kSuite           templates/suite.luau
    kTalk            data/talk.json
    kTests           templates/tests.luau
    kWatch           templates/watch.luau
)
target_include_directories(stagekit PUBLIC include PRIVATE src)
target_compile_features(stagekit PUBLIC cxx_std_20)
target_compile_definitions(stagekit PRIVATE
    STAGEKIT_DEFAULT_CACHE="${STAGEKIT_CACHE}"
    STAGEKIT_DEFAULT_FEATURES="${PROJECT_SOURCE_DIR}/features")
target_link_libraries(stagekit PUBLIC $<BUILD_INTERFACE:nlohmann_json::nlohmann_json>)
target_link_libraries(stagekit PRIVATE
    Threads::Threads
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
        src/play/saved_photos.cpp
        src/play/probe.cpp
        src/play/test_suite.cpp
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
