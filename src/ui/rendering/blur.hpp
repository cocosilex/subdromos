/**
 * @file
 * @brief Image blur.
 */
#pragma once

namespace subdromos::ui {

/**
 * @brief Blurs an image in place with three box blurs, which approximate a Gaussian blur. The edges are
 * extended outwards. The duration does not depend on the radius. Thread-safe.
 * @param pixels RGBA data.
 * @param width In pixels.
 * @param height In pixels.
 * @param radius Radius of each box, in pixels. Nothing happens if it is less than 1.
 */
void blur_image(unsigned char *pixels, int width, int height, int radius);
}
