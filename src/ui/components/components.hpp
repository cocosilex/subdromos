/**
 * @file
 * @brief Persistent parts of the window.
 */
#pragma once

#include "core/state.hpp"

namespace subdromos::ui::components {
inline constexpr float sidebar_collapsed_width = 68.0f; ///< Width of the sidebar when it only displays icons.
inline constexpr float sidebar_expanded_width = 220.0f; ///< Width of the sidebar with its labels.

/**
     * @brief Draws the navigation sidebar. The labels fade out as it gets narrower.
     * @param state Application state.
     * @param width Width, from sidebar_collapsed_width to sidebar_expanded_width.
     * @param height Height, in the format of ImGui::BeginChild().
     */
void render_sidebar(core::AppState &state, float width, float height);
/**
     * @brief Draws the back and forward buttons in the top right corner of the current page. Must be called at the end
     * of its window, as it moves the cursor.
     * @param state Application state.
     */
void render_history_buttons(core::AppState &state);
/**
     * @brief Draws the panel listing the play queue, where tracks can be played and the queue cleared.
     * @param state Application state.
     * @param width Panel width.
     * @param height Child window height, negative values leave room below.
     */
void render_queue(core::AppState &state, float width, float height);
/**
     * @brief Draws the panel with the lyrics of the current track, which follow playback if synchronized.
     * @param state Application state.
     * @param width Panel width.
     * @param height Child window height, negative values leave room below.
     */
void render_lyrics(core::AppState &state, float width, float height);
/**
     * @brief Draws the player bar.
     * @param state Application state.
     * @param width Width of the bar.
     * @param height Height of the bar.
     */
void render_player(core::AppState &state, float width, float height);
}
