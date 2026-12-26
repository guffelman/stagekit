#include "courage/stage/baked_light.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "stage/light_filter.hpp"
#include "stage/light_tracer.hpp"
#include "stage/lightmap.hpp"
#include "stage/lit_material.hpp"
#include "stagekit/formats/texture_encoder.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/parallel.hpp"

namespace stagekit {
namespace {

constexpr float kBrightest = 212;
constexpr float kKnee = 0.6F;
constexpr float kShadeShare = 0.7F;
constexpr int kCacheShare = 2;
constexpr int kThin = 6;
constexpr int kBurialRays = 12;
constexpr float kProbeSpacing = 240;
constexpr std::size_t kMostColumns = 5000;
constexpr float kProbeHeight = 95;
constexpr float kBelowFloor = 150;
constexpr int kMostFloors = 6;

float rolledOff(float value) {
    const float start = kBrightest * kKnee;
    const float room = kBrightest - start;
    return value <= start ? value : start + room * (1 - std::exp((start - value) / room));
}

Color shown(const Vec3& light, const Vec3& paint, const LiveLight& live, float lift) {
    const float share = 1 / live.ambient;
    std::array<float, 3> values{light.x * paint.x * share, light.y * paint.y * share,
                                light.z * paint.z * share};
    const float most = std::max(std::ranges::max(values) * 255, 0.001F);
    const float scale = (live.followsDay ? std::min(most, 255.0F) : rolledOff(most)) / most * 255;
    Color out{0, 0, 0, 0xFF};
    std::ranges::transform(values, out.begin(), [&](float value) {
        return static_cast<std::uint8_t>(std::clamp(value * scale + lift, 0.0F, 255.0F));
    });
    return out;
}

Vec3 paintOf(const Color& color) { return toVec({color[0], color[1], color[2]}); }

float dither(int x, int y) {
    const float turn = 0.06711056F * static_cast<float>(x) + 0.00583715F * static_cast<float>(y);
    const float out = 52.9829189F * (turn - std::floor(turn));
    return out - std::floor(out);
}

std::vector<LightPatch> patchesOf(const Room& room) {
    std::vector<LightPatch> out;
    for (const ModelBatch& batch : room.models()) {
        const Model& model = batch.model();
        std::vector<std::optional<Vec3>> colors(model.materials.size());
        for (const Mesh& mesh : model.meshes) {
            const Material& material = model.materials.at(mesh.material);
            if (!isSolid(material)) {
                continue;
            }
            std::optional<Vec3>& color = colors[mesh.material];
            if (!color) {
                color = middleColor(model, material);
            }
            for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
                const Vertex* const corner = &mesh.vertices[at];
                const Vec3 paint = paintOf(corner->colors[0]);
                out.push_back({{corner[0].position, corner[1].position, corner[2].position},
                               {normalized(corner[0].normal), normalized(corner[1].normal),
                                normalized(corner[2].normal)},
                               {color->x * paint.x, color->y * paint.y, color->z * paint.z}});
            }
        }
    }
    return out;
}

std::vector<Lamp> steadyLamps(const Room& room) {
    std::vector<Lamp> out;
    std::ranges::copy_if(room.lamps(), std::back_inserter(out),
                         [](const Lamp& lamp) { return lamp.onSwitch == kNoSwitch; });
    return out;
}

class ModelBaker {
public:
    ModelBaker(const LightTracer& tracer, const BakeQuality& quality, const LiveLight& live)
        : tracer_(tracer), quality_(quality), live_(live) {}

    void bake(Model& model) const {
        const std::optional<LightSheet> sheet = laidOut(flatParts(model), quality_.texel);
        std::vector<std::vector<bool>> isFlat;
        for (const Mesh& mesh : model.meshes) {
            isFlat.emplace_back(mesh.vertices.size());
        }
        if (sheet) {
            useSheet(model, *sheet, isFlat);
        }
        lightVertices(model, isFlat);
        for (Material& material : model.materials) {
            if (isLit(material)) {
                colorFromVertices(material);
            }
        }
    }

private:
    static std::vector<FlatPart> flatParts(const Model& model) {
        std::vector<FlatPart> out;
        for (std::size_t index = 0; index < model.meshes.size(); ++index) {
            const Mesh& mesh = model.meshes[index];
            if (takesLightmap(model.materials.at(mesh.material)) && !mesh.hasUvs[1]) {
                std::ranges::move(findFlatParts(mesh, index), std::back_inserter(out));
            }
        }
        return out;
    }

    void useSheet(Model& model, const LightSheet& sheet,
                  std::vector<std::vector<bool>>& isFlat) const {
        model.textures.push_back(encodeTexture(
            "baked light", draw(model, sheet),
            {.wrapS = Wrap::Clamp, .wrapT = Wrap::Clamp, .format = TextureFormat::RGBA8}));
        std::vector<bool> isMapped(model.materials.size());
        for (const FlatPart& part : sheet.parts) {
            Mesh& mesh = model.meshes[part.mesh];
            isMapped[mesh.material] = true;
            for (const std::size_t first : part.triangles) {
                for (std::size_t corner = first; corner < first + 3; ++corner) {
                    Vertex& vertex = mesh.vertices[corner];
                    vertex.uvs[1] = sheet.uv(part, vertex.position);
                    vertex.colors[0] = {0xFF, 0xFF, 0xFF, vertex.colors[0][3]};
                    isFlat[part.mesh][corner] = true;
                }
            }
        }
        const Vec2 blank{1 / static_cast<float>(sheet.width), 1 / static_cast<float>(sheet.height)};
        for (std::size_t index = 0; index < model.meshes.size(); ++index) {
            Mesh& mesh = model.meshes[index];
            if (!isMapped[mesh.material]) {
                continue;
            }
            mesh.hasUvs[1] = true;
            for (std::size_t corner = 0; corner < mesh.vertices.size(); ++corner) {
                if (!isFlat[index][corner]) {
                    mesh.vertices[corner].uvs[1] = blank;
                }
            }
        }
        for (std::size_t index = 0; index < model.materials.size(); ++index) {
            if (isMapped[index]) {
                addLightmap(model.materials[index], model.textures.size() - 1);
            }
        }
    }

    [[nodiscard]] Image draw(const Model& model, const LightSheet& sheet) const {
        Image out(sheet.width, sheet.height);
        for (int at = 0; at < kBlankCorner * kBlankCorner; ++at) {
            out.at(at % kBlankCorner, at / kBlankCorner) = {0xFF, 0xFF, 0xFF, 0xFF};
        }
        forEachInParallel(sheet.parts.size(), [&](std::size_t index) {
            const FlatPart& part = sheet.parts[index];
            const std::vector<Texel> texels = sheet.texels(model, part);
            std::vector<TexelLight> lights;
            for (const Texel& texel : texels) {
                lights.push_back(lightOn(texel, sheet.width, isGathered(part, texel)));
            }
            const std::vector<Vec3> smooth = smoothed(part, texels, lights);
            for (std::size_t at = 0; at < texels.size(); ++at) {
                const Texel& texel = texels[at];
                out.at(texel.x, texel.y) =
                    shown(smooth[at], texel.paint, live_, dither(texel.x, texel.y));
            }
        });
        return out;
    }

    static bool isGathered(const FlatPart& part, const Texel& texel) {
        const bool isThin = std::min(part.width, part.height) < kThin;
        return isThin || ((texel.x | texel.y) & 1) == 0;
    }

    [[nodiscard]] TexelLight lightOn(const Texel& texel, int width, bool isGathered) const {
        const auto seed = static_cast<std::uint32_t>(texel.y * width + texel.x);
        const int rays = isGathered ? quality_.rays : kBurialRays;
        const Gathered found = tracer_.bounced(texel.point, texel.normal, seed, rays);
        if (found.buried > kMostBuried) {
            return {.isBuried = true};
        }
        return {.direct = tracer_.direct(texel.point, texel.normal, seed, quality_.lampRays),
                .bounced = found.light,
                .hasBounce = isGathered};
    }

    void lightVertices(Model& model, const std::vector<std::vector<bool>>& isFlat) const {
        std::map<std::tuple<float, float, float, float, float, float>, std::size_t> known;
        std::vector<Spot> spots;
        std::vector<std::pair<Vertex*, std::size_t>> vertices;
        for (std::size_t index = 0; index < model.meshes.size(); ++index) {
            Mesh& mesh = model.meshes[index];
            if (!isLit(model.materials.at(mesh.material))) {
                continue;
            }
            for (std::size_t at = 0; at < mesh.vertices.size(); ++at) {
                if (isFlat[index][at]) {
                    continue;
                }
                Vertex& vertex = mesh.vertices[at];
                const Vec3& p = vertex.position;
                const Vec3& n = vertex.normal;
                const auto [found, added] =
                    known.try_emplace({p.x, p.y, p.z, n.x, n.y, n.z}, spots.size());
                if (added) {
                    spots.push_back({p, middleOf(mesh, at - at % 3), normalized(n), {}});
                }
                vertices.emplace_back(&vertex, found->second);
            }
        }
        forEachInParallel(spots.size(), [&](std::size_t index) {
            spots[index].light = lightOn(spots[index], static_cast<std::uint32_t>(index));
        });
        for (const auto& [vertex, spot] : vertices) {
            const std::uint8_t alpha = vertex->colors[0][3];
            vertex->colors[0] = shown(spots[spot].light, paintOf(vertex->colors[0]), live_, 0.5F);
            vertex->colors[0][3] = alpha;
        }
    }

    struct Spot {
        Vec3 point;
        Vec3 middle;
        Vec3 normal;
        Vec3 light;
    };

    static Vec3 middleOf(const Mesh& mesh, std::size_t corner) {
        return (mesh.vertices[corner].position + mesh.vertices[corner + 1].position +
                mesh.vertices[corner + 2].position) *
               (1.0F / 3);
    }

    [[nodiscard]] Vec3 lightOn(const Spot& spot, std::uint32_t seed) const {
        Vec3 point = spot.point;
        Gathered found = tracer_.bounced(point, spot.normal, seed, quality_.rays);
        if (found.buried > kMostBuried) {
            point = spot.middle;
            found = tracer_.bounced(point, spot.normal, seed, quality_.rays);
        }
        return found.light + tracer_.direct(point, spot.normal, seed, quality_.lampRays);
    }

    const LightTracer& tracer_;
    const BakeQuality& quality_;
    LiveLight live_;
};

std::vector<Vec3> probeSpots(const Collision& ground, const Bounds& area, float spacing) {
    std::vector<Vec3> out;
    const Vec3 size = area.size();
    const int columns = static_cast<int>(size.x / spacing) + 1;
    const int rows = static_cast<int>(size.z / spacing) + 1;
    for (int cell = 0; cell < columns * rows; ++cell) {
        Vec3 from{area.low.x + (static_cast<float>(cell % columns) + 0.5F) * spacing,
                  area.high.y + 1,
                  area.low.z + (static_cast<float>(cell / columns) + 0.5F) * spacing};
        for (int floor = 0; floor < kMostFloors; ++floor) {
            const auto hit = ground.ground(from);
            if (!hit) {
                break;
            }
            out.push_back({from.x, hit->height + kProbeHeight, from.z});
            from.y = hit->height - kBelowFloor;
        }
    }
    return out;
}

ProbeGrid probesIn(const Room& room, const LightTracer& tracer, const BakeQuality& quality) {
    Bounds area;
    for (const Triangle& triangle : room.collision().triangles) {
        for (const Vec3& corner : triangle.corners) {
            area.add(corner);
        }
    }
    const Vec3 size = area.size();
    ProbeGrid out;
    out.spacing =
        std::max(kProbeSpacing, std::sqrt(size.x * size.z / static_cast<float>(kMostColumns)));
    const std::vector<Vec3> spots = probeSpots(room.collision(), area, out.spacing);
    out.probes.resize(spots.size());
    forEachInParallel(spots.size(), [&](std::size_t index) {
        const auto seed = static_cast<std::uint32_t>(index);
        out.probes[index] = {spots[index], tracer.around(spots[index], seed, quality.rays * 2),
                             tracer.lampsSeen(spots[index], seed, quality.lampRays)};
    });
    return out;
}

}  // namespace

const BakeQuality& bakeQuality(std::string_view name) {
    const auto found = std::ranges::find(kBakeQualities, name, &BakeQuality::name);
    if (found == kBakeQualities.end()) {
        fail("{} is not a bake quality", name);
    }
    return *found;
}

void bakeLight(Room& room, const Daylight& light, const BakeQuality& quality) {
    for (ModelBatch& batch : room.models()) {
        Model& model = batch.model();
        for (Mesh& mesh : model.meshes) {
            const Material& material = model.materials.at(mesh.material);
            if (isLit(material)) {
                usePaintedColor(mesh, material);
            }
        }
    }
    const LiveLight live = liveLight(light);
    const Vec3 shade = live.followsDay ? Vec3{1, 1, 1} : toVec(light.parts.front().shade);
    LightTracer tracer(patchesOf(room), live.followsDay ? std::vector<Lamp>{} : steadyLamps(room),
                       live.followsDay ? shade : shade * kShadeShare);
    tracer.settle(quality.bounces, quality.rays / kCacheShare);
    const ModelBaker baker(tracer, quality, live);
    for (ModelBatch& batch : room.models()) {
        baker.bake(batch.model());
    }
    ProbeGrid probes = probesIn(room, tracer, quality);
    probes.shade = shade;
    probes.ambient = live.ambient;
    probes.groundLight = live.ground;
    room.setProbes(std::move(probes));
}

LiveLight liveLight(const Daylight& light) {
    const auto isFirst = [&](const DayPart& part) { return part == light.parts.front(); };
    return std::ranges::all_of(light.parts, isFirst) ? kConstantLight : LiveLight{};
}

Daylight behindBakedLight(const Daylight& light) {
    if (liveLight(light).followsDay) {
        return light;
    }
    constexpr auto kEven = static_cast<std::uint8_t>(kConstantLight.ambient * 255);
    constexpr Rgb ambient{kEven, kEven, kEven};
    Daylight out = light;
    for (DayPart& part : out.parts) {
        part.shade = ambient;
        part.groundLight = static_cast<std::uint8_t>(std::lround(kConstantLight.ground * 100));
    }
    return out;
}

}  // namespace stagekit
