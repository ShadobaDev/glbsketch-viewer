#!/bin/sh
# Makes icon.png and icon.ico of icon-source.png, with ImageMagick 7: sh icons/make.sh
# The source has no transparency: a grey checkerboard is drawn where there should be some. It is cut away here.
# What is made on the way stays in build/icon/.
set -e
cd "$(dirname "$0")"
work=../build/icon
mkdir -p "$work"

# What may be the checkerboard: bright, and hardly coloured.
magick icon-source.png -separate -evaluate-sequence Max "$work/most.png"
magick icon-source.png -separate -evaluate-sequence Min "$work/least.png"
magick "$work/most.png" "$work/least.png" -compose Difference -composite -threshold 7% -negate "$work/grey.png"
magick "$work/most.png" -threshold 50% "$work/grey.png" -compose Multiply -composite "$work/maybe.png"

# What is: all of it that joins a corner, or one of the places inside the ring.
magick "$work/maybe.png" -type TrueColor -fill red -draw 'color 2,2 floodfill' -draw 'color 200,420 floodfill' -draw 'color 640,106 floodfill' \
    -draw 'color 960,300 floodfill' -draw 'color 950,850 floodfill' -draw 'color 215,800 floodfill' \
    -fill black +opaque red -fill white -opaque red -colorspace Gray "$work/ground.png"

# A little more goes, as the edge has some of the ground in it; then it is made square round what is left.
magick "$work/ground.png" -morphology Dilate Disk:1.5 -negate -blur 0x0.7 "$work/alpha.png"
magick icon-source.png "$work/alpha.png" -alpha off -compose CopyOpacity -composite -trim +repage "$work/cut.png"
side=$(magick "$work/cut.png" -format '%[fx:max(w,h)]' info:)
magick "$work/cut.png" -background none -gravity center -extent "${side}x$side" -strip "$work/square.png"

magick "$work/square.png" -resize 512x512 icon.png
for size in 16 24 32 48 64 128 256; do
    magick "$work/square.png" -resize "${size}x$size" "$work/$size.png"
done
magick "$work/16.png" "$work/24.png" "$work/32.png" "$work/48.png" "$work/64.png" "$work/128.png" "$work/256.png" \
    -type TrueColorAlpha icon.ico # or the smallest gets hard edges
