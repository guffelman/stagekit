#pragma once

#include <array>
#include <vector>

#include "stagekit/formats/image.hpp"
#include "stagekit/stage/stage.hpp"

namespace stagekit::preview {

inline constexpr Color kSky{118, 150, 178, 255};

struct Camera {
    Vec3 eye;
    Vec3 target;
    float fovY = 60;

    [[nodiscard]] static Camera framing(const Bounds& bounds);
    [[nodiscard]] static Camera above(const Bounds& bounds);
    [[nodiscard]] static Camera behind(const Spawn& spawn);
};

class Renderer {
public:
    Renderer(int width, int height, const Camera& camera, const Color& behind = kSky);

    void draw(const Model& model);
    [[nodiscard]] const Image& image() const { return image_; }

private:
    struct ViewVertex {
        Vec3 view;
        Vec2 uv;
        Vec3 light;
        float alpha = 1;
    };
    enum class Blend { None, Alpha, Additive };
    struct Paint {
        const Image* texture;
        std::array<std::uint8_t, 2> wrap{};
        Blend blend = Blend::None;
    };

    [[nodiscard]] static Blend blendOf(const Material& material);
    [[nodiscard]] static Color blended(const Color& below, const Color& above, float alpha,
                                       Blend blend);

    [[nodiscard]] ViewVertex toView(const Vertex& vertex, bool lit, bool colored) const;
    void clip(const std::array<ViewVertex, 3>& corners, const Paint& paint);
    [[nodiscard]] Vec3 toScreen(const Vec3& view) const;
    [[nodiscard]] static ViewVertex interpolate(const std::array<ViewVertex, 3>& corners,
                                                const Vec3& weights);
    void fill(const std::array<ViewVertex, 3>& corners, const Paint& paint);
    void shade(int x, int y, float depth, const ViewVertex& point, const Paint& paint);

    Image image_;
    std::vector<float> depth_;
    Vec3 eye_, right_, up_, forward_;
    float focal_;
};

[[nodiscard]] Image render(const Model& model, int width, int height);
[[nodiscard]] Image renderCutout(const Model& model, int width, int height);
[[nodiscard]] Image render(const Room& room, int width, int height, const Camera& camera);

}  // namespace stagekit::preview
