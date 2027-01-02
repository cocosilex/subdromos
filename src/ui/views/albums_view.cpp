/**
 * @file
 * @brief Album pages.
 */

#include "core/library/library.hpp"
#include "core/state.hpp"
#include "ui/components/library_widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/views/views.hpp"

#include "imgui.h"

namespace subdromos::ui::views {

void render_albums(core::AppState &state) {
    core::RemoteList<core::Collection> &albums = state.library.albums;
    core::update_albums(state);

    components::page_title(state, "Albums");
    if(!albums.complete && albums.error.empty()) components::loading_progress(state, albums.items.size());
    components::play_error(state);
    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    // Above the list, as an error may occur after thousands of items.
    if(components::list_status(state, albums.items.empty(), !albums.complete, albums.error, icons::Disc,
                               "No albums on this server")) {
        albums.error.clear(); // The load resumes on the next frame
    }
    components::collection_grid(state, albums.items);
}

void render_album(core::AppState &state) { components::collection_page(state, state.library.opened_album); }

}
