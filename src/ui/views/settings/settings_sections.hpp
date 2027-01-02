/**
 * @file
 * @brief Sections of the settings page, each drawn below the tabs. Main thread only.
 */
#pragma once

#include "core/state.hpp"

namespace subdromos::ui::views::settings {
/**
 * @brief Draws the theme and layout settings.
 * @param state Application state.
 */
void render_appearance(core::AppState &state);

/**
 * @brief Draws the connected user and server, with the log out button, then the storage settings.
 * @param state Application state.
 */
void render_system(core::AppState &state);

/**
 * @brief Draws the keyboard shortcuts, with one card per group.
 * @param state Application state.
 */
void render_shortcuts(const core::AppState &state);

/**
 * @brief Draws the project links and credits.
 * @param state Application state.
 */
void render_about(core::AppState &state);
}
