/**
 * @file
 * @brief Application icon, embedded as PNG files that assets/icons/render.sh renders from the SVG.
 */
#pragma once

#include <memory>

namespace subdromos::ui::app_icon {

constexpr int logo_size = 64; ///< Width and height of the sidebar logo, twice its displayed size.
constexpr int window_size = 256; ///< Width and height of the window icon.

/** @brief Square RGBA pixels, without premultiplied alpha. */
using Pixels = std::unique_ptr<unsigned char, void (*)(void *)>;

/**
 * @brief Decodes the sidebar logo.
 * @return logo_size * logo_size pixels.
 * @throws std::runtime_error if decoding fails.
 */
Pixels logo();

/**
 * @brief Decodes the window icon.
 * @return window_size * window_size pixels.
 * @throws std::runtime_error if decoding fails.
 */
Pixels window_icon();

}
