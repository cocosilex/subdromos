/**
 * @file
 * @brief Implementation of the requests to the server.
 */

#include "requests.hpp"
#include "core/storage/credentials.hpp"

#include <mutex>

namespace subdromos::net {
namespace {
constexpr std::size_t albums_per_page = 500; ///< Maximum allowed by the API.
constexpr std::size_t songs_per_page = 1000; ///< Page size for songs.
}

void login(core::AppState &state) {
    state.creds.server_url = normalize_server_url(state.creds.server_url, state.creds.force_https);
    if(state.creds.server_url.empty() || state.creds.username.empty() || state.creds.password.empty()) {
        state.error_message = "All fields are required.";
        return;
    }

    SubsonicSession candidate_session(state.creds.server_url, state.creds.username, state.creds.password);
    state.is_authenticating = true;

    state.threadpool.enqueue([&state, session = std::move(candidate_session)](SubsonicClient &client) {
        std::string error;
        const bool ok = client.ping(session.build_url("ping.view"), error);

        core::push_event(state, [ok, error, session](core::AppState &app) {
            app.is_authenticating = false;

            if(!ok) {
                app.error_message = error;
                return;
            }

            {
                std::lock_guard s_lock(app.session_mut);
                app.session = session;
            }

            app.current_view = core::View::Albums;
            core::save_credentials(app.creds, core::default_credentials_path());
            app.creds.wipe();
        });
    });
}

std::string build_url(core::AppState &state, const std::string &endpoint, const QueryParams &params) {
    std::lock_guard lock(state.session_mut);
    return state.session.build_url(endpoint, params);
}

std::string albums_url(core::AppState &state, std::size_t offset) {
    return build_url(state, "getAlbumList2.view",
                     {
                         {"type", "alphabeticalByName"},
                         {"size", std::to_string(albums_per_page)},
                         {"offset", std::to_string(offset)},
                     });
}

std::string songs_url(core::AppState &state, std::size_t offset) {
    // The API has no endpoint to list songs, but OpenSubsonic requires an empty query to return them all.
    return build_url(state, "search3.view",
                     {
                         {"query", ""},
                         {"artistCount", "0"},
                         {"albumCount", "0"},
                         {"songCount", std::to_string(songs_per_page)},
                         {"songOffset", std::to_string(offset)},
                     });
}

void fetch_songs(
    core::AppState &state, const core::CollectionRef &ref,
    std::function<void(core::AppState &, std::vector<core::Song>, std::size_t, const std::string &)> done) {
    const bool album = ref.kind == core::CollectionKind::Album;
    fetch_list<core::Song>(state, build_url(state, album ? "getAlbum.view" : "getPlaylist.view", {{"id", ref.id}}),
                           album ? "album" : "playlist", album ? "song" : "entry", core::parsing::parse_song,
                           std::move(done));
}
}
