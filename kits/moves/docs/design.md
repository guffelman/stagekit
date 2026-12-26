# Move sets

A move set is one Luau file. The engine plays it tick by tick, so the same buttons at the same moment always start the same move.

## Goals

- A new move set is a file of settings and animations, not new hooks.
- It feels like part of the game: its own actions, sounds, hit reactions, button prompts and blends come first, and Link never cuts to a pose.
- Today's sword moves become the first set and play as before.
- One mod can hold several sets and switch between them while playing.

## Not included

- The body physics stays in `advanced-combat`. It is only built for Mac.
- The stagekit commands and the stageforge tab are separate later steps.

## Approaches

1. A Luau engine that reads move sets. Chosen: fixes reach every set, and it is easy to write.
2. JSON. Harder to write, and special moves would need a second file.
3. A template mod to copy. Every fix would have to be repeated in each copy.

## Rules

1. Buttons are read once per tick, in one place.
2. The order list decides. The first move whose conditions hold wins, and only one move starts per tick.
3. A move that can never start, because an earlier one always wins, stops the set from loading.
4. Time is counted in ticks or animation frames, never seconds.
5. All state of the moves lives in the engine and is cleared when a set is switched.
6. Mistakes in a set are named with the move and its line.

## A move

Its kind is the function that makes it: `cut`, `leap`, `roll`, `glide`, `spin`, `dive`, `charge`, `parry` or `putAway`.
`when` lists the conditions. A number in brackets is an animation frame with something that happens on it.

## Plan

1. `stagekit_moves.luau`, `conditions`, `check`: writing and checking a set. Tested without the game.
2. `buttons`, `chooser`: the reading of the buttons and the choice of the move. Tested without the game.
3. The kinds, moved from `advanced-combat` with their numbers turned into settings.
4. `sets/sword.luau` with today's numbers. Compared tick by tick with the recordings in `tests/advanced-combat/moves/baseline`.
5. Button prompts that name what the button does.
6. A second set and switching, played in the game.
