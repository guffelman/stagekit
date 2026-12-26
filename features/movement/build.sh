#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
game="${COURAGE:?set COURAGE to your Courage Rebirthed folder}"
luau="$game/pc/external/petrichor/vendor/luau"
wasm_clang="${WASM_CLANG:-/opt/homebrew/opt/llvm/bin/clang++}"
translator="${WASM2LUAU:-.cache/wasm2luau}"
core=(body/math.cpp body/ragdoll.cpp body/body.cpp body/exports.cpp)
flags=(-std=c++20 -O2 -Wall -Wextra -Werror -fno-exceptions -ffp-contract=off)
translated=stagekit_movement/body/wasm.luau

mkdir -p native/macos .cache
clang++ "${flags[@]}" -dynamiclib -undefined dynamic_lookup -mmacosx-version-min=13.0 \
    '-DLUA_API=extern "C"' -isystem "$luau/VM/include" -isystem "$luau/Common/include" \
    "${core[@]}" body/module.cpp -o native/macos/libbody.dylib
"$wasm_clang" --target=wasm32 "${flags[@]}" -mno-bulk-memory -nostdlib -fno-builtin \
    -Wl,--no-entry -Wl,-z,stack-size=16384 "${core[@]}" -o .cache/body.wasm
{
    echo '--!optimize 2'
    echo 'local Vector3 = { new = vector.create }'
    echo 'local math_sqrt = math.sqrt'
    echo 'local function rt_neg_f32(x) return -x end'
    "$translator" .cache/body.wasm | sed 1d
} > "$translated"
