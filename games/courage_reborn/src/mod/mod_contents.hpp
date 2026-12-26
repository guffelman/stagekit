#pragma once

#include <map>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <string_view>

#include "stagekit/framework/mod.hpp"

namespace stagekit::courage {

inline constexpr std::string_view kLogName = "stagekit";
inline constexpr std::string_view kSoundEffects = "sound_effects";
inline constexpr std::string_view kActorScripts = "actors";
inline constexpr std::string_view kSystems = "systems";
inline constexpr std::string_view kModules = "modules";
inline constexpr std::string_view kSounds = "sounds";
inline constexpr std::string_view kActionsModule = "actions";
inline constexpr std::string_view kCastModule = "cast";
inline constexpr std::string_view kCreaturesModule = "creatures";
inline constexpr std::string_view kEffectsModule = "effects";
inline constexpr std::string_view kItemsModule = "items";
inline constexpr std::string_view kItemUses = "uses";
inline constexpr std::string_view kUsesModule = "item_uses";
inline constexpr std::string_view kLampsModule = "lamps";
inline constexpr std::string_view kProbesModule = "probes";
inline constexpr std::string_view kRoomsModule = "rooms";
inline constexpr std::string_view kScreensModule = "screens";
inline constexpr std::string_view kMusicModule = "music";
inline constexpr std::string_view kMenuModule = "menu";
inline constexpr std::string_view kMissionsModule = "missions";
inline constexpr std::string_view kSoundsModule = "sound_effects";

[[nodiscard]] nlohmann::json soundFiles(const Mod& mod);
[[nodiscard]] std::string menuOf(const Mod& mod);
[[nodiscard]] std::map<std::string, std::string> musicPlaces(const Mod& mod);
[[nodiscard]] std::map<std::string, std::string> systemScripts(const Mod& mod);
[[nodiscard]] std::string scriptsVersion(const Mod& mod);
[[nodiscard]] bool hasScripts(const Mod& mod);
[[nodiscard]] bool hasActions(const Mod& mod);
[[nodiscard]] bool playsSounds(const Mod& mod);
[[nodiscard]] bool changesPlayer(const Mod& mod);
[[nodiscard]] bool hasLargeRoom(const Mod& mod);

}  // namespace stagekit::courage
