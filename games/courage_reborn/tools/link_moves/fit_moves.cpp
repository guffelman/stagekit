#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <numbers>
#include <string>
#include <vector>

#include "courage/game/game_data.hpp"
#include "stagekit/import/motion.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace {

using namespace stagekit;

constexpr float kHalfTurn = 32768;
constexpr float kAngleTolerance = 60;
constexpr float kFollow = 0.85F;
constexpr float kSpread = 0.7F;
constexpr float kMostLift = 1.35F;
constexpr float kHang = 0.45F;
constexpr float kFullTurn = 2 * kHalfTurn;

using Spin = std::array<Vec3, 3>;

struct Panel {
    const char* upper;
    const char* lower;
    const char* thigh;
    const char* knee;
    float side;
};

constexpr std::array<Panel, 4> kPanels{{{"fskirtL1", "fskirtL2", "legL1", "legL2", 1},
                                        {"fskirtR1", "fskirtR2", "legR1", "legR2", 1},
                                        {"rskirtL1", "rskirtL2", "legL1", "legL2", -1},
                                        {"rskirtR1", "rskirtR2", "legR1", "legR2", -1}}};

Spin spinOf(const Matrix& matrix) {
    const Vec3 origin = matrix.point({});
    return {matrix.point({1, 0, 0}) - origin, matrix.point({0, 1, 0}) - origin,
            matrix.point({0, 0, 1}) - origin};
}

float along(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Vec3 apply(const Spin& spin, const Vec3& v) {
    return spin[0] * v.x + spin[1] * v.y + spin[2] * v.z;
}

Vec3 undo(const Spin& spin, const Vec3& v) {
    return {along(spin[0], v), along(spin[1], v), along(spin[2], v)};
}

Spin join(const Spin& a, const Spin& b) { return {apply(a, b[0]), apply(a, b[1]), apply(a, b[2])}; }

Spin inverse(const Spin& spin) {
    return {undo(spin, {1, 0, 0}), undo(spin, {0, 1, 0}), undo(spin, {0, 0, 1})};
}

Spin lifted(float pitch, float roll) {
    const float cp = std::cos(pitch);
    const float sp = std::sin(pitch);
    const float cr = std::cos(roll);
    const float sr = std::sin(roll);
    const Spin forward{Vec3{1, 0, 0}, Vec3{0, cp, sp}, Vec3{0, -sp, cp}};
    const Spin sideways{Vec3{cr, sr, 0}, Vec3{-sr, cr, 0}, Vec3{0, 0, 1}};
    return join(sideways, forward);
}

std::array<float, 3> anglesOf(const Spin& spin) {
    const float flat = std::hypot(spin[0].x, spin[0].y);
    const float scale = kHalfTurn / std::numbers::pi_v<float>;
    return {std::atan2(spin[1].z, spin[2].z) * scale, std::atan2(-spin[0].z, flat) * scale,
            std::atan2(spin[0].y, spin[0].x) * scale};
}

std::size_t jointOf(const Skeleton& skeleton, const char* name) {
    const auto found = skeleton.find(name);
    if (!found) {
        fail("Link has no joint named {}", name);
    }
    return *found;
}

class Skirt {
public:
    explicit Skirt(const Skeleton& skeleton)
        : skeleton_(skeleton), rest_(skeleton.jointMatrices(skeleton.rest())) {}

    void fit(JointAnimation& motion) const {
        std::vector<std::vector<Matrix>> frames;
        for (float frame = 0; frame <= motion.playback.frames; ++frame) {
            frames.push_back(skeleton_.jointMatrices(motion.pose(skeleton_, frame)));
        }
        for (const Panel& panel : kPanels) {
            fitPanel(panel, frames, motion);
        }
    }

private:
    struct Bend {
        float pitch = 0;
        float roll = 0;
    };

    [[nodiscard]] Bend bendOf(const Panel& panel, const std::vector<Matrix>& pose,
                              const Spin& waist) const {
        const std::size_t thigh = jointOf(skeleton_, panel.thigh);
        const std::size_t knee = jointOf(skeleton_, panel.knee);
        const Vec3 leg = undo(waist, pose[knee].point({}) - pose[thigh].point({}));
        const float pitch = std::atan2(-leg.z, std::max(-leg.y, 0.0F) + 0.01F);
        const float roll = std::atan2(leg.x, std::hypot(leg.y, leg.z));
        const float lift = std::clamp(-pitch * panel.side, 0.0F, kMostLift);
        return {-lift * panel.side * kFollow, roll * kSpread};
    }

    void fitPanel(const Panel& panel, const std::vector<std::vector<Matrix>>& frames,
                  JointAnimation& motion) const {
        const std::size_t upper = jointOf(skeleton_, panel.upper);
        const std::size_t lower = jointOf(skeleton_, panel.lower);
        const std::size_t parent = skeleton_.joints[upper].parent.value();
        const Spin restParent = spinOf(rest_[parent]);
        std::array<std::array<std::vector<float>, 3>, 2> samples;
        for (const auto& pose : frames) {
            const Spin waist = join(spinOf(pose[parent]), inverse(restParent));
            const Bend bend = bendOf(panel, pose, waist);
            const Spin turned = lifted(bend.pitch, bend.roll);
            const Spin top = join(turned, spinOf(rest_[upper]));
            const Spin bottom =
                join(lifted(-bend.pitch * kHang, 0), join(turned, spinOf(rest_[lower])));
            put(samples[0], join(inverse(restParent), top));
            put(samples[1], join(inverse(top), bottom));
        }
        store(samples[0], motion.joints[upper]);
        store(samples[1], motion.joints[lower]);
    }

    static void put(std::array<std::vector<float>, 3>& out, const Spin& local) {
        const std::array<float, 3> angles = anglesOf(local);
        for (std::size_t axis = 0; axis < out.size(); ++axis) {
            const float last = out[axis].empty() ? 0 : out[axis].back();
            out[axis].push_back(angles[axis] +
                                std::round((last - angles[axis]) / kFullTurn) * kFullTurn);
        }
    }

    static void store(const std::array<std::vector<float>, 3>& samples,
                      std::array<AxisTracks, 3>& out) {
        for (std::size_t axis = 0; axis < out.size(); ++axis) {
            out[axis].angle = Track::fit(samples[axis], kAngleTolerance);
        }
    }

    const Skeleton& skeleton_;
    std::vector<Matrix> rest_;
};

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: fit_moves DISC MOVES.glb FOLDER\n";
        return 2;
    }
    try {
        GameData game(argv[1]);
        const std::filesystem::path moves(argv[2]);
        const std::filesystem::path folder(argv[3]);
        const Skeleton skeleton = game.model("/res/Object/Kmdl.arc", "al.bmd").skeleton;
        const Skirt skirt(skeleton);
        for (const std::string& name : motionNames(moves)) {
            const std::string file = name + ".bck";
            const auto original =
                JointAnimation::read(game.archive("/res/Object/AlAnm.arc").get(file));
            JointAnimation motion = readMotion(moves, skeleton, original.playback.loops, name);
            skirt.fit(motion);
            writeFile(folder / file, motion.write());
        }
    } catch (const Error& problem) {
        std::cerr << "error: " << problem.what() << '\n';
        return 1;
    }
}
