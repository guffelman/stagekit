#include "import/body.hpp"

#include <algorithm>
#include <cctype>
#include <span>
#include <string_view>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit::importer {
namespace {

enum class Side { None, Left, Right };

using Words = std::span<const std::string_view>;
using Path = std::vector<std::size_t>;

constexpr std::array<std::string_view, 10> kArmWords{
    "arm", "hand", "shoulder", "sholder", "shldr", "clavicle", "collar", "elbow", "wrist", "palm"};
constexpr std::array<std::string_view, 3> kHandWords{"hand", "wrist", "palm"};
constexpr std::array<std::string_view, 9> kLegWords{"leg",  "thigh", "shin",    "calf", "foot",
                                                    "knee", "ankle", "buttock", "hip"};
constexpr std::array<std::string_view, 2> kFootWords{"foot", "ankle"};
constexpr std::array<std::string_view, 2> kSkeletonWords{"armature", "armor"};
constexpr std::size_t kLimbSize = 3;

bool hasAny(const std::string& name, Words words) {
    return std::ranges::any_of(
        words, [&](std::string_view word) { return name.find(word) != std::string::npos; });
}

bool isUpper(char c) { return std::isupper(static_cast<unsigned char>(c)) != 0; }
bool isLower(char c) { return std::islower(static_cast<unsigned char>(c)) != 0; }

Side findSide(const std::string& name) {
    const std::string low = lower(name);
    if (low.find("left") != std::string::npos) {
        return Side::Left;
    }
    if (low.find("right") != std::string::npos) {
        return Side::Right;
    }
    for (std::size_t at = 0; at < name.size(); ++at) {
        const char before = at > 0 ? name[at - 1] : '_';
        const char after = at + 1 < name.size() ? name[at + 1] : '_';
        const bool starts = !std::isalpha(static_cast<unsigned char>(before)) ||
                            (isUpper(name[at]) && isLower(before));
        const bool ends = !isLower(after);
        if (starts && ends && (low[at] == 'l' || low[at] == 'r')) {
            return low[at] == 'l' ? Side::Left : Side::Right;
        }
    }
    return Side::None;
}

class Finder {
public:
    explicit Finder(const Rig& rig) : rig_(rig) {}

    [[nodiscard]] Limb limb(Side side, Words kind, Words ends, const char* what) const {
        Path longest;
        for (std::size_t node = 0; node < rig_.size(); ++node) {
            if (!belongs(node, side, kind)) {
                continue;
            }
            const Path path = chainTo(node, side, kind);
            const auto named = std::ranges::find_if(
                path, [&](std::size_t at) { return hasAny(lower(rig_[at].name), ends); });
            const auto last = static_cast<std::size_t>(named - path.begin());
            if (named != path.end() && last + 1 >= kLimbSize) {
                return makeLimb(path, last);
            }
            if (path.size() >= kLimbSize && path.size() > longest.size()) {
                longest = path;
            }
        }
        if (longest.empty()) {
            fail("no {} {} was found", side == Side::Left ? "left" : "right", what);
        }
        return makeLimb(longest, kLimbSize - 1);
    }

    [[nodiscard]] std::size_t commonAncestor(std::size_t a, std::size_t b) const {
        const Path left = ancestry(a);
        const Path right = ancestry(b);
        const auto fork = std::ranges::mismatch(left, right).in1;
        if (fork == left.begin()) {
            fail("the skeleton is in more than one piece");
        }
        return *(fork - 1);
    }

    [[nodiscard]] Path pathBetween(std::size_t top, std::size_t node) const {
        const Path all = ancestry(node);
        const auto start = std::ranges::find(all, top);
        return start != all.end() ? Path(start + 1, all.end()) : Path{};
    }

    [[nodiscard]] std::optional<std::size_t> findNamed(std::string_view word,
                                                       std::size_t top) const {
        std::optional<std::size_t> out;
        std::size_t nearest = 0;
        for (std::size_t node = 0; node < rig_.size(); ++node) {
            const std::size_t depth = pathBetween(top, node).size();
            if (depth > 0 && rig_[node].usable && (!out || depth < nearest) &&
                lower(rig_[node].name).find(word) != std::string::npos) {
                out = node;
                nearest = depth;
            }
        }
        return out;
    }

private:
    [[nodiscard]] static Limb makeLimb(const Path& path, std::size_t end) {
        Limb out{std::nullopt, path[end - 2], path[end - 1], path[end]};
        if (end >= kLimbSize) {
            out.root = path[end - kLimbSize];
        }
        return out;
    }

    [[nodiscard]] bool belongs(std::size_t node, Side side, Words kind) const {
        const std::string name = lower(rig_[node].name);
        return rig_[node].usable && !hasAny(name, kSkeletonWords) && hasAny(name, kind) &&
               findSide(rig_[node].name) == side;
    }

    [[nodiscard]] Path chainTo(std::size_t node, Side side, Words kind) const {
        Path out;
        for (std::optional at = node; at && belongs(*at, side, kind); at = rig_[*at].parent) {
            out.push_back(*at);
        }
        std::ranges::reverse(out);
        return out;
    }

    [[nodiscard]] Path ancestry(std::size_t node) const {
        Path out;
        for (std::optional at = node; at; at = rig_[*at].parent) {
            out.push_back(*at);
        }
        std::ranges::reverse(out);
        return out;
    }

    const Rig& rig_;
};

}  // namespace

Body Body::find(const Rig& rig) {
    const Finder finder(rig);
    Body out;
    out.arms = {finder.limb(Side::Left, kArmWords, kHandWords, "arm"),
                finder.limb(Side::Right, kArmWords, kHandWords, "arm")};
    out.legs = {finder.limb(Side::Left, kLegWords, kFootWords, "leg"),
                finder.limb(Side::Right, kLegWords, kFootWords, "leg")};
    const auto top = [](const Limb& limb) { return limb.root.value_or(limb.upper); };
    out.pelvis = finder.commonAncestor(top(out.legs[0]), top(out.legs[1]));
    const std::size_t chest = finder.commonAncestor(top(out.arms[0]), top(out.arms[1]));
    out.hips = finder.commonAncestor(out.pelvis, chest);
    out.spine = finder.pathBetween(out.hips, chest);
    out.neck = finder.findNamed("neck", chest);
    out.head = finder.findNamed("head", out.neck.value_or(chest));
    if (!out.head && out.neck) {
        out.head = finder.findNamed("neck", *out.neck);
    }
    return out;
}

}  // namespace stagekit::importer
