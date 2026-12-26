#!/bin/zsh
set -e
if [[ $# -lt 3 ]]; then
  print -u2 "usage: build.sh DISC MOVES_FOLDER CLIPS_FOLDER"
  print -u2 "MOVES_FOLDER has moves.json, and sources/ with ual1.glb, ual2.glb, 100style/ and mesh2motion/"
  exit 2
fi
here=${0:A:h}
kit=${here:h:h:h:h}
disc=${1:A}
moves=${2:A}
clips=${3:A}
sources=${SOURCES:-$moves/sources}
work=${WORK:-$kit/.cache/link_moves}
native=${STAGEKIT_BUILD:-$kit/build/native}
blender=${STAGEKIT_BLENDER:-/opt/homebrew/bin/blender}

mkdir -p $clips $work
cmake --build $native --target stagekit_read_steps stagekit_fit_moves stagekit_open_in_blender

steps=($(python3 -c 'import json, sys
strides = json.load(open(sys.argv[1]))["strides"]
print(*dict.fromkeys(spec.get("as", name) for name, spec in strides.items()))' $moves/moves.json))
$native/stagekit_read_steps $disc $work/steps.txt $steps
$blender -b --python-exit-code 1 -P $here/make_moves.py -- $moves/moves.json $sources $work/steps.txt $work/moves.glb | grep -E 'steps match|moves in'
$native/stagekit_fit_moves $disc $work/moves.glb $clips
rm -f $work/link.blend $work/polished.blend $work/polished.glb
$native/stagekit_open_in_blender $disc $clips $work/link.blend
$blender -b $work/link.blend --python-exit-code 1 -P $here/polish.py -- $moves/moves.json $work/polished.blend > $work/polish.log
$blender -b $work/polished.blend --python-exit-code 1 -P $here/export_moves.py -- $work/polished.glb > $work/export.log 2>&1
$native/stagekit_fit_moves $disc $work/polished.glb $clips
