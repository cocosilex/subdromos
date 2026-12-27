/**
 * @file
 * @brief Song page.
 */

#include "core/library.hpp"
#include "core/state.hpp"
#include "ui/components/library_widgets.hpp"
#include "ui/icons.hpp"
#include "ui/views/views.hpp"

#include "imgui.h"

namespace subdromos::ui::views {

void render_songs(core::AppState &state) {
    core::RemoteList<core::Song> &songs = state.library.songs;
    core::update_songs(state);

    components::page_title(state, "Songs");
    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    components::song_list(state, songs.items, false);
    if(components::list_status(state, songs.items.empty(), !songs.complete, songs.error, icons::Music,
                               "No songs on this server")) {
        songs.error.clear(); // The load resumes on the next frame
    }
}

}
