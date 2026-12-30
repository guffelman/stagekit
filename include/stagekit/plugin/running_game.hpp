#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "stagekit/framework/start_place.hpp"
#include "stagekit/plugin/game_moment.hpp"
#include "stagekit/plugin/worlds.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct GameObject {
    std::string id;
    std::string model;
    Vec3 position;
    Vec3 hit;
    std::vector<std::pair<std::string, std::string>> facts;
};

struct GameFacts {
    std::string title;
    std::vector<std::pair<std::string, std::string>> facts;
};

enum class GameAbility { Camera, Hour, Weather, Player, Freeze, Advance, Things, Edit, Facts };

using GameAbilities = std::set<GameAbility>;

class IRunningGame {
public:
    virtual ~IRunningGame() = default;

    [[nodiscard]] virtual GameAbilities abilities() const {
        return {GameAbility::Camera, GameAbility::Hour, GameAbility::Weather, GameAbility::Player};
    }
    [[nodiscard]] virtual GameView view() = 0;
    virtual void show(const GameView& view) = 0;
    virtual void aim(const CameraPose& camera) {
        change([&](GameView& now) { now.camera = camera; });
    }
    virtual void setHour(float hour) {
        change([&](GameView& now) { now.hour = hour; });
    }
    virtual void setWeather(const std::string& name) {
        change([&](GameView& now) { now.weather = name; });
    }
    virtual void placePlayer(const Vec3& position, float heading) {
        change([&](GameView& now) {
            now.player = position;
            now.heading = heading;
        });
    }
    virtual void releaseCamera() = 0;
    virtual void takePicture(const std::filesystem::path& file) = 0;
    [[nodiscard]] virtual std::optional<GameObject> lookedAt(float farthest) = 0;
    [[nodiscard]] virtual std::vector<GameFacts> state() = 0;

    [[nodiscard]] virtual std::optional<GameMoment> moment() { return std::nullopt; }
    virtual void onArrival(std::function<void()>) {}

    virtual void freeze(bool) { fail("this game cannot be stopped from here"); }
    virtual void advance() { fail("this game cannot go on step by step"); }

    virtual EditTicket add(const PlacedObject&) { refuseEdit(); }
    virtual EditTicket move(const PlacedObject&) { refuseEdit(); }
    virtual EditTicket remove(const std::string&) { refuseEdit(); }
    [[nodiscard]] virtual GameFacts about(const std::string&) { return {}; }

private:
    void change(const std::function<void(GameView&)>& part) {
        GameView now = view();
        now.weather.clear();
        part(now);
        show(now);
    }
    [[noreturn]] static void refuseEdit() { fail("this game cannot be changed while it runs"); }
};

class IRunningGames {
public:
    virtual ~IRunningGames() = default;

    [[nodiscard]] virtual std::unique_ptr<IRunningGame> connect(
        const std::filesystem::path& program) const = 0;
};

}  // namespace stagekit
