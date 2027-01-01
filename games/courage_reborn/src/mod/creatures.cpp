#include "courage/mod/creatures.hpp"

#include <format>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {
namespace {

constexpr std::uint32_t kNameDigits = 0xFFFFFFF;

std::string modelFile(const std::string& archive) {
    return std::format("res/Object/{}.arc", archive);
}

std::string posesFile(const std::string& archive) {
    return std::format("res/Object/{}.poses", archive);
}

}  // namespace

std::string creatureArchive(const std::filesystem::path& folder, std::string_view model) {
    const std::string file = std::format("{}/{}", folder.filename().string(), model);
    return std::format("C{:07x}", xxHash64(Bytes(file.begin(), file.end())) & kNameDigits);
}

std::map<std::string, Bytes> creatureFiles(const std::string& archive, const Creature& creature) {
    return {{modelFile(archive), creature.archive()}, {posesFile(archive), creature.poses()}};
}

bool hasCreature(const std::map<std::string, Bytes>& files, const std::string& archive) {
    return files.contains(modelFile(archive)) && files.contains(posesFile(archive));
}

std::string creatureVersion(const std::map<std::string, Bytes>& files, const std::string& archive) {
    if (!hasCreature(files, archive)) {
        fail("a creature is not built yet, open its stage and save it again");
    }
    return std::format("{:x}{:x}", xxHash64(files.at(modelFile(archive))),
                       xxHash64(files.at(posesFile(archive))));
}

}  // namespace stagekit
