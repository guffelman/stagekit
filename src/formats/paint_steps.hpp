#pragma once

#include <array>

#include "formats/alpha_test.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

enum class Paint { None, Multiplies, Replaces, Cuts };

class PaintSteps {
public:
    explicit PaintSteps(Material& material) : material_(material) {}

    void keep(const AlphaTest& test, Paint alpha);
    void add(std::uint8_t channel, Paint color, Paint alpha);
    void addAbove(std::uint8_t limit, std::uint8_t channel, Paint color);
    void paintLastAlpha(std::uint8_t channel);

private:
    struct Test {
        bool isAbove = false;
        std::uint8_t limit = 0;
        std::uint8_t from = 0;
        std::uint8_t passed = 0;
        std::uint8_t to = 0;
        std::uint8_t added = 0;
    };

    [[nodiscard]] std::uint8_t constant(std::uint8_t value);
    [[nodiscard]] std::uint8_t plainSwap();
    [[nodiscard]] bool usesSwap(std::size_t table) const;
    [[nodiscard]] std::uint8_t spareColor() const;
    [[nodiscard]] bool usesConstant(std::uint8_t color) const;
    std::size_t addStage(std::uint8_t channel, const std::array<std::uint8_t, 4>& color,
                         const std::array<std::uint8_t, 4>& alpha, std::uint8_t alphaConstant);
    void compareAlpha(std::size_t stage);
    void keep(const AlphaRange& range, bool isMask);
    void addTest(const Test& test);

    Material& material_;
    std::uint8_t spare_ = 0;
    std::size_t spareUsed_ = 0;
};

}  // namespace stagekit
