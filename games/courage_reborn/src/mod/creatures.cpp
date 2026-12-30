#include "courage/mod/creatures.hpp"

#include <format>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {
namespace {

constexpr std::uint32_t kNameDigits = 0xFFFFFFF;

}  // namespace

std::string creatureArchive(const std::filesystem::path& folder, std::string_view model) {
    const std::string file = std::format("{}/{}", folder.filename().string(), model);
    return std::format("C{:07x}", xxHash64(Bytes(file.begin(), file.end())) & kNameDigits);
}

std::map<std::string, Bytes> creatureFiles(const std::string& archive, const Creature& creature) {
    return {{std::format("res/Object/{}.arc", archive), creature.archive()},
            {std::format("res/Object/{}.poses", archive), creature.poses()}};
}

std::string creatureVersion(const std::map<std::string, Bytes>& files, const std::string& archive) {
    const auto model = files.find(std::format("res/Object/{}.arc", archive));
    const auto poses = files.find(std::format("res/Object/{}.poses", archive));
    if (model == files.end() || poses == files.end()) {
        fail("a creature is not built yet, open its stage and save it again");
    }
    return std::format("{:x}{:x}", xxHash64(model->second), xxHash64(poses->second));
}

}  // namespace stagekit
