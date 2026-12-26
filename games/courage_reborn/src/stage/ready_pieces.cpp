#include "courage/stage/ready_pieces.hpp"

#include <map>
#include <nlohmann/json.hpp>

#include "courage/embedded.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using nlohmann::json;
using Pieces = std::map<std::string, std::vector<PieceActor>, std::less<>>;

Vec3 readPoint(const json& in, const std::string& key, float usual) {
    const auto held = in.value(key, std::array{usual, usual, usual});
    return {held[0], held[1], held[2]};
}

PieceActor readActor(const json& in) {
    return {in.at("name").get<std::string>(),
            in.value("list", "ACTR"),
            static_cast<std::uint32_t>(std::stoul(in.at("params").get<std::string>(), nullptr, 16)),
            readPoint(in, "position", 0),
            in.value("angle", std::array<std::int16_t, 3>{}),
            readPoint(in, "scale", 1)};
}

Pieces readPieces() {
    Pieces out;
    for (const json& piece : json::parse(courage::embedded::kReadyPieces)) {
        auto& actors = out[piece.at("name").get<std::string>()];
        for (const json& object : piece.at("objects")) {
            actors.push_back(readActor(object));
        }
    }
    return out;
}

}  // namespace

const std::vector<PieceActor>& readyPiece(std::string_view name) {
    static const Pieces kPieces = readPieces();
    const auto found = kPieces.find(name);
    if (found == kPieces.end()) {
        fail("there is no ready piece called {}", name);
    }
    return found->second;
}

}  // namespace stagekit
