/**
 * @file
 * @brief Components shared by the library pages.
 */
#pragma once

#include "core/library/library.hpp"
#include "core/state.hpp"

#include <cstddef>
#include <string>
#include <vector>

// Components shared by the library pages: albums, artists, songs and playlists.
namespace subdromos::ui::components {
/**
     * @brief Draws the title of a page.
     * @param state Application state.
     * @param title Text.
     */
void page_title(const core::AppState &state, const char *title);

/**
     * @brief Draws the number of items received so far, next to the title drawn just before. Draws nothing if there
     * are none yet, as list_status() then shows a loading indicator.
     * @param state Application state.
     * @param count Number of items received.
     */
void loading_progress(const core::AppState &state, std::size_t count);

/**
     * @brief Displays the error of the last core::play_collection() call, if any.
     * @param state Application state.
     */
void play_error(const core::AppState &state);

/**
     * @brief Draws a grid of cards. Clicking a card opens it, and its play button starts playback. Artists
     * have no play button.
     * @param state Application state.
     * @param collections Items to display.
     */
void collection_grid(core::AppState &state, const std::vector<core::Collection> &collections);

/**
     * @brief Draws the page of an album or playlist.
     * @param state Application state.
     * @param opened Collection to display.
     * @param back_label Label of the back button.
     * @param back_view Page opened by the back button.
     */
void collection_page(core::AppState &state, const core::OpenedCollection &opened, const char *back_label,
                     core::View back_view);

/**
     * @brief Draws the page of an artist, with a grid of their albums.
     * @param state Application state.
     * @param opened Artist to display, its scroll_to_top flag is consumed.
     */
void artist_page(core::AppState &state, core::OpenedArtist &opened);

/**
     * @brief Draws songs with cover and album. Clicking a song plays the list from that position.
     * @param state Application state.
     * @param songs Songs to display.
     * @param numbered Whether to show the position of each song.
     */
void song_list(core::AppState &state, const std::vector<core::Song> &songs, bool numbered);

/**
     * @brief Draws the status below a list or in its place: error, loading indicator or empty message.
     * @param state Application state.
     * @param empty Whether the list is empty.
     * @param loading Whether it is loading.
     * @param error Error message, empty if none.
     * @param icon Icon shown with the empty message.
     * @param empty_message Text shown when there is nothing to display.
     * @return true when the retry button is clicked.
     */
bool list_status(core::AppState &state, bool empty, bool loading, const std::string &error, const char *icon,
                 const char *empty_message);
}
