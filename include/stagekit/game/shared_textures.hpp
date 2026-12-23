#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/formats/model.hpp"
#include "stagekit/game/disc.hpp"

namespace stagekit {

class SharedTextures {
public:
    explicit SharedTextures(Disc& disc);

    [[nodiscard]] bool contains(std::string_view name, std::string_view stage) const;
    [[nodiscard]] Texture get(const std::string& name, std::string_view stage) const;

private:
    struct Entry {
        std::string stage;
        Bytes data;
    };

    [[nodiscard]] const std::vector<Entry>* find(std::string_view name) const;

    std::map<std::string, std::vector<Entry>> entries_;
};

}  // namespace stagekit
