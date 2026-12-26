#pragma once

#include "stagekit/formats/collision.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit::level {

inline constexpr const char* kPieceExtension = ".arc";

struct PieceData {
    Model model;
    Collision collision;
};

[[nodiscard]] Bytes writePiece(const PieceData& piece);
[[nodiscard]] PieceData readPiece(ByteView data);

}  // namespace stagekit::level
