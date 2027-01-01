#include "courage/level/creature_check.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <string_view>

namespace stagekit::level {
namespace {

constexpr std::size_t kHeavy = 150000;
constexpr float kLinkWidth = 35;
constexpr float kShortBy = 20;
constexpr float kBuried = 60;
constexpr std::array<std::string_view, 7> kLegs{"hips",    "thigh.L", "shin.L", "foot.L",
                                                "thigh.R", "shin.R",  "foot.R"};

class Checker {
public:
    Checker(const Creature& creature, const CreatureMoves& moves, float scale)
        : creature_(creature), moves_(moves), scale_(scale) {}

    std::vector<std::string> run() {
        checkMaterials();
        checkWeight();
        checkLegs();
        checkMotions();
        checkSwings();
        return std::move(problems_);
    }

private:
    void checkMaterials() {
        problems_ = creature_.notes;
        for (const Material& material : creature_.model.materials) {
            if (!material.moves.empty()) {
                problems_.push_back(std::format(
                    "{}: its picture moves in Blender, but pictures on creatures stay still",
                    material.name));
            }
        }
    }

    void checkWeight() {
        std::size_t triangles = 0;
        for (const Mesh& mesh : creature_.model.meshes) {
            triangles += mesh.farLevel == 0 ? mesh.vertices.size() / 3 : 0;
        }
        if (triangles > kHeavy) {
            problems_.push_back(
                std::format("Has {} triangles up close, which can slow the game down. Give it "
                            "simpler shapes for far away, or remove detail nobody sees",
                            triangles));
        }
    }

    void checkLegs() {
        if (!creature_.motions.contains("walk")) {
            return;
        }
        std::string missing;
        for (const std::string_view name : kLegs) {
            if (!creature_.model.skeleton.find(name)) {
                missing += std::format("{}{}", missing.empty() ? "" : ", ", name);
            }
        }
        if (!missing.empty()) {
            problems_.push_back(std::format(
                "Its feet can slide, because they are only held to the floor when the leg bones "
                "have the right names. Missing: {}",
                missing));
        }
    }

    [[nodiscard]] const std::vector<float>* motionOf(const CreatureMove& move) const {
        const auto found = creature_.motions.find(plainName(move.name));
        return found == creature_.motions.end() ? nullptr : &found->second;
    }

    void checkMotions() {
        for (const CreatureMove& move : moves_.moves) {
            if (motionOf(move) == nullptr) {
                problems_.push_back(std::format(
                    "Its move {0} has no animation. Make one called {0} in Blender", move.name));
            }
        }
    }

    void checkSwings() {
        for (const CreatureMove& move : moves_.moves) {
            if (const std::vector<float>* const motion = motionOf(move)) {
                checkBlade(move, followBlades(creature_, *motion, scale_));
            }
        }
    }

    void checkBlade(const CreatureMove& move, const std::vector<BladeFrame>& frames) {
        float farthest = 0;
        float lowest = 0;
        const auto last = static_cast<float>(frames.size() - 1);
        for (const Swing& swing : move.swings) {
            if (!swing.usesBlade || frames.front().points.empty()) {
                return;
            }
            const auto end = static_cast<std::size_t>(std::ceil(swing.to * last));
            for (auto frame = static_cast<std::size_t>(swing.from * last);
                 frame <= std::min(end, frames.size() - 1); ++frame) {
                farthest = std::max(farthest, frames[frame].reach);
                lowest = std::min(lowest, frames[frame].lowest);
            }
        }
        const float away = move.stands * moves_.reach;
        if (farthest + kLinkWidth + kShortBy < away) {
            problems_.push_back(
                std::format("Its move {} cannot reach: the blade gets {:.0f} away, but it swings "
                            "from {:.0f} away",
                            move.name, farthest, away));
        }
        if (lowest < -kBuried) {
            problems_.push_back(
                std::format("Its blade goes {:.0f} into the floor during {}", -lowest, move.name));
        }
    }

    const Creature& creature_;
    const CreatureMoves& moves_;
    float scale_;
    std::vector<std::string> problems_;
};

}  // namespace

std::vector<BladeFrame> followBlades(const Creature& creature, const std::vector<float>& motion,
                                     float scale) {
    const CreatureEdges edges = creature.edges();
    std::vector<BladeFrame> out(creature.framesOf(motion));
    for (std::size_t frame = 0; frame < out.size(); ++frame) {
        const std::vector<Matrix> joints = creature.jointsAt(motion, frame);
        BladeFrame& now = out[frame];
        now.lowest = edges.empty() ? 0 : std::numeric_limits<float>::max();
        for (const auto& [joint, edge] : edges) {
            for (const Vec3& point : edge) {
                const Vec3 at = joints[joint].point(point) * scale;
                now.points.push_back(at);
                now.reach = std::max(now.reach, std::hypot(at.x, at.z));
                now.lowest = std::min(now.lowest, at.y);
            }
        }
    }
    return out;
}

std::vector<std::string> creatureProblems(const Creature& creature, const CreatureMoves& moves,
                                          float scale) {
    return Checker(creature, moves, scale).run();
}

}  // namespace stagekit::level
