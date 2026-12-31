#include "mod/script_libraries.hpp"

#include <array>

#include "courage/embedded.hpp"
#include "courage/mod/actor_list.hpp"

namespace stagekit {

std::span<const ScriptLibrary> scriptLibraries() {
    static const std::array<ScriptLibrary, 27> libraries{{
        {kActorListModule, courage::embedded::kActorList},
        {"stagekit_clock", courage::embedded::kClock},
        {"stagekit_creature", courage::embedded::kCreature},
        {"stagekit_creature_aim", courage::embedded::kCreatureAim},
        {"stagekit_creature_ease", courage::embedded::kCreatureEase},
        {"stagekit_creature_gait", courage::embedded::kCreatureGait},
        {"stagekit_creature_legs", courage::embedded::kCreatureLegs},
        {"stagekit_creature_pose", courage::embedded::kCreaturePose},
        {"stagekit_creature_trail", courage::embedded::kCreatureTrail},
        {"stagekit_fires", courage::embedded::kFires},
        {"stagekit_follow", courage::embedded::kFollow},
        {"stagekit_grip", courage::embedded::kGrip},
        {"stagekit_hurled", courage::embedded::kHurled},
        {"stagekit_item_numbers", courage::embedded::kItemNumbers},
        {"stagekit_item_wheel", courage::embedded::kItemWheel},
        {"stagekit_life_bar", courage::embedded::kLifeBar},
        {"stagekit_memory", courage::embedded::kMemory},
        {"stagekit_meshes", courage::embedded::kMeshes},
        {"stagekit_motion", courage::embedded::kMotion},
        {"stagekit_particles", courage::embedded::kParticles},
        {"stagekit_popup", courage::embedded::kPopup},
        {"stagekit_questions", courage::embedded::kQuestions},
        {"stagekit_rig", courage::embedded::kRig},
        {"stagekit_shake", courage::embedded::kShake},
        {"stagekit_sounds", courage::embedded::kPlaySounds},
        {"stagekit_strands", courage::embedded::kStrands},
        {"stagekit_test", courage::embedded::kTest},
    }};
    return libraries;
}

}  // namespace stagekit
