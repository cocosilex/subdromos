/**
 * @file
 * @brief Artist pages.
 */

#include "core/library/library.hpp"
#include "core/state.hpp"
#include "ui/components/library_widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/views/views.hpp"

#include "imgui.h"

namespace subdromos::ui::views {

void render_artists(core::AppState &state) {
    core::RemoteList<core::Collection> &artists = state.library.artists;
    core::update_artists(state);

    components::page_title(state, "Artists");
    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    components::collection_grid(state, artists.items);
    if(components::list_status(state, artists.items.empty(), !artists.complete, artists.error, icons::User,
                               "No artists on this server")) {
        artists.error.clear(); // The load resumes on the next frame
    }
}

void render_artist(core::AppState &state) { components::artist_page(state, state.library.opened_artist); }

}
