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
FetchContent_Declare(stagekit GIT_REPOSITORY https://github.com/guffelman/stagekit.git GIT_TAG v0.3.0)
FetchContent_MakeAvailable(stagekit)

include("${stagekit_SOURCE_DIR}/cmake/modules/plugin.cmake")
stagekit_add_plugin(triangles ABOUT plugin.json SOURCES triangles.cpp)
```

Build it, and `build/plugins/triangles` is the finished plugin. `FOLDER` picks another place than `build/plugins`:

```sh
cmake -S . -B build
cmake --build build --config Release --parallel --target triangles
```

`GIT_TAG` is the stagekit version you downloaded.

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
| `finish` | what a surface is: a decal, glass, water, a leaf or a cable. Leave it `Plain` for the rest |
| `palette` | colours the surface by a picture with one row for each colour choice. `channel` of the corner's colour picks the column, `PlacedObject::paletteRow` the row, and the alpha of `mask` how much |
| `source` | the file it was read from |
| `lost` | what your format has and an `Asset` can't hold, in a few words each |

`write` returns what it had to leave out, usually `asset.lost` and more. `convert` shows it to the user. To report a
problem, call `stagekit::fail` with a message, or throw something that is a `std::exception`. A failed `write` never touches the old file.

If your format needs another program, run it with `stagekit::run`. `PluginHost::folder` is the folder your plugin is in.
`stagekit::readGltf` and `stagekit::writeGltf` help when that program speaks glTF. `readGltf` also takes a scene from
memory, with everything in one piece.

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

That is a whole game, and Stageforge lists it. If something it needs is not there, such as the files of the game, return a
short sentence about it from `missing()`, and Stageforge shows that instead of opening it. `placeWord()` is what the game calls one of its places,
in small letters, such as area and areas. Everything else is a part you add when you have it. Stageforge hides what a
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
| `running()` | following the game while it runs, steering it, and changing it without a new start |

Each part is a small class in `include/stagekit/plugin/`. [Courage Reborn](../games/courage_reborn/src/port) has the first six.

Positions are in metres with Y up. `write()` gets what the user added, changed and removed. A changed or removed object
keeps the `id` that `open()` gave it, so give each object an `id` that stays the same. An added object has an `id` that starts
with `new-`. It names the object for a running game and changes when the project is opened again, so don't store it. Objects with the same `whole`
belong together, such as the walls and windows of a building, and Stageforge can pick them together.

`effects()` says what an edit does besides what was picked, before anything is written. It gets the same edits as `write()`. `along` holds
whole objects that go along, never one the user edited. `notes` say in plain words what stays behind, leaves a gap or is not possible. The
editor asks in the background and never stores the answer or hands it to `write()`, so `write()` works it out again.

`PlaceInfo::group` puts places under a heading in the list, in the order the groups first come up.

A world can have named areas. `areaLevels()` gives the levels from the outside in, such as counties, towns and districts, and
`areas()` gives the areas. Each has the `level` it is on and the `parent` it lies in, both by `id`. An empty `parent` lies
right under the whole world. `position` is where its name stands and where jumping to it goes, and `outlines` has one ring for
each separate piece. The `area` of a region, spot or marker is the smallest one it stands in, empty when the plugin can't tell.
A level can have its own `icon` and `color`, and gets the usual ones without them.

Stageforge lights a place itself. To make it look like your game, fill in `lamps` for each model and return the weathers of
the game from `weathers()`. Each weather has samples over the day, and the hours between them are blended. A game without
weathers gets plain daylight. The first weather in the list is the one a place opens with.

| Value | Means |
| --- | --- |
| `light`, `lightTint`, `skyTint`, `shade`, `haze` | how much stronger than usual, so 1 is a plain clear day |
| `sunLux`, `moonLux` | light on a surface facing the sun or moon, in lux and with nothing left to multiply. Left empty, Stageforge uses its own sun and moon times `light` |
| `clouds`, `rain` | 0 to 1 |
| `fog` | how much light is lost per metre |
| `fogHeight`, `fogFade` | metres |
| `PlaceLamp::position`, `reach` | metres, from the origin of the model |
| `PlaceLamp::color` | candela for each colour |
| `PlaceLamp::innerCone`, `outerCone` | degrees from the middle of the beam to its edge, 180 shines every way |
| `AssetMaterial::glow` | how bright it shines, about 1 to 500. A glow of 1 only shows at night |
| `PlaceLamp::hours` | one bit for each hour it is on, the lowest bit is midnight to one |
| `PlacedObject::ownColor` | colours this one object, 0 to 1, linear. Only materials with a `recolor` amount take it |
| `AssetMaterial::recolor` | `mix(color, min(brightness(color) * scale, brightest) * ownColor, amount * ownColorStrength * (1 - masked * (1 - a)))` in linear light, after the layers are mixed. `a` is the alpha of `surfacePicture`, or with layers the alpha of each `detail` picture mixed by the shares of the layers. Without an own colour nothing is recoloured, and without `brightest` there is no limit |
| `AssetMaterial::through` | light from the sun, the moon and lamps on the lit side is multiplied by `1 - strength * min(1, gain * t)`. Light from the sky, shine and the light coming through a `Leaf` do not change. Dirt does not change `t`, and the finished colour with the dirt on it takes the dimmed light. Without layers `t` comes from `whole`. With layers `whole` is not used, and `t` is the `through` of each layer mixed by the final shares of the layers, after `height`, `strength`, `offset` and `usesLayerAlpha`. With `followsMask` that is then multiplied by the alpha of the `detail` pictures, mixed by the same shares. A `strength` of 0 changes nothing |
| `ThroughAmount` | `t = clamp(amount + clamp(1 - a - cut, 0, 1), 0, 1)`, with `a` the alpha of `surfacePicture`, or of the `detail` picture of this layer. Without `cut` it is `amount` alone. A missing `surfacePicture` or `detail` picture counts as alpha 1, here and for `followsMask` |
| `surfacePicture` of a `Leaf` | red is how much light comes through, 0 to 1 |
| `bloom`, `vignette` | 0 to 1, 0 is none |
| `ModelAsset::problems` | what could not be read of the model, for the user to see |
| `AssetMaterial::fade` | opacity is `strength * pow(alpha, power)` |
| `SurfaceFade::steepness` | above 0 the alpha of the colour picture is a height `h`, and `alpha` above is `x / (x + y)` with `x = pow(h * a, steepness)`, `y = pow((1 - h) * (1 - a), steepness)` and `a` the alpha of the first corner colour. `h` is held to 0.0001 to 0.9999 first |
| `SurfaceFade::height` | with a steepness, `h` comes from this `channel` of a linear picture with a place of its own, not from the alpha of the colour picture. `alpha` is then `x / (x + y)`, times the alpha of the colour picture only with `usesColorAlpha` |
| `SurfaceFade::finish`, `normal` | a strength and power of their own for roughness with metal, and for the normal. Without them these follow the colour. A colour `strength` of 0 leaves the colour below as it is |
| `SurfaceLayer::paletteAmount`, `paletteMasked` | the palette colours this layer by `paletteAmount * (1 - paletteMasked * (1 - a))`, with `a` the alpha of its `detail` picture, 1 without one. A `paletteMasked` of 1 follows the mask, 0 does not look at it |
| `PaletteColumn::rowsDown` | this layer reads the palette that many rows below `PlacedObject::paletteRow`, and never below the last row |
| `SurfaceLayer::fade` | only with `Stacked`, on a see-through surface. The layer has the opacity `o = al * x / (x + y)`, with `x` and `y` as in `SurfaceFade::steepness`, `h = clamp((detail.b - from) / (to - from), 0, 1)` held to 0.0001 to 0.9999, and `a` the alpha of the first corner colour for both layers. `al` is the alpha of the `color` picture of this layer, or 1 without `usesColorAlpha`. `from` and `to` must differ, and `from` may be the larger one. A layer without a `fade` has its plain alpha as `o`. A missing `detail` picture counts as height 0, here and for `usesHeights` |
| `SurfaceLayers::fadeBend` | with a layer `fade` the opacity is `mix(o1, o2, w + fadeBend * (w * w - w))`, with `w` the final weight of the second layer. Colour, normal and finish still mix by `w`. Where `o1` is below 0.025 only the second layer shows, so its share is 1, for `t` too, with the opacity `w * o2`, or `w * x / (x + y)` of the second layer when `usesLayerAlpha` already put its alpha into `w`. The corner alpha is not applied again, and `SurfaceFade::steepness` and `height` are not used. `SurfaceFade::strength` and `power` still come after |
| `LayerWeight::usesHeights` | only with `Stacked`. `m` is `0.5 + 0.5 * a * (h2 - h1)` instead of the picture, with `h1` and `h2` the blue of the two `detail` pictures and `a` the alpha of the first corner colour. `picture`, `channels` and `inverts` are then not used, and `m` goes on through `softness`, `strength` and `offset` as usual |
| `AssetMaterial::leafCut` | a pixel is dropped when `alpha < min(lowest, edge + 1 - pow(abs(dot(normal, view)), edgePower))`, and of the rest a share of `alpha * strength` is kept by a fine noise. Without it, a `Leaf` is cut by `alpha` alone |
| `LeafCut::wholeWhenSmall` | where the color picture is drawn at its full size or larger, a share of `min(1, alpha * strength)` is kept by the fine noise and the limit above is not used. Where a smaller step of it is drawn, a pixel with `alpha` at or above that limit is kept whole and every other one is dropped. False uses the rule above at every size |
| `AssetMaterial::fadesByVertex` | the alpha of the first corner colour is part of that alpha |
| `WorldWater::color` | sRGB, 0 to 1, how deep water looks |
| `WorldWater::clearDepth` | metres light gets through, for red, green and blue. 0 is opaque |
| `WorldWater::surface` | triangles, x and z in metres |
| `WorldWater::isEndless` | goes on outside the box around its surface |
| `WaterColors` | rows of x, the first at the lowest z of `area`. Replaces `color` and `clearDepth` there |
| `Scattered::place` | 0 to 65535, how far through the patch's `box` on x, y and z. It is where the piece stands |
| `Scattered::lean` | x and z of the direction it grows in, -127 to 127. 0, 0 is straight up |
| `Scattered::color` | the piece's own colour, sRGB. It is used like `PlacedObject::ownColor`: only materials with a `recolor` amount take it |
| `Scattered::width`, `height` | 0 to 255, how far between the two `sizes` |
| `Scattered::turn` | 0 to 255, share of a full circle around its own up |
| `ScatterPatch::nearest`, `farthest` | metres it is drawn between, and it thins out from `fadeFrom` |
| `LayerInfo::farthest` | metres it is shown from, 0 is always |

Ground is often several pictures laid over each other. `AssetMaterial::layers` holds them, and the other pictures of the
material are then not used. `Shares` gives up to four layers a part each, and the last one takes what is left. `Stacked` lays
the second over the first. The corner colours of such a mesh are plain numbers: the first set tints, the second says how much
of each layer shows. The `detail` picture of a layer has metal in red, roughness in green, height in blue and the tint mask in
alpha. `SurfaceLayer::paletteColumn` says which corner colour, `set` 0 or 1, and which `channel` of it picks the palette column
of that layer. Without it the layer uses `AssetPalette::channel` of the first.

Each layer of `Shares` takes its two tints in this order, with `color` its picture and `a` the alpha of the first corner colour:

```
tinted = color with vertexTint
out = vertexTintFirst ? tinted : color
out = out with pictureTint
out = mix(out, tinted, a)                         only with vertexTintReturns
```

Both are fields of `SurfaceLayers`, true unless you say otherwise, and count for all its layers. Each tint keeps its own amount and
mask. `vertexTintReturns` also applies without a tint picture, so with `vertexTintFirst` false the result is then
`mix(color, tinted, a)`. The palette comes after all of this. `Stacked` and `Steps` ignore both fields and keep the default order.

`AssetMaterial::dirt` is one more picture over the finished colour, with or without layers. The game may use it for real dirt or
for what a sign shows. In linear light, with `d` the picture and `c` the alpha of the first corner colour, or the green of the
second for `SecondGreen`:

```
x = d.a * c
k = strength * (contrast ? clamp((x - 1 + level) * contrast, 0, 1) : x * level)
Mix:     out = mix(color, d, k)
Overlay: g = mix(color, brightness(color), k)
         o = d < 0.5 ? 2 * d * g : 1 - 2 * (1 - d) * (1 - g)    for red, green and blue each
         out = mix(color, o, k)
```

It comes after the layers, the palette and the tint. `brightness` is `0.2125 r + 0.7154 g + 0.0721 b`.

`Steps` climbs through up to four layers, one step from each layer to the next. `SurfaceLayers::weight` says how far up a corner is
and the `weight` of a layer how it goes over the one before. With `n` layers and `C0`, `C1` the corner colours:

```
t = clamp(C1.r * strength + offset, 0, 1)         strength and offset of SurfaceLayers::weight
k = min(floor(t * (n - 1)), n - 2)
u = clamp(t * (n - 1) - k, 0, 1)
W = the weight of layer k + 1
m = dot(W.picture, W.channels), or 1 - m when W inverts
u = clamp(u * (1 + m), 0, 1)
s = 1 / max(0.001, W.softness * W.softness)
w = clamp(u / max(0.01, s + (1 - s) * u), 0, 1), times the colour alpha of layer k + 1 with W.usesLayerAlpha
p = max(0, k + w - C1.g)
j = min(floor(p), n - 2)
result = mix(layer j, layer j + 1, p - j)
```

`markers()` puts the shops, missions and other places of your game on the map. You choose the kinds and their groups.
`details()` and `script()` are asked only when a marker is opened. Set `isCertain` to false for what you worked out and
did not read. Give `looks()` a new text when colours change and the places do not, and the map is painted again.

`scattered(region)` is for what a world has by the million, such as grass and small stones. A piece takes 14 bytes and has no
name, so it is drawn but can't be picked or edited. It is asked for near the camera only, so keep it out of `read()`.

`farLights(region)` gives the lights that are seen from far away and light nothing, such as a city at night. It is packed like
`scattered()` and asked for the same way. `farLightRules()` is asked once and holds what they share.

| Value | Means |
| --- | --- |
| `FarLight::color` | red, green and blue, linear |
| `FarLight::strength` | candela, as a half float |
| `FarLight::direction` | place in `FarLightRules::directions`, 255 shines all round |
| `FarLight::kind` | place in `FarLightRules::kinds` |
| `FarLight::lightSwitch` | place in `FarLightRules::switches`, 65535 is always on |
| `FarLight::nearObject` | place in `FarLights::objects`, 65535 is none. The light comes as that object fades out. Without one only the distances of its kind count |
| `FarLightKind::start`, `full`, `end` | metres where it starts to show, shows in full and ends |
| `FarLightKind::dayEnd`, `dayFrom`, `dayTo` | the end by day, and the hours of that. The same hour twice is never |
| `FarLightKind::innerConeNear` to `outerConeFar` | degrees from the light's direction. Full strength up to the inner angle, nothing from the outer one, evenly in the cosine between them |
| `FarLightKind::coneNear`, `coneFar` | metres. The `Near` angles hold up to `coneNear`, the `Far` angles from `coneFar` on. Between them the cosines of the angles go over evenly. Both the same: only the `Near` angles count |
| `LightStep::minute` | minutes after midnight. A step holds until the next one starts, across midnight |
| `LightStep::color` | takes the place of the light's own colour while this step holds |
| `FarLightRules::size` | from edge to edge of a point, in thousandths of the height of the picture |
| `FarLightRules::strength` | factor on the strength of every light |
| `FarLightRules::lossPerMeter` | light lost per metre |
| `FarLightRules::distancePower` | how fast the light falls with the distance, 2 as in nature |
| `FarLightRules::softness` | shape of the point: `(1 - r^2)^softness`, `r` is 0 in the middle and 1 at the edge |
| `Twinkle::amount`, `start`, `full`, `speed` | share of the light that flickers, the metres where it starts and is full, and how often per second |

The middle of a point has this brightness in cd/m2: colour x strength x `FarLightRules::strength` x fade x fade x cone x
twinkle x h^`distancePower` x exp(-`lossPerMeter` x metres). `h` is `1 / (2 x metres x tan(half the vertical view angle))`,
the share of the picture's height that one metre takes up at that distance. The air then dims it like everything else, but adds
no light of its own a second time. An editor must keep the total light when a point gets smaller than a pixel, or the
points flicker as the camera moves.

`farWindows(region)` gives the lit windows of buildings that are too far away to have them in their model.
They are seen, but light nothing. `farWindowRules()` is asked once and holds what they share.

| Value | Means |
| --- | --- |
| `FarWindow::corner` | the lower left corner of the window, seen from outside |
| `FarWindow::across`, `up` | its lower and its left edge, from `corner`, in metres, as half floats. `across` x `up` points out of the building |
| `FarWindow::building` | place in `FarWindows::buildings` |
| `FarWindow::picture` | place in the picture sheet, along the rows, the first at the top left |
| `FarWindow::color`, `glass` | place in `FarWindowRules::colors` and `glass` |
| `FarWindow::switchColor` | takes the colour of the current step of its switch, if that step has one, and not `color` |
| `FarWindow::alwaysOn` | shines at strength 1 at any hour, whatever the switch says |
| `FarWindow::delay` | how late this window follows a step: `delay / 255` of its `spread` |
| `FarWindowBuilding::from` | the point the distance of all its windows is measured from |
| `FarWindowBuilding::start`, `full` | metres where the windows start to show and show in full |
| `FarWindowRules::pictures`, `columns`, `rows` | the sheet and how it is divided. It is an ordinary colour picture |
| `FarWindowRules::picturePower` | the picture is made linear first and then raised to this power |
| `FarWindowRules::glassDepth`, `glassDepthMost` | light is multiplied with `exp(-glass x depth)`. `depth` is `glassDepth / cos` of the angle to the window's normal, never more than `glassDepthMost` |
| `FarWindowRules::strength` | factor on colour and picture, in cd/m2. Colour x strength of the step x glass x fade is limited to 1 per channel before it |
| `FarWindowRules::end` | metres where they end |
| `FarWindowRules::growFrom`, `growMost` | beyond `growFrom` metres a window grows with the distance about its middle, at most to `growMost` times its size. 0 never grows |
| `FarWindowRules::standOff` | metres it stands off the wall, times its growth |
| `LightStep::spread` | minutes over which the things on this switch follow the step, each at its own `delay`. 0 all at once. Lights without a `delay` follow at once |

A window that is always dark is not sent. The windows add their light to the picture and go through the air like the walls. The editor should leave out whole buildings first, by `from`, and then single windows.

`shape(id, variation)` is `model(id, variation)` with its pictures left out: each `AssetPicture` has a `key` and no `image`. `picture(key, wish)`
then gives one of them, so a picture many models share is read once, and only at the size that shows. Give `mostPixels` as
the longest side at most, 0 is all of it. When `packed` is set you may return blocks as the graphics card takes them.
`levels` starts with the largest, and each is half the one before. `channels` says where red, green, blue and alpha are in
the data, so blocks with another order need no change. A normal picture may have no blue, it is worked out from the others. In a glTF file for `readGltf`, an image with `key` in
its `extras` and no data is such a picture. Without these two, every model comes whole from `model(id, variation)`.

Some games place one model with different parts hidden, such as a sign for each company. Give such an object a `variation`
and leave out the hidden parts when `model()` is asked for it. `model` stays the real name, and `write()` gets both back. An
empty variation is the whole model.

Some games store one picture under several names. `pictureNames(picture)` gives every name that shows it, so the editor can
say what else changes when somebody replaces it. Leave it out if each picture has one name.

`IGameLog::isArrival(line)` says that this log line means the player is in the world. The editor shows "Playing" from then
on. Without it, it stays at "starting".

A model far away can be a set of pictures instead of a mesh, taken from many sides. Fill in `ManySides` and leave `parts`
empty. `colorPicture` holds the color in sRGB and how much is covered in alpha. `normalPicture` holds the normal along the
model's own axes in red, green and blue, and the depth in alpha, where 0.5 is a plane through `middle` and larger is nearer.
0 to 1 covers twice the larger of `halfWidth` and `halfHeight`. The views are `across` by `across` squares in one picture.
An eye below the model gets the views from the horizon.

| Value | Means |
| --- | --- |
| `ManySides::layout` | `UpperHalf`: column `i` and row `j` from the top left, each divided by `across - 1` to 0..1, are seen from `x = i - j`, `y = i + j - 1`, `z = (1 - abs(x) - abs(y)) * (1 + dip) - dip`, along `first`, `cross(pole, first)` and `pole` |
| `ManySides::middle`, `halfWidth`, `halfHeight` | the card, in metres in the model's own axes |
| `ManySides::up` | points up in every view |
| `ManySides::boxes` | the used part of each view, row by row: left, top, right, bottom, 0 to 1. May be empty |

`axes()` says how your game writes a place: the three numbers in its order, each with a name and its direction in the editor,
where y is up. The editor shows, copies and reads places that way.

`worldLight()` is for what stays the same in every weather. Leave out what your game doesn't have.

| Value | Means |
| --- | --- |
| `WorldLight::path` | where the sun and moon are by hour, as directions towards them. The hours between are blended |
| `Exposure::curve` | stops to add to the exposure a picture needs. `need` is that exposure in stops, log2(0.18 / average brightness in cd/m²): about -14 for a sunlit view, 10 for a very dark one |
| `Exposure::darkCut`, `brightCut` | the share of the darkest and brightest pixels that is not measured |
| `Exposure::seconds` | how long the eye takes to get used to a change, to about 95 % |
| `Exposure::lowest`, `highest` | the least and most stops a picture gets, with the curve added |
| `WorldLight::toneCurve` | how light becomes a screen colour. `Fitted` is the short curve and the default, `FullAces` keeps strong colours paler |
| `WorldLight::places` | how light and air change with the place of the camera. Empty: the same everywhere. Fill the plain values too |
| `ValueMap::values` | rows of x, the first at the lowest z of `area`, blended between points. 0 outside `area`. The points are the middles of equal cells of `area`, so the first is half a cell in from the edge |
| `PlaceShare` | how far a rule counts, 0 to 1: `(input - from) / (to - from)`. `from` may be above `to`, never equal to it. Heights are in metres. `map` is the number in `maps` |
| `PlaceRule::shares` | multiplied with each other. One or more |
| `PlaceRule::without`, `with` | the value at share 0 and at share 1, by hour, blended evenly across midnight too. One entry counts all day |
| `PlaceSetting::Ozone`, `PlanetRadius`, `MoonLight` | the value is a factor on `Air::ozone`, `Air::planetRadius` and the moon's light. Several rules for one are multiplied |
| `PlaceSetting::LowestExposure` | the value is in stops and added to `Exposure::lowest`. Several rules are added |
| `LightByPlace::paths` | the sun's and moon's path at two or more z, the lowest z first. Blended by the camera's z, the nearest one beyond the ends. Used in place of `WorldLight::path` |
| `Air::planetRadius`, `height`, `thinFade`, `hazeFade` | metres |
| `Air::thin`, `haze` | light lost per metre at the ground |
| `Air::hazeLost` | the part of `haze` that is swallowed. The rest of `haze` is scattered on |
| `Air::ozone` | light lost per metre in the middle of the ozone layer, `ozoneHeight` metres up. It falls evenly to nothing at half of `ozoneWidth` above and below |
| `Air::hazeForward` | how much haze glows around the sun, 0 to 1 |
| `Air::glowAgain`, `glowTurn` | a second glow around the sun: its share of the first, 0 is none, and the degrees it is shifted by |
| `Air::nearHigh`, `nearFrom`, `nearReach` | belong to `WeatherHour::airNear`: the thickness higher up, the height in metres above the sea where it starts to count, and the metres to where `far` counts in full, above 0 |
| `WeatherHour::airNear` | how much thicker the air is between the eye and what it sees. The sky keeps `Air` as it is. Without it nothing is thicker |
| `AirNear::low`, `over` | thickness at the ground, 1 is as in `Air`, and the metres it takes to become `nearHigh`, above 0 |
| `AirNear::far`, `bend` | extra thickness at `nearReach` and beyond, and how late it comes: 1 is evenly with distance, more is later, above 0 |

At height `h` and distance `d` the air is `lerp(low, nearHigh, clamp((h - nearFrom) / over, 0, 1)) * lerp(1, far, t / (t + bend * (1 - t)))`
times as thick, with `t = clamp(d / nearReach, 0, 1)`. It counts for `thin` and `haze`, for light lost and scattered.
At angle `a` from the sun haze glows by `glow(a) + glowAgain * glow(max(a - glowTurn, 0))`. Hours are mixed evenly, and when
one of the two has no `airNear` the mix has none.

### A running game

`connect()` gives one `IRunningGame`. The editor calls it from one thread, one call at a time, and never from the thread that draws.
A call may take seconds, but `moment()` never waits. Throw when the game doesn't answer.

`abilities()` says what works, and the editor shows only that. `Freeze`, `Advance`, `Things`, `Edit` and `Facts` are off until you
name them.

| Call | Does |
| --- | --- |
| `aim`, `setHour`, `setWeather`, `placePlayer` | change one thing and leave the rest to the game. Without your own version each one asks `view()` and calls `show()`, which also takes the camera, so the editor calls `releaseCamera()` after it unless it is steering. An empty `weather` in `show()` leaves the weather alone |
| `GameView::heading` | where the player faces, in degrees around the up axis: 0 looks along Z and 90 along X. Leave it out when you don't know it |
| `freeze(on)`, `advance()` | stop everything in the game while the picture goes on, and go one step further while stopped. Name `Freeze` and `Advance` only with `moment()`, because the button follows `isFrozen`. Let the game go on when the `IRunningGame` is destroyed |
| `about(id)` | facts about one thing of the last moment. It is asked only while that thing is picked |

`moment()` gives everything the game shows in one of its pictures, so camera, player and things always fit together. It is the newest
one, or nothing when there is none since the last call. Read the game on a thread of your own and keep only the newest. Call the
function from `onArrival()` when one has come in, from any thread, and then not again until it was taken. That function returns at
once and must not call the game. A game without moments is asked by `view()`.

| Value | Means |
| --- | --- |
| `GameMoment::number` | goes up with every moment |
| `GameMoment::seconds` | the clock of the game when it drew this. The editor uses it to place things between two moments, so it must stand still while the game does |
| `nextWeather`, `weatherBlend` | the weather it is turning into, and how far it is, 0 to 1 |
| `wind` | metres per second |
| `isFrozen` | the game stands still, whoever stopped it |
| `leftOut` | how many things did not fit into this moment |
| `GameThing::id` | the same for as long as the thing exists, and not used again for another |
| `GameThing::model`, `variation`, `paletteRow` | as in `PlacedObject`. Both are handed to `model()` as they are |
| `GameThing::object` | the `id` that `open()`, `read()` or `add()` has for the same object of the map, empty when it is not on the map. The editor hides the one on the map while the thing is there |
| `GameThing::speed` | metres per second |

`add`, `move` and `remove` use the `id`s that `write()` got for the start of this game, and objects added since have new ones. `move` gets
the whole object as it is now, not only its place. `add` with an `id` of the map brings back a removed object. Each returns a ticket at
once, never 0, and the game does the work later. `GameMoment::answers` then names the ticket, with a `refusal` when it did not work. Keep
the answers until a moment with them was taken. The refusal is shown to the user, and the edit stays in the project for the next start.
When the `IRunningGame` is destroyed, put everything back: moved things return, added ones go, removed ones come back. Return `Edit` from
`abilities()` only with `moment()`, because the answers come with it.

The `id` is saved in projects, so don't change it later. Use letters, numbers, `-` and `_`, for places too. When
something goes wrong, throw a `std::exception`, for example with `stagekit::fail`. Its text is shown to the user.

## Versions

A plugin works with the stagekit version and the kind of compiler it was built with. If they don't match, stagekit
says what differs and doesn't load it. Building the plugin again fixes that.

If you work on stagekit itself: a change in a header that plugins use stops the build. Raise `STAGEKIT_SDK_VERSION` in
`stamp.hpp`, then run `cmake -P cmake/modules/sdk_sum.cmake`.
