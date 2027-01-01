/**
 * @file
 * @brief Search for stored covers that the server no longer uses.
 */
#pragma once

namespace subdromos::core {
struct AppState;

/**
 * @brief Deletes the covers of AppState::cover_store that the server no longer uses, because the item was removed or
 * its cover replaced. To be called on every frame while logged in.
 *
 * Runs in the background once per CoverStore::check_interval. As names of files cannot be converted back to
 * identifiers, the lists of the server are requested until all files are found in them. Nothing is deleted if a
 * request fails. Has no effect if AppState::store_covers is not set. Main thread only.
 * @param state Application state.
 */
void update_stored_covers(AppState &state);
}
