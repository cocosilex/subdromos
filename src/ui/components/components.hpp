/**
 * @file
 * @brief Persistent parts of the window.
 */
#pragma once

#include "core/state.hpp"

namespace subdromos::ui::components {
/**
     * @brief Draws the navigation sidebar and theme toggle. Clicking the logo reduces it to icons.
     * @param state Application state.
     * @param height Child window height, negative values leave room below.
     */
void render_sidebar(core::AppState &state, float height);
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
     * @param height Height of the bar.
     */
void render_player(core::AppState &state, float height);
}
