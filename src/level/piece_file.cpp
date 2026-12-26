#include "stagekit/level/piece_file.hpp"

#include "stagekit/formats/archive.hpp"

namespace stagekit::level {
namespace {

constexpr const char* kModel = "model.bmd";
constexpr const char* kSolid = "room.kcl";
constexpr const char* kSurfaces = "room.plc";

}  // namespace

Bytes writePiece(const PieceData& piece) {
    Archive out("piece");
    out.add("bmdp", kModel, piece.model.write());
    if (!piece.collision.triangles.empty()) {
        out.add("kcl", kSolid, piece.collision.writeKcl());
        out.add("plc", kSurfaces, piece.collision.surfaces.write(0));
    }
    return out.write();
}

PieceData readPiece(ByteView data) {
    const auto in = Archive::read(data);
    PieceData out{Model::read(in.get(kModel)), {}};
    if (const Bytes* solid = in.find(kSolid)) {
        out.collision = Collision::readKcl(*solid, in.get(kSurfaces));
    }
    return out;
}

}  // namespace stagekit::level
