/**
 * @file
 * @brief Implementation of the image blur.
 */

#include "ui/rendering/blur.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace subdromos::ui {
namespace {
/**
 * @brief Blurs one row or column with a moving average.
 * @param pixels First pixel of the line, in RGBA format.
 * @param count Number of pixels.
 * @param stride Distance between two pixels of the line, in bytes.
 * @param radius Radius of the box.
 * @param line Temporary storage for a copy of the line.
 */
void blur_line(unsigned char *pixels, int count, std::size_t stride, int radius, std::vector<unsigned char> &line) {
    line.resize(static_cast<std::size_t>(count));
    const int size = radius * 2 + 1;
    for(std::size_t channel = 0; channel < 4; ++channel) {
        for(int i = 0; i < count; ++i) {
            line[static_cast<std::size_t>(i)] = pixels[static_cast<std::size_t>(i) * stride + channel];
        }
        const auto at = [&](int i) {
            return static_cast<int>(line[static_cast<std::size_t>(std::clamp(i, 0, count - 1))]);
        };

        int sum = 0;
        for(int i = -radius; i <= radius; ++i) sum += at(i);
        for(int i = 0; i < count; ++i) {
            pixels[static_cast<std::size_t>(i) * stride + channel] = static_cast<unsigned char>((sum + radius) / size);
            sum += at(i + radius + 1) - at(i - radius);
        }
    }
}
}

void blur_image(unsigned char *pixels, int width, int height, int radius) {
    if(radius < 1 || width < 1 || height < 1) return;

    std::vector<unsigned char> line;
    const std::size_t row = static_cast<std::size_t>(width) * 4;
    for(int pass = 0; pass < 3; ++pass) {
        for(int y = 0; y < height; ++y) blur_line(pixels + static_cast<std::size_t>(y) * row, width, 4, radius, line);
        for(int x = 0; x < width; ++x) blur_line(pixels + static_cast<std::size_t>(x) * 4, height, row, radius, line);
    }
}
}
