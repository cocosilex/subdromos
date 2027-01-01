/**
 * @file
 * @brief Playlist pages.
 */

#include "core/library/library.hpp"
#include "core/state.hpp"
#include "ui/components/library_widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/views/views.hpp"

#include "imgui.h"

#include <chrono>

namespace subdromos::ui::views {

void render_playlists(core::AppState &state) {
    core::RemoteList<core::Collection> &playlists = state.library.playlists;

    // Playlists change more often than the rest, so they are also refreshed whenever the page is opened.
    if(ImGui::IsWindowAppearing()) playlists.next_refresh = std::chrono::steady_clock::time_point::min();
    core::update_playlists(state);

    components::page_title(state, "Playlists");
    components::play_error(state);
    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    components::collection_grid(state, playlists.items);
    if(components::list_status(state, playlists.items.empty(), !playlists.complete, playlists.error, icons::ListMusic,
                               "No playlists on this server")) {
        playlists.error.clear(); // The load resumes on the next frame
    }
}

void render_playlist(core::AppState &state) {
    components::collection_page(state, state.library.opened_playlist, "Playlists", core::View::Playlists);
}

}
