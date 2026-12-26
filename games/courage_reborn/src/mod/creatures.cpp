#include "courage/mod/creatures.hpp"

#include <format>

#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {
namespace {

constexpr std::uint32_t kNameDigits = 0xFFFFFFF;

}  // namespace

std::string creatureArchive(std::string_view file) {
    return std::format("C{:07x}", xxHash64(Bytes(file.begin(), file.end())) & kNameDigits);
}

std::map<std::string, Bytes> creatureFiles(const std::string& archive, const Creature& creature) {
    return {{std::format("res/Object/{}.arc", archive), creature.archive()},
            {std::format("res/Object/{}.poses", archive), creature.poses()}};
}

}  // namespace stagekit
