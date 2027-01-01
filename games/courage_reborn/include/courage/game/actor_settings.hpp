#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

enum class ActorWord { Params, AngleX, AngleZ };

struct ActorSetting {
    std::string label;
    std::string kind;
    ActorWord word = ActorWord::Params;
    unsigned shift = 0;
    unsigned bits = 0;

    [[nodiscard]] unsigned unset() const { return (1U << bits) - 1; }
    [[nodiscard]] unsigned read(std::uint32_t params,
                                const std::array<std::int16_t, 3>& angle) const;
    void write(std::uint32_t& params, std::array<std::int16_t, 3>& angle, unsigned value) const;
};

struct SwitchMode {
    const ActorSetting* setting = nullptr;
    std::map<unsigned, unsigned> connected;
    std::map<unsigned, unsigned> alone;
};

struct ActorArea {
    const ActorSetting* shape = nullptr;
    const ActorSetting* tenfold = nullptr;
    unsigned round = 0;
    float width = 0;

    [[nodiscard]] Vec3 size(std::uint32_t params, const std::array<std::int16_t, 3>& angle,
                            const Vec3& scale) const;
};

class ActorSettings {
public:
    [[nodiscard]] static const ActorSettings& known();

    [[nodiscard]] const std::vector<ActorSetting>& of(std::string_view actor) const;
    [[nodiscard]] bool uses(std::string_view actor, ActorWord word) const;
    [[nodiscard]] const ActorSetting* trigger(std::string_view actor) const;
    [[nodiscard]] const ActorSetting* wait(std::string_view actor) const;
    [[nodiscard]] const std::optional<SwitchMode>& mode(std::string_view actor) const;
    [[nodiscard]] const std::optional<ActorArea>& area(std::string_view actor) const;
    void writeFresh(std::string_view actor, std::uint32_t& params,
                    std::array<std::int16_t, 3>& angle) const;

private:
    struct Entry {
        std::vector<ActorSetting> settings;
        const ActorSetting* trigger = nullptr;
        const ActorSetting* wait = nullptr;
        std::optional<SwitchMode> mode;
        std::optional<ActorArea> area;
        std::map<std::size_t, unsigned> fresh;
    };

    ActorSettings();
    [[nodiscard]] const Entry& entry(std::string_view actor) const;

    std::map<std::string, Entry, std::less<>> sources_;
    std::map<std::string, const Entry*, std::less<>> actors_;
};

}  // namespace stagekit
