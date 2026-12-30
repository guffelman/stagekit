#include "courage/import/gamecube_format.hpp"
#include "courage/port/courage_reborn.hpp"
#include "stagekit/plugin/export.hpp"

namespace stagekit {
namespace {

class CouragePlugin final : public IPlugin {
public:
    explicit CouragePlugin(const PluginHost&) {}

    [[nodiscard]] PluginInfo info() const override {
        return {"courage-reborn", "Courage Rebirthed", "1"};
    }
    [[nodiscard]] std::vector<std::shared_ptr<const IFormat>> formats() const override {
        return {gameCubeFormat()};
    }
    [[nodiscard]] Games games() const override { return {std::make_shared<CourageReborn>()}; }
    [[nodiscard]] ModelPicture drawer() const override { return drawAsset; }
};

}  // namespace
}  // namespace stagekit

STAGEKIT_PLUGIN(stagekit::CouragePlugin)
