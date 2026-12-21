#!/bin/zsh
# Builds poseidon-3d.mp4 from the clips and the CSV files. Run from the project root after analyze.py and make_clips.sh.
set -e
cd video
python3 build_data.py > /dev/null
rm -rf frames
node capture.mjs film.html 900 frames 0
ffmpeg -hide_banner -loglevel error -y -framerate 30 -i frames/f_%05d.jpg -c:v libx264 -pix_fmt yuv420p -crf 17 -preset slow -movflags +faststart ../poseidon-3d.mp4
