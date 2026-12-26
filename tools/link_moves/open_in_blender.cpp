#include <array>
#include <filesystem>
#include <iostream>
#include <vector>

#include "stagekit/game/game_data.hpp"
#include "stagekit/import/blender.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace {

using namespace stagekit;

struct Gear {
    const char* archive;
    const char* model;
    const char* joint;
};

constexpr std::array<Gear, 4> kGear{{{"/res/Object/Kmdl.arc", "al_head.bmd", "head"},
                                     {"/res/Object/Kmdl.arc", "al_face.bmd", "head"},
                                     {"/res/Object/Alink.arc", "al_swm.bmd", "weaponL"},
                                     {"/res/Object/HyShd.arc", "al_sha.bmd", "weaponR"}}};

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: open_in_blender DISC FOLDER LINK.blend\n";
        return 2;
    }
    try {
        GameData game(argv[1]);
        Character link{game.model("/res/Object/Kmdl.arc", "al.bmd"), {}};
        for (const Gear& gear : kGear) {
            link.attachments.push_back(
                {game.model(gear.archive, gear.model), link.body.skeleton.find(gear.joint)});
        }
        std::vector<Clip> clips;
        for (const auto& entry : std::filesystem::directory_iterator(argv[2])) {
            if (entry.path().extension() == ".bck") {
                clips.push_back({entry.path().stem().string(),
                                 JointAnimation::read(readFile(entry.path()))});
            }
        }
        makeBlend(argv[3], link, clips);
        std::cout << clips.size() << " moves in " << argv[3] << '\n';
    } catch (const Error& problem) {
        std::cerr << "error: " << problem.what() << '\n';
        return 1;
    }
}
