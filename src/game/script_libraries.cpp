#include "game/script_libraries.hpp"

#include <array>

#include "stagekit/game/actor_list.hpp"
#include "utility/embedded.hpp"

namespace stagekit {

std::span<const ScriptLibrary> scriptLibraries() {
    static const std::array<ScriptLibrary, 22> libraries{{
        {kActorListModule, embedded::kActorList},
        {"stagekit_creature", embedded::kCreature},
        {"stagekit_creature_aim", embedded::kCreatureAim},
        {"stagekit_creature_ease", embedded::kCreatureEase},
        {"stagekit_creature_gait", embedded::kCreatureGait},
        {"stagekit_creature_legs", embedded::kCreatureLegs},
        {"stagekit_creature_pose", embedded::kCreaturePose},
        {"stagekit_creature_trail", embedded::kCreatureTrail},
        {"stagekit_grip", embedded::kGrip},
        {"stagekit_hurled", embedded::kHurled},
        {"stagekit_item_numbers", embedded::kItemNumbers},
        {"stagekit_life_bar", embedded::kLifeBar},
        {"stagekit_memory", embedded::kMemory},
        {"stagekit_meshes", embedded::kMeshes},
        {"stagekit_motion", embedded::kMotion},
        {"stagekit_particles", embedded::kParticles},
        {"stagekit_popup", embedded::kPopup},
        {"stagekit_questions", embedded::kQuestions},
        {"stagekit_shake", embedded::kShake},
        {"stagekit_sounds", embedded::kPlaySounds},
        {"stagekit_strands", embedded::kStrands},
        {"stagekit_test", embedded::kTest},
    }};
    return libraries;
}

}  // namespace stagekit
