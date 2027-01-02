/**
 * @file
 * @brief Fonts, text sizes and color palettes.
 */
#pragma once

#include "imgui.h"
#include <optional>
#include <stdint.h>

namespace subdromos::ui::theme {

/** @brief Fonts loaded by the window. */
struct Fonts {
    ImFont *regular = nullptr; ///< Text font.
    ImFont *bold = nullptr; ///< Font of the lyrics.
    ImFont *icons = nullptr; ///< Icon font, see ui/style/icons.hpp.
};

/**
 * @name Font sizes, to be passed to ImGui::PushFont(nullptr, size). The fonts are scalable.
 * @{
 */
inline constexpr float text_small_size = 14.0f; ///< Secondary text.
inline constexpr float text_normal_size = 17.0f; ///< Body text.
inline constexpr float text_large_size = 21.0f; ///< Headings.
inline constexpr float text_title_size = 28.0f; ///< Page titles.
/** @} */

/**
 * @brief Converts a hexadecimal color.
 * @param hex Color as 0xRRGGBB.
 * @param alpha Opacity from 0 to 1.
 * @return The color.
 */
constexpr ImVec4 color_from_hex(uint32_t hex, float alpha = 1.0f) {
    float r = static_cast<unsigned>((hex >> 16) & 0xFF) / 255.0f;
    float g = static_cast<unsigned>((hex >> 8) & 0xFF) / 255.0f;
    float b = static_cast<unsigned>(hex & 0xFF) / 255.0f;

    return ImVec4(r, g, b, alpha);
}

/** @brief Colors of a theme. */
struct Palette {
    ImVec4 root_bg; ///< Window background.
    ImVec4 sidebar_bg; ///< Sidebar and player bar.
    ImVec4 input_bg; ///< Input fields.

    ImVec4 card_bg; ///< Cards and popups.
    ImVec4 card_hover_bg; ///< Hovered items.

    ImVec4 accent; ///< Accent color.
    ImVec4 accent_hover; ///< Hovered accent.
    ImVec4 accent_active; ///< Pressed accent.
    ImVec4 on_accent; ///< Text and icons drawn over the accent color.

    ImVec4 text_important; ///< Titles.
    ImVec4 text_normal; ///< Body text.
    ImVec4 text_muted; ///< Secondary text.

    ImVec4 delimiter; ///< Separators and borders.
    ImVec4 slider_track; ///< Empty part of sliders.
    ImVec4 error; ///< Error messages.
};

// clang-format off
/** @brief Dark palette. */
inline constexpr Palette DarkTheme = {
    .root_bg = color_from_hex(0x0b1014),
    .sidebar_bg = color_from_hex(0x10171c),
    .input_bg = color_from_hex(0x0d1317),
    
    .card_bg = color_from_hex(0x162026),
    .card_hover_bg = color_from_hex(0xffffff, 0.07f),
    
    .accent = color_from_hex(0x2dd4bf),
    .accent_hover  = color_from_hex(0x5eead4),
    .accent_active = color_from_hex(0x14b8a6),
    .on_accent = color_from_hex(0x04211d),

    .text_important = color_from_hex(0xe8f1f2),
    .text_normal = color_from_hex(0xa9b8bd),
    .text_muted = color_from_hex(0x7d8e94),


    .delimiter = color_from_hex(0xffffff, 0.08f),
    .slider_track = color_from_hex(0xffffff, 0.14f),
    .error = color_from_hex(0xf87171)
};

/** @brief Light palette. */
inline constexpr Palette LightTheme = {
    .root_bg = color_from_hex(0xf5f8f8),
    .sidebar_bg = color_from_hex(0xe9efef),
    .input_bg = color_from_hex(0xffffff),
    
    .card_bg = color_from_hex(0xffffff),
    .card_hover_bg = color_from_hex(0x000000, 0.04f),
    
    .accent = color_from_hex(0x0f766e),
    .accent_hover  = color_from_hex(0x115e59),
    .accent_active = color_from_hex(0x134e4a),
    .on_accent = color_from_hex(0xffffff),

    .text_important = color_from_hex(0x10201f),
    .text_normal = color_from_hex(0x45585a),
    .text_muted = color_from_hex(0x5c6f72),


    .delimiter = color_from_hex(0x000000, 0.08f),
    .slider_track = color_from_hex(0x000000, 0.14f),
    .error = color_from_hex(0xdc2626)
};
// clang-format on

/** @brief Choices from which a palette is derived. */
struct Options {
    bool dark = true; ///< Dark or light theme.
    std::optional<ImVec4> accent; ///< Accent color, the original one if not set.
    std::optional<ImVec4> tint; ///< Color of the backgrounds, the original one if not set. Its brightness is ignored.
    bool glass = false; ///< Panels made of liquid glass, if available.
};

/**
 * @brief Derives a palette from the user's choices. The brightness of the colors is adjusted where necessary, so that
 * the text remains readable with any choice.
 * @param options Choices.
 * @return The palette.
 */
Palette make_palette(const Options &options);

/**
 * @brief Copies a palette into the global ImGui style. Must be called whenever the palette changes.
 * @param palette Palette to apply.
 */
void apply(const Palette &palette);

}
