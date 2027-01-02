/**
 * @file
 * @brief Cards and rows shared by the sections of the settings page.
 */
#pragma once

#include "core/state.hpp"
#include "ui/style/theme.hpp"

#include "imgui.h"

#include <cstddef>
#include <vector>

namespace subdromos::ui::views::settings {
inline constexpr float row_height = 64.0f; ///< Height of a setting or link.
inline constexpr float row_padding = 18.0f; ///< Space between the border of a card and its content.
inline constexpr ImVec4 danger_color = theme::color_from_hex(0xef4444); ///< Red accent, for buttons that delete data.

/**
 * @brief Returns the width of the cards.
 * @return Width in pixels.
 */
float card_width();

/**
 * @brief Draws the heading of a group of rows.
 * @param state Application state.
 * @param text Heading.
 */
void render_heading(const core::AppState &state, const char *text);

/**
 * @brief Draws the background of a card with separators. The rows are drawn over it, without spacing.
 * @param state Application state.
 * @param heights Height of each row.
 */
void draw_card(const core::AppState &state, const std::vector<float> &heights);

/**
 * @brief Draws the background of a card whose rows have the same height.
 * @param state Application state.
 * @param rows Number of rows.
 * @param height Height of a row.
 */
void draw_card(const core::AppState &state, std::size_t rows, float height);

/**
 * @brief Highlights a hovered row inside its card.
 * @param state Application state.
 * @param pos Top left corner of the row.
 * @param width Width of the row.
 */
void draw_row_highlight(const core::AppState &state, ImVec2 pos, float width);

/**
 * @brief Draws the title and description of a row.
 * @param state Application state.
 * @param pos Top left corner of the text area.
 * @param width Available width.
 * @param title First line.
 * @param description Second line.
 */
void draw_row_text(const core::AppState &state, ImVec2 pos, float width, const char *title, const char *description);

/**
 * @brief Draws a row that turns a setting on or off. The entire row can be clicked.
 * @param state Application state.
 * @param title Name of the setting, also used as identifier.
 * @param description Effect of the setting.
 * @param enabled Current value.
 * @return true when clicked.
 */
bool switch_row(core::AppState &state, const char *title, const char *description, bool enabled);
}
