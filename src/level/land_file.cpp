#include "stagekit/level/land_file.hpp"

#include <algorithm>
#include <format>
#include <memory>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::level {
namespace {

constexpr std::string_view kMagic = "LAND0001";
constexpr std::size_t kPointSize = sizeof(float) * (1 + kPaintNames.size());

}  // namespace

Land readLand(const std::filesystem::path& file) {
    const Bytes data = readFile(file);
    const Reader in(data);
    Land out;
    if (!in.hasMagic(kMagic) || in.size() != kMagic.size() + out.points().size() * kPointSize) {
        fail("{} is not land this version of stageforge can read", file.string());
    }
    std::size_t at = kMagic.size();
    const auto next = [&] {
        const auto value = in.at<float>(at);
        at += sizeof(float);
        return value;
    };
    for (LandPoint& point : out.points()) {
        point.height = next();
        std::ranges::generate(point.shares, next);
    }
    return out;
}

void writeLand(const std::filesystem::path& file, const Land& land) {
    Writer out;
    out.putText(kMagic);
    for (const LandPoint& point : land.points()) {
        out.put<float>(point.height);
        for (const float share : point.shares) {
            out.put<float>(share);
        }
    }
    replaceFile(file, out.take());
}

std::string freeLandFile(const Scene& scene, const std::vector<Object>& added) {
    for (int number = 1;; ++number) {
        const std::string name = std::format("models/land_{}{}", number, kLandExtension);
        const bool inScene = std::ranges::any_of(
            scene.objects(), [&](const auto& entry) { return entry.second.model == name; });
        if (!inScene && std::ranges::find(added, name, &Object::model) == added.end()) {
            return name;
        }
    }
}

}  // namespace stagekit::level
