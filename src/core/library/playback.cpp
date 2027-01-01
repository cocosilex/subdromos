/**
 * @file
 * @brief Playback of collections and songs.
 */

#include "library.hpp"
#include "net/requests.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <random>

namespace subdromos::core {
void play_collection(AppState &state, const CollectionRef &ref) {
    state.library.starting = ref;
    state.library.play_error.clear();

    net::fetch_songs(state, ref, [ref](AppState &app, std::vector<Song> songs, std::size_t, const std::string &error) {
        // Another collection was started in the meantime.
        if(app.library.starting != ref) return;

        app.library.starting.reset();
        if(!error.empty()) {
            app.library.play_error = error;
        } else if(songs.empty()) {
            app.library.play_error = "There are no songs in it";
        } else {
            play_songs(app, songs);
        }
    });
}

void play_songs(AppState &state, const std::vector<Song> &songs, std::optional<std::size_t> start_index) {
    if(songs.empty()) return;

    // Cancels any play_collection call still waiting for its response.
    state.library.starting.reset();
    state.library.play_error.clear();

    std::vector<audio::Track> tracks;
    tracks.reserve(songs.size());
    for(const Song &song : songs) tracks.push_back(song.track);
    state.music_player.set_queue(std::move(tracks), start_index);
}

void shuffle_songs(AppState &state, std::vector<Song> songs) {
    std::mt19937 generator(std::random_device{}());
    std::shuffle(songs.begin(), songs.end(), generator);
    play_songs(state, songs);
}

void play_opened_artist(AppState &state, bool shuffled) {
    const OpenedArtist &artist = state.library.opened_artist;
    if(artist.albums.empty()) return;

    /** @brief Songs received so far. Only accessed by the callbacks, which all run on the main thread. */
    struct Pending {
        std::vector<std::vector<Song>> albums; ///< Songs of each album, as responses may arrive in any order.
        std::size_t remaining; ///< Number of albums still loading.
        std::string error; ///< Error of the last album that failed.
    };
    const std::size_t count = artist.albums.size();
    const auto pending = std::make_shared<Pending>(Pending{std::vector<std::vector<Song>>(count), count, {}});

    const CollectionRef ref = artist.info.ref;
    state.library.starting = ref;
    state.library.play_error.clear();

    state.library.starting_shuffled = shuffled;

    // The API has no endpoint returning all songs of an artist.
    for(std::size_t i = 0; i < count; ++i) {
        net::fetch_songs(state, artist.albums[i].ref,
                         [ref, pending, shuffled, i](AppState &app, std::vector<Song> received, std::size_t,
                                                     const std::string &error) {
                             if(!error.empty()) pending->error = error;
                             pending->albums[i] = std::move(received);
                             // Another collection may have been started in the meantime.
                             if(--pending->remaining > 0 || app.library.starting != ref) return;

                             std::vector<Song> songs;
                             for(std::vector<Song> &album : pending->albums) {
                                 std::move(album.begin(), album.end(), std::back_inserter(songs));
                             }

                             app.library.starting.reset();
                             if(songs.empty()) {
                                 app.library.play_error =
                                     pending->error.empty() ? "There are no songs in it" : pending->error;
                             } else if(shuffled) {
                                 shuffle_songs(app, std::move(songs));
                             } else {
                                 play_songs(app, songs);
                             }
                         });
    }
}
}
