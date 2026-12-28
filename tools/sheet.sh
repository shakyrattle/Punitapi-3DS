#!/bin/sh
# sheet.sh DIR COLSxROWS OUT.png - contact sheet of harness frames
ffmpeg -v error -y -framerate 1 -pattern_type glob -i "$1/*.ppm" -vf "scale=iw*3/2:ih*3/2:flags=neighbor,tile=$2:padding=4:color=gray" -frames:v 1 "$3"
