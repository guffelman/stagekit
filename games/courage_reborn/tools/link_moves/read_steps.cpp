#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "courage/game/game_data.hpp"
#include "stagekit/formats/animation.hpp"
#include "stagekit/utility/error.hpp"

namespace {

using namespace stagekit;

std::size_t jointOf(const Skeleton& skeleton, const char* name) {
    const auto found = skeleton.find(name);
    if (!found) {
        fail("Link has no joint named {}", name);
    }
    return *found;
}

void write(std::ostream& out, const Vec3& at) { out << ' ' << at.x << ' ' << at.y << ' ' << at.z; }

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "usage: read_steps DISC STEPS.txt CLIP...\n";
        return 2;
    }
    try {
        GameData game(argv[1]);
        const Skeleton skeleton = game.model("/res/Object/Kmdl.arc", "al.bmd").skeleton;
        const std::size_t left = jointOf(skeleton, "footL");
        const std::size_t right = jointOf(skeleton, "footR");
        std::ofstream out(argv[2]);
        for (int at = 3; at < argc; ++at) {
            const std::string name = argv[at];
            const auto clip =
                JointAnimation::read(game.archive("/res/Object/AlAnm.arc").get(name + ".bck"));
            out << name;
            for (float frame = 0; frame <= clip.playback.frames; ++frame) {
                const auto pose = skeleton.jointMatrices(clip.pose(skeleton, frame));
                write(out, pose[left].point({}));
                write(out, pose[right].point({}));
            }
            out << '\n';
        }
    } catch (const Error& problem) {
        std::cerr << "error: " << problem.what() << '\n';
        return 1;
    }
}
