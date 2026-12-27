/**
 * @file
 * @brief Full pages of the application.
 */
#pragma once

#include "core/state.hpp"

namespace subdromos::ui::views {
/**
     * @brief Draws the login form.
     * @param state Application state.
     */
void render_login(core::AppState &state);
/**
     * @brief Draws the album grid.
     * @param state Application state.
     */
void render_albums(core::AppState &state);
/**
     * @brief Draws the opened album.
     * @param state Application state.
     */
void render_album(core::AppState &state);
/**
     * @brief Draws the artist grid.
     * @param state Application state.
     */
void render_artists(core::AppState &state);
/**
     * @brief Draws the opened artist.
     * @param state Application state.
     */
void render_artist(core::AppState &state);
/**
     * @brief Draws the song list.
     * @param state Application state.
     */
void render_songs(core::AppState &state);
/**
     * @brief Draws the playlist grid.
     * @param state Application state.
     */
void render_playlists(core::AppState &state);
/**
     * @brief Draws the opened playlist.
     * @param state Application state.
     */
void render_playlist(core::AppState &state);
/**
     * @brief Draws the settings page.
     * @param state Application state.
     */
void render_settings(core::AppState &state);
}
