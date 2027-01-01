/**
 * @file
 * @brief Song page.
 */

#include "core/library/library.hpp"
#include "core/state.hpp"
#include "ui/components/library_widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/views/views.hpp"

#include "imgui.h"

namespace subdromos::ui::views {

void render_songs(core::AppState &state) {
    core::RemoteList<core::Song> &songs = state.library.songs;
    core::update_songs(state);

    components::page_title(state, "Songs");
    if(!songs.complete && songs.error.empty()) components::loading_progress(state, songs.items.size());
    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    // Above the list, as an error may occur after thousands of items.
    if(components::list_status(state, songs.items.empty(), !songs.complete, songs.error, icons::Music,
                               "No songs on this server")) {
        songs.error.clear(); // The load resumes on the next frame
    }
    components::song_list(state, songs.items, false);
}

}
