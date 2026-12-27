# Format plugins

A plugin teaches `stagekit convert` a new kind of file. It is a shared library written in C++. Once stagekit can read
your format, it can turn it into everything it already writes, such as `.blend`, `.glb` or `.png`.

## A whole plugin

This one reads `.tri`, a made-up text file with one corner per line and three corners per triangle.

`plugin.json`

```json
{
  "title": "Triangles",
  "about": "Reads .tri files",
  "version": "1.0.0",
  "library": "triangles"
}
```

`triangles.cpp`

```cpp
#include <sstream>

#include "stagekit/plugin/sdk.hpp"

namespace {

class TriangleFormat final : public stagekit::IFormat {
public:
    stagekit::FormatInfo info() const override {
        return {.id = "triangles", .title = "Triangles", .reads = {".tri"}, .writes = {}, .options = {}};
    }

    bool recognises(stagekit::ByteView) const override { return true; }

    stagekit::Asset read(const std::filesystem::path& file,
                         const stagekit::OptionValues&) const override {
        stagekit::AssetMesh mesh;
        std::istringstream text(stagekit::readText(file));
        for (stagekit::Vec3 at; text >> at.x >> at.y >> at.z;) {
            mesh.triangles.push_back(static_cast<std::uint32_t>(mesh.vertices.size()));
            mesh.vertices.push_back({.position = at});
        }
        if (mesh.vertices.empty() || mesh.vertices.size() % 3 != 0) {
            stagekit::fail("{} needs three corners for each triangle", file.filename().string());
        }
        stagekit::ModelAsset model;
        model.materials.push_back({.name = "plain", .bothSides = true});
        model.parts.push_back({.name = file.stem().string(), .meshes = {mesh}});
        return {file, model, {}};
    }

    std::vector<std::string> write(const stagekit::Asset&, const std::filesystem::path&,
                                   const stagekit::OptionValues&) const override {
        stagekit::fail("a .tri file can only be read");
    }
};

class Triangles final : public stagekit::IPlugin {
public:
    explicit Triangles(const stagekit::PluginHost&) {}

    stagekit::PluginInfo info() const override { return {"triangles", "Triangles", "1.0.0"}; }
    std::vector<std::shared_ptr<const stagekit::IFormat>> formats() const override {
        return {std::make_shared<TriangleFormat>()};
    }
};

}  // namespace

STAGEKIT_PLUGIN(Triangles)
```

`CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.25)
project(triangles LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)

include(FetchContent)
FetchContent_Declare(stagekit GIT_REPOSITORY https://github.com/guffelman/stagekit.git GIT_TAG main)
FetchContent_MakeAvailable(stagekit)

include("${stagekit_SOURCE_DIR}/cmake/modules/plugin.cmake")
stagekit_add_plugin(triangles ABOUT plugin.json SOURCES triangles.cpp)
```

Build it, and `build/plugins/triangles` is the finished plugin:

```sh
cmake -S . -B build
cmake --build build --parallel --target triangles
```

## Installing

Put the folder in stagekit's plugins folder. `stagekit plugins` says where that is, and `STAGEKIT_PLUGINS` picks another.

```text
triangles/
  plugin.json
  macos/triangles.dylib
  linux/triangles.so
  windows/triangles.dll
```

A plugin only needs the systems you want to support.

A plugin runs its own code with all your rights, so stagekit asks first:

```sh
stagekit plugins allow triangles
stagekit convert shape.tri shape.blend
```

The yes is for that exact library in that place. If the file changes, stagekit asks again. It doesn't cover other libraries or programs
the plugin uses. Only allow plugins you trust.

## What a model looks like

`read` returns an `Asset`: a `ModelAsset` or a `PictureAsset`.

| | |
| --- | --- |
| Sizes | in metres, with Y up |
| Triangles | counterclockwise when seen from the front |
| `drawn`, `solid` | a part can be seen, bumped into, or both |
| `level` | 0 is the closest, 1 and up are for further away |
| `distance` | how many metres away the part is still seen |
| `hasNormals`, `hasColors`, `uvSets` | which values of a corner are filled in |
| `source` | the file it was read from |
| `lost` | what your format has and an `Asset` can't hold, in a few words each |

`write` returns what it had to leave out, usually `asset.lost` and more. `convert` shows it to the user. To report a
problem, call `stagekit::fail` with a message, or throw something that is a `std::exception`. A failed `write` never touches the old file.

If your format needs another program, run it with `stagekit::run`. `PluginHost::folder` is the folder your plugin is in.
`stagekit::readGltf` and `stagekit::writeGltf` help when that program speaks glTF.

If two formats read the same ending, `recognises` gets the first 256 bytes of the file and says whether it is yours.
If two formats write the same ending, the built-in one does it, then the first plugin by name.

## Adding a game

A plugin can bring a whole game. Override `games()` too:

```cpp
class Village final : public stagekit::IGame {
public:
    std::string id() const override { return "village"; }
    std::string title() const override { return "Village"; }
};
```

```cpp
stagekit::Games games() const override { return {std::make_shared<Village>()}; }
```

That is a whole game, and Stageforge lists it. Everything else is a part you add when you have it. Stageforge hides what a
game doesn't have.

| Part | Gives you |
| --- | --- |
| `mods()` | saving, reading and packing mods |
| `scripting()` | scripts, templates, and help while writing |
| `launcher()` | the Play button |
| `saves()` | starting from a save |
| `options()` | the settings of the game and its mods |
| `log()` | the console and script errors |
| `worlds()` | opening places of the game, looking around and changing them |

Each part is a small class in `include/stagekit/plugin/`. [Courage Rebirthed](../games/courage_reborn/src/port) has the first six.

Positions are in metres with Y up. `write()` gets what the user added, changed and removed. A changed or removed object
keeps the `id` that `open()` gave it, so give each object an `id` that stays the same. Objects with the same `whole`
belong together, such as the walls and windows of a building, and Stageforge can pick them together.

Stageforge lights a place itself. To make it look like your game, fill in `lamps` for each model and return the weathers of
the game from `weathers()`. Each weather has samples over the day, and the hours between them are blended. A game without
weathers gets plain daylight. The first weather in the list is the one a place opens with.

| Value | Means |
| --- | --- |
| `light`, `lightTint`, `skyTint`, `shade`, `haze` | how much stronger than usual, so 1 is a plain clear day |
| `clouds`, `rain` | 0 to 1 |
| `fog` | how much light is lost per metre |
| `fogHeight`, `fogFade` | metres |
| `PlaceLamp::position`, `reach` | metres, from the origin of the model |
| `PlaceLamp::color` | candela for each colour |
| `PlaceLamp::innerCone`, `outerCone` | degrees from the middle of the beam to its edge, 180 shines every way |
| `AssetMaterial::glow` | how bright it shines, about 1 to 500. A glow of 1 only shows at night |
| `PlaceLamp::hours` | one bit for each hour it is on, the lowest bit is midnight to one |

The `id` is saved in projects, so don't change it later. Use letters, numbers, `-` and `_`, for places too. When
something goes wrong, throw a `std::exception`, for example with `stagekit::fail`. Its text is shown to the user.

## Versions

A plugin works with the stagekit version and the kind of compiler it was built with. If they don't match, stagekit
names both and doesn't load it. Building the plugin again fixes that.

If you work on stagekit itself: a change in a header that plugins use stops the build. Raise `STAGEKIT_SDK_VERSION` in
`stamp.hpp`, then run `cmake -P cmake/modules/sdk_sum.cmake`.
