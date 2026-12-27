/**
 * @file
 * @brief Shared drawing functions.
 */
#pragma once

#include "core/state.hpp"
#include "imgui.h"

#include <string>

namespace subdromos::ui::components {
/** @brief Formatted duration, stored without allocation. */
struct TimeText {
    char text[16]; ///< Null-terminated string.
};

/**
     * @brief Formats a duration as m:ss or h:mm:ss.
     * @param seconds Duration, negative values are treated as 0.
     * @return The text.
     */
TimeText format_time(float seconds);

/**
     * @brief Draws an icon centered on a point.
     * @param state Application state.
     * @param icon Icon glyph.
     * @param center Center on screen.
     * @param size Font size.
     * @param color Color.
     */
void draw_icon(const core::AppState &state, const char *icon, ImVec2 center, float size, ImU32 color);

/**
     * @brief Draws a play triangle.
     * @param center Center on screen.
     * @param color Color.
     */
void draw_play_symbol(ImVec2 center, ImU32 color);

/**
     * @brief Draws equalizer bars marking the current track.
     * @param center Center on screen.
     * @param color Color.
     * @param animated Moves the bars, otherwise they rest at a low height.
     */
void draw_playing_bars(ImVec2 center, ImU32 color, bool animated);

/**
     * @brief Draws square cover art, or an icon if no image is available.
     *
     * Must be called on every frame while visible.
     * @param state Application state.
     * @param cover_art Cover art identifier.
     * @param fallback_icon Icon shown without an image.
     * @param pos Top left corner.
     * @param size Side length.
     * @param rounding Corner radius, size / 2 produces a circle.
     */
void draw_cover(core::AppState &state, const std::string &cover_art, const char *fallback_icon, ImVec2 pos, float size,
                float rounding);

/**
     * @brief Fills a rectangle with blurred cover art, cropped to its proportions. Draws nothing until the
     * image is available. Must be called on every frame while visible.
     * @param state Application state.
     * @param cover_art Cover art identifier.
     * @param min Top left corner.
     * @param max Bottom right corner.
     * @param opacity From 0 to 1.
     * @return true if the image is available.
     */
bool draw_blurred_cover(core::AppState &state, const std::string &cover_art, ImVec2 min, ImVec2 max, float opacity);

/**
     * @brief Draws a large icon above a message, in the middle of the current window. Used for empty panels.
     * @param state Application state.
     * @param icon Icon from ui/icons.hpp.
     * @param message Text, on a single line.
     */
void draw_empty_message(const core::AppState &state, const char *icon, const char *message);

/**
     * @brief Draws a rotating loading indicator.
     * @param state Application state.
     * @param center Center on screen.
     * @param size Font size.
     * @param color Color.
     */
void draw_spinner(const core::AppState &state, ImVec2 center, float size, ImU32 color);

/**
     * @brief Draws a single line of text, truncated with an ellipsis if too wide.
     * @param pos Top left corner.
     * @param max_width Available width.
     * @param size Font size.
     * @param color Color.
     * @param text Null-terminated string.
     */
void draw_text_ellipsis(ImVec2 pos, float max_width, float size, ImU32 color, const char *text);

/**
     * @brief Draws an icon button without background, highlighted when hovered.
     * @param state Application state.
     * @param id ImGui identifier.
     * @param icon Icon glyph.
     * @param size Side length of the clickable area.
     * @param icon_size Font size of the icon.
     * @return true when clicked.
     */
bool icon_button(const core::AppState &state, const char *id, const char *icon, float size, float icon_size);

/**
     * @brief Derives the colors from AppState::theme_options and applies them. Must be called after changing them.
     * Does not save the settings.
     * @param state Application state.
     */
void update_theme(core::AppState &state);

/**
     * @brief Returns the background color of the child window of a panel.
     * @param state Application state.
     * @return The color, transparent if draw_panel_glass() draws the background.
     */
ImVec4 panel_background(const core::AppState &state);

/**
     * @brief Blurs what is behind the current window and covers it with a translucent gradient, if the liquid glass
     * option is on. Must be called before drawing anything else in it.
     * @param state Application state.
     */
void draw_panel_glass(const core::AppState &state);

/**
     * @brief Scrolls the page if the last item was just selected with the keyboard and is behind the player bar.
     * @param state Application state.
     */
void reveal_focused_item(core::AppState &state);

/**
     * @brief Selects the dark or light theme, applies it and saves the settings.
     * @param state Application state.
     * @param dark Theme to use.
     */
void select_theme(core::AppState &state, bool dark);

/**
     * @brief Shows a tooltip while the last item is hovered.
     * @param text Null-terminated string.
     */
void item_tooltip(const char *text);

/**
     * @brief Draws a thin slider.
     *
     * Its release can be detected with ImGui::IsItemDeactivated() immediately afterwards.
     * @param state Application state.
     * @param id ImGui identifier.
     * @param[in,out] value From 0 to 1.
     * @param width Width.
     * @return true while being dragged.
     */
bool slim_slider(const core::AppState &state, const char *id, float &value, float width);
}
