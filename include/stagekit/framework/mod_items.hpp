#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace stagekit {

using ItemUses = std::map<std::string, std::string>;

[[nodiscard]] const std::vector<int>& ownItemNumbers();
void checkItems(std::string_view items);
[[nodiscard]] std::string gameItems(std::string_view items);
[[nodiscard]] const ItemUses& readyUses();
[[nodiscard]] ItemUses usesOf(std::string_view items, const ItemUses& own);

}  // namespace stagekit
