/**
 * @file
 * @brief Implementation of the application icon decoding.
 */

#include "ui/style/app_icon.hpp"
#include "app_icon_256.hpp"
#include "app_icon_64.hpp"

#include <stb_image.h>

#include <cstddef>
#include <stdexcept>

namespace subdromos::ui::app_icon {
namespace {
/**
 * @brief Decodes an embedded PNG.
 * @param png File content.
 * @param length Size of the file in bytes.
 * @param size Expected width and height.
 * @return The pixels.
 * @throws std::runtime_error if decoding fails or the image does not have the expected size.
 */
Pixels decode(const unsigned char *png, std::size_t length, int size) {
    int width = 0, height = 0, channels = 0;
    Pixels pixels(stbi_load_from_memory(png, static_cast<int>(length), &width, &height, &channels, 4), stbi_image_free);
    if(!pixels || width != size || height != size) {
        throw std::runtime_error("Cannot decode the application icon");
    }
    return pixels;
}
}

Pixels logo() { return decode(app_icon_64_png, sizeof(app_icon_64_png), logo_size); }

Pixels window_icon() { return decode(app_icon_256_png, sizeof(app_icon_256_png), window_size); }

}
