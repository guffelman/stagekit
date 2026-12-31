<p align="center">
  <img src="assets/banner.jpg" alt="stagekit">
</p>

stagekit is a command line tool and C++ library for modding games. It reads and writes game files, imports from Blender,
builds mods and tests them in the running game.

The first game it supports is [Courage Reborn](https://github.com/Linifadomra/Courage-Reborn). Model a room in
Blender, describe the stage in a small TOML file, and it builds a mod you can drop into the game.

It also does the work behind [stageforge](https://github.com/guffelman/stageforge). If you want an editor with a window,
use that instead.

- Reads and writes GameCube models, textures, collision, animations, particles and sound
- Imports `.blend`, `.glb` and `.gltf`, including lights and rigged characters. Plain models can also be `.fbx`, `.obj`, `.ply`, `.stl` or USD
- Makes new items from a name, a text and a model, with [itemkit](#items)
- Walks through every spawn and exit in the real game to check that a stage works
- Runs Luau tests in the game and compares screenshots
- Can talk to the game while it's running
- Comes with movement, combat, creatures, hair, weather, lighting, moving props and triggers in `games/courage_reborn/features/`

## Games

stagekit is meant to work for any game, not only GameCube ones. It isn't there yet:

| | |
| --- | --- |
| Works today | Courage Reborn, the GameCube formats it uses, and [plugins](docs/plugins.md) that add a file format, a whole game or the places of its map |
| Kept apart | the code for one game is in its own folder under `games/`, behind the `IGame` interface. The shared description of a mod still follows Courage Reborn |
| Still missing | changing or removing what another game already has in a place. You can only add to it |

The commands and guides below are for Courage Reborn.

## Building

You need CMake 3.25 and a C++20 compiler. Everything else is downloaded.

```sh
cmake -S . -B build
cmake --build build --parallel
```

This gives you `build/stagekit`. The examples below just call it `stagekit`.

To run stages with `play` and `test` you also need the game. This builds the version stagekit is pinned to, and takes
a while the first time. It needs Xcode, git, Python 3 and [Bun](https://bun.sh).

```sh
stagekit engine
```

`play`, `test`, `run`, `photo` and `walk` only work on macOS for now. Building mods works without them.

## Quick start

```sh
stagekit new my_cave --name MYCAVE
stagekit play my_cave --disc "Twilight Princess.iso"
```

You bring your own copy of the game. `.iso`, `.rvz`, `.gcz`, `.ciso`, `.wbfs`, `.wia` and unpacked discs work. An `.rvz`
or `.wia` has to use Zstandard, LZMA or no compression. After the first run you can leave `--disc` out, unless your stage
borrows a sky. The game started here keeps its own saves and settings in `.cache`, so your normal ones are left alone.

To get to your stage, open the pause menu, then More, then Map Loader.

When it's ready to share:

```sh
stagekit build my_cave
stagekit pack build/MyCave
```

> [!NOTE]
> A stage made only from your own models has nothing from the disc in it. If it borrows models, textures or a sky from
> the game, don't share it.

## Commands

| Command | |
| --- | --- |
| `new FOLDER --name NAME` | start a stage with one room |
| `build FOLDER` | build it into `build/<mod id>` |
| `check MOD` | validate a built mod |
| `items MOD` | build the items of a mod, `--name NAME` starts a new one |
| `convert FILE OUT` | turn a model or picture into another kind of file |
| `plugins` | show the installed plugins and every format. `plugins allow NAME` lets one run |
| `pack MOD` | put a mod into a single `.crm` file |
| `play FOLDER` | build it and start the game |
| `test FOLDER` | stand on every spawn and walk out of every exit |
| `run TESTS` | run Luau tests in the game |
| `photo VIEWS.json` | take pictures of any stage |
| `walk VIEWS.json` | walk a route and fail if Link gets stuck |
| `find DISC WORDS` | search the disc for models |
| `sheet DISC OUT.png WORDS` | same, but draws them all on one picture |
| `materials`, `parts` | list what's inside a model |
| `actors DISC STAGE ROOM` | list the actors in one of the game's rooms |

Run `stagekit` on its own for every option.

## Items

itemkit makes items of your own that Link can find, carry and use. Start a mod, or point it at one you already have:

```sh
stagekit items my_mod --name "My Mod"
```

That gives you a `my_mod_items.luau` to write them in:

```lua
Items.add({
	name = "Ember Lantern",
	text = "It never goes out.",
	model = "lantern.blend",
	use = "hold",
})
```

Run `stagekit items my_mod` again after a change. It converts the model, draws the icon from it, and gives the item a
number that stays the same, so saves keep working. If something is wrong it names the line.

| Field | |
| --- | --- |
| `name` | the only one you always need, next to `model` |
| `text` | what the item says about itself |
| `found` | the first line when Link finds it, `You got the ...!` if you leave it out |
| `model` | a model in the mod, or the name of an item from the game, such as `"Lantern"` |
| `picture` | an icon of your own, instead of one drawn from the model |
| `use` | `eat`, `throw`, `swing`, `ride`, `give`, `hold`, or a function of your own |
| `onFound`, `onUsed`, `onGiven` | functions that run when it happens |
| `number`, `key` | picked for you |

`Items.add` returns the item. `present()` lets Link find it right away, `place(x, y, z)` leaves it in the world, and
`give()`, `take()` and `has()` do what they say. Each also works by key: `Items.give("ember_lantern")`.

A mod that already has a `main.luau` needs two lines: `local Items = require("my_mod_items")` at the top, and
`Items.start(self)` in `init`.

## Converting

```sh
stagekit convert lantern.fbx lantern.bmd
stagekit convert icon.png icon.bti
stagekit convert model.arc model.blend
```

| From | To |
| --- | --- |
| `.blend`, `.glb`, `.gltf`, `.fbx`, `.obj`, `.ply`, `.stl`, USD, `.bmd`, `.arc` | `.bmd`, `.arc`, `.glb`, `.blend`, or a picture of it as `.png` or `.bti` |
| `.png`, `.jpg`, `.tga`, `.bmp`, `.psd`, `.bti` | `.bti`, `.png` |

`--size` scales a model so its longest side is that many units, `--pixels` sets the size of the picture of a model, and
`--format` picks the texture format: `CMPR`, `RGB5A3`, `RGBA8`, `IA8` or `I8`. Everything but `.glb`, `.gltf`, `.bmd` and
`.arc` needs Blender.

If something can't be kept, `convert` says so in a line that starts with `lost:`. [Plugins](docs/plugins.md) add more
formats.

## Making rooms

Each room is one Blender or glTF file. One metre is 100 game units. Meshes are drawn and solid by default, and the rest
is set with names and custom properties:

| In Blender | |
| --- | --- |
| Empty named `spawn:0` | where Link arrives, numbered from 0 |
| Empty named `actor:carry00` | a game actor, in this case a pot. Names are in [`games/courage_reborn/templates/actors.txt`](games/courage_reborn/templates/actors.txt) |
| `params` on an actor | its parameter value, such as `"0xFFFFFFFF"` |
| Point or spot light | a lamp |
| `draw` or `solid` set to `False` | only solid, or only drawn |
| `surface` on a material | how it behaves: `climb`, `ladder`, `hookshot`, `water`, or one of your own from `stage.toml` |
| `model` on an object, 0 to 5 | which of the room's six models it goes in |

If Blender isn't found, set `STAGEKIT_BLENDER` to its path.

## stage.toml

```toml
[stage]
name = "MYCAVE"
title = "My Cave"
kind = "dungeon"

[mod]
id = "MyCave"
name = "My Cave"
author = "you"

[[rooms]]
id = 0
scene = "room0.blend"

[exits.outside]
stage = "F_SP103"
room = 0
spawn = 0

[surfaces.floor]
material = 1

[surfaces.door]
exit = "outside"
```

- `name` is up to 7 capital letters, digits or underscores.
- `kind` is `field`, `dungeon`, `room`, `boss_room`, `castle_town` or `cloud_sea`.
- `sky = "F_SP103"` under `[stage]` borrows the sky and light of one of the game's stages. It needs `--disc` on every
  build.
- `save_slot` under `[stage]` is where chests and switches are saved. Only slots the game doesn't use are allowed.
- `loads` on a room lists the other rooms that stay loaded with it.
- Every surface name used in Blender needs an entry under `[surfaces]`, except the built-in ones.
- Exits can lead to your own stages or the game's.

## C++

You can also write stages in code. See [the C++ guide](games/courage_reborn/docs/cpp.md).

```cmake
target_link_libraries(my_stages PRIVATE stagekit::courage)
```

## Layout

| Folder | |
| --- | --- |
| `include`, `src` | file formats, importing, projects, scripts, preview and the live link. Shared by every game. The formats are GameCube ones so far |
| `templates`, `tools` | Blender scripts and small helpers that go with it |
| `games/courage_reborn` | everything about Courage Reborn: stages, mods, features, scripts, data and the `stagekit` command |
| `games/src/built_in.cpp` | the list of games. A new game gets its own folder and one line here |

## License

MIT, see [LICENSE](LICENSE).
