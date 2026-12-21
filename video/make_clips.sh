#!/bin/zsh
# Simulates the seven drops of the film and renders their frames into video/clips/. Run from the project root.
set -e
export POS_DRIFT=0.15 POS_DRIFT_T=1.5 POS_TOP=640
WIDE=(128 161 186 194 199 204 206 128 161 186 194 199 204 206)
C18=(44 152 158 189 194 205 206 44 152 158 189 194 205 206)
mkdir -p video/dumps
drop() {  # name, grid, water, bowl...
  local name=$1 h=$2 water=$3; shift 3
  POS_WATER=$water ./solve3d "$@" 0 0 24 1.06 $h 0.7 1 video/dumps/$name.bin 0.007 > /dev/null
}
drop coarse 6 100 $WIDE & drop mid 4.5 100 $WIDE & drop fine 3.75 100 $WIDE & drop c18 4.5 100 $C18 &
drop d70 4.5 70 $WIDE & drop d40 4.5 40 $WIDE & drop d20 4.5 20 $WIDE & wait
clip() {  # name, dump, width, scale
  mkdir -p video/clips/$1
  ./render video/dumps/$2.bin $3 760 $4 14 1 video/clips/$1/stats.txt | ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgb24 -s ${3}x760 -r 30 -i - -q:v 2 video/clips/$1/f_%04d.jpg
}
for n in coarse mid fine c18 d70 d40 d20; do clip $n $n 560 1.2; done
clip hero mid 876 1.45
