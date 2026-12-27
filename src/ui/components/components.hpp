/**
 * @file
 * @brief Persistent parts of the window.
 */
#pragma once

#include "core/state.hpp"

namespace subdromos::ui::components {
/**
     * @brief Draws the navigation sidebar and theme toggle.
     * @param state Application state.
     * @param height Child window height, negative values leave room below.
     */
void render_sidebar(core::AppState &state, float height);
/**
     * @brief Draws the player bar.
     * @param state Application state.
     * @param height Height of the bar.
     */
void render_player(core::AppState &state, float height);
}
