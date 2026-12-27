#!/bin/sh
# Renders subdromos-icon.svg to the PNG files embedded in the application. Needs rsvg-convert (librsvg).
# Run it after changing the SVG and commit the results.
set -eu
cd "$(dirname "$0")"
for size in 64 256; do
    rsvg-convert -w "$size" -h "$size" subdromos-icon.svg -o "subdromos-icon-$size.png"
done
