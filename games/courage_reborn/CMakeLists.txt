file(GLOB_RECURSE _sources CONFIGURE_DEPENDS src/*.cpp)
list(FILTER _sources EXCLUDE REGEX "/src/(cli|play)/|/home_[a-z]+\\.cpp$")
set(STAGEKIT_FEATURES "${CMAKE_CURRENT_SOURCE_DIR}/features" CACHE PATH
    "Features to use when the program has none beside it")
add_library(stagekit_courage SHARED
    ${_sources}
    src/port/home_$<IF:$<BOOL:${WIN32}>,windows,posix>.cpp
)
add_library(stagekit::courage ALIAS stagekit_courage)
stagekit_bundle_plugin(stagekit_courage courage-reborn)
embed_files(stagekit_courage stagekit::courage::embedded courage/embedded.hpp
    kActorClasses    templates/actor_classes.luau
    kActorList       templates/actor_list.luau
    kActors          templates/actors.txt
    kActorScript     templates/parts/actor.luau
    kActorSettings   data/actor_settings.json
    kActorTypes      data/actor_types.luau
    kAppleLanguages  cmake/apple_languages.cmake
    kClock           templates/clock.luau
    kCommand         templates/command.luau
    kConsole         templates/console.luau
    kCreature        templates/creature.luau
    kCreatureAim     templates/creature_aim.luau
    kCreatureEase    templates/creature_ease.luau
    kCreatureGait    templates/creature_gait.luau
    kCreatureLegs    templates/creature_legs.luau
    kCreaturePose    templates/creature_pose.luau
    kCreatureTrail   templates/creature_trail.luau
    kDoing           templates/doing.luau
    kEdits           templates/edits.luau
    kEffects         data/effects.json
    kFire            templates/flame/fire.txt
    kFires           templates/fires.luau
    kFirstTest       templates/parts/first_test.luau
    kFlamePixel      templates/flame/pixel.hlsl
    kFlameVertex     templates/flame/vertex.hlsl
    kFlow            templates/flow.luau
    kFollow          templates/follow.luau
    kFreeze          templates/freeze.luau
    kGrip            templates/grip.luau
    kHurled          templates/hurled.luau
    kItemDefine      features/itemkit/define.luau
    kItemKit         features/itemkit/itemkit.luau
    kItemMain        features/itemkit/main.luau
    kItemNumbers     templates/item_numbers.luau
    kItemRead        features/itemkit/read.luau
    kItemRun         features/itemkit/run.luau
    kItems           data/items.json
    kItemScripts     templates/parts/items.luau
    kItemStarter     features/itemkit/starter.luau
    kItemUse         templates/item_use.luau
    kItemUses        data/item_uses.json
    kItemWheel       templates/item_wheel.luau
    kLampScripts     templates/parts/lamps.luau
    kLifeBar         templates/life_bar.luau
    kLinkMotions     templates/link_motions.luau
    kLinkPopup       templates/link_popup.js
    kLinkScript      templates/link.luau
    kLiveWords       templates/live_words.luau
    kLooks           templates/looks.luau
    kManifestPatch   patches/augment_manifest.patch
    kMemory          templates/memory.luau
    kMenu            templates/menu.luau
    kMenuPage        templates/menu_page.js
    kMenuScripts     templates/parts/menu.luau
    kMeshes          templates/meshes.luau
    kMissions        data/missions.json
    kMissionScripts  templates/parts/missions.luau
    kModActionNames  data/mod_actions.json
    kModActions      templates/mod_actions.luau
    kModCast         templates/mod_cast.luau
    kModCreatures    templates/mod_creatures.luau
    kModEffects      templates/mod_effects.luau
    kModItems        templates/mod_items.luau
    kModItemUses     templates/mod_item_uses.luau
    kModLamps        templates/mod_lamps.luau
    kModMenu         templates/mod_menu.luau
    kModMissions     templates/mod_missions.luau
    kModMusic        templates/mod_music.luau
    kModProbes       templates/mod_probes.luau
    kModRooms        templates/mod_rooms.luau
    kModScreens      templates/mod_screens.luau
    kModScript       templates/mod.luau
    kModSounds       templates/mod_sounds.luau
    kModules         templates/parts/modules.luau
    kMoments         templates/parts/moments.luau
    kMotion          templates/motion.luau
    kNames           data/names.json
    kOptions         templates/options.json
    kOwnItems        data/own_items.json
    kParticles       templates/particles.luau
    kPhotoScript     templates/photo.luau
    kPixelHlsl       templates/parts/pixel.hlsl
    kPixelMetal      templates/parts/pixel.metal
    kPlayer          templates/player.luau
    kPlayerSpace     templates/player_space.luau
    kPlaySounds      templates/sounds.luau
    kPopup           templates/popup.luau
    kPopupPage       templates/popup.js
    kPreludeScript   templates/prelude.luau
    kProbeScript     templates/probe.luau
    kProfile         templates/profile.luau
    kQuestions       templates/questions.luau
    kQuestionScripts templates/parts/questions.luau
    kReadMoves       templates/read_moves.luau
    kReadSounds      templates/read_sounds.luau
    kReadyPieces     data/ready_pieces.json
    kRecord          templates/record.luau
    kReport          templates/report.luau
    kRig             templates/rig.luau
    kSceneryActors   data/scenery_actors.json
    kScreenBright    templates/screen/bright.hlsl
    kScreenCorners   templates/screen/corners.hlsl
    kScreenFinish    templates/screen/finish.hlsl
    kScreenGrade     templates/screen/grade.hlsl
    kScreenShader    templates/parts/screen.hlsl
    kScreenSoften    templates/screen/soften.hlsl
    kScreenSpread    templates/screen/spread.hlsl
    kScriptMembers   data/script_members.json
    kScriptMethods   data/script_methods.json
    kScripts         templates/parts/scripts.luau
    kShake           templates/shake.luau
    kShapes          templates/shapes.luau
    kSharedTextures  templates/shared_textures.luau
    kSoundScripts    templates/parts/sounds.luau
    kStageEffects    data/stage_effects.json
    kStageScript     templates/parts/stage.luau
    kStarterProject  templates/starter_project.toml
    kStarterRoom     templates/starter_room.gltf
    kStrands         templates/strands.luau
    kSuite           templates/suite.luau
    kSurfaceKinds    data/surface_kinds.toml
    kTalk            data/talk.json
    kTellScripts     templates/parts/tell.luau
    kTest            templates/test.luau
    kTestRunner      templates/test_runner.luau
    kTests           templates/tests.luau
    kTravel          templates/travel.luau
    kUseEat          templates/uses/eat.luau
    kUseGive         templates/uses/give.luau
    kUseHold         templates/uses/hold.luau
    kUseRide         templates/uses/ride.luau
    kUseSwing        templates/uses/swing.luau
    kUseThrow        templates/uses/throw.luau
    kVertexHlsl      templates/parts/vertex.hlsl
    kVertexMetal     templates/parts/vertex.metal
    kWatch           templates/watch.luau
)
target_include_directories(stagekit_courage PUBLIC include PRIVATE src)
target_compile_definitions(stagekit_courage PRIVATE
    STAGEKIT_DEFAULT_FEATURES="${STAGEKIT_FEATURES}")
target_link_libraries(stagekit_courage
    PUBLIC stagekit::stagekit
    PRIVATE
        Threads::Threads
        $<BUILD_INTERFACE:tomlplusplus::tomlplusplus>
        $<BUILD_INTERFACE:Luau.Analysis>
)
target_compile_options(stagekit_courage PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wconversion>
)

add_library(stagekit_courage_cli STATIC src/cli/disc_commands.cpp src/cli/project_commands.cpp)
target_include_directories(stagekit_courage_cli PUBLIC src)
target_link_libraries(stagekit_courage_cli PUBLIC stagekit_options PRIVATE stagekit::courage)

foreach(_tool read_steps fit_moves open_in_blender)
    add_executable(stagekit_${_tool} EXCLUDE_FROM_ALL tools/link_moves/${_tool}.cpp)
    target_link_libraries(stagekit_${_tool} PRIVATE stagekit::courage)
endforeach()

if(APPLE)
    file(GLOB _play CONFIGURE_DEPENDS src/play/*.cpp)
    add_library(stagekit_play STATIC ${_play})
    target_include_directories(stagekit_play PUBLIC src PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/embedded")
    target_link_libraries(stagekit_play
        PUBLIC stagekit::courage
        PRIVATE nlohmann_json::nlohmann_json "-framework ApplicationServices"
    )
    target_sources(stagekit_courage_cli PRIVATE src/cli/game_commands.cpp)
    target_link_libraries(stagekit_courage_cli PRIVATE stagekit_play)
endif()
