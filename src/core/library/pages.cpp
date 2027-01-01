/**
 * @file
 * @brief Loading of the opened album, playlist or artist, and of the lyrics.
 */

#include "collation.hpp"
#include "library.hpp"
#include "net/requests.hpp"

#include <algorithm>

namespace subdromos::core {
namespace {
/**
 * @brief Displays the page of an artist and fetches their albums.
 * @param state Application state.
 * @param artist Artist to open.
 */
void open_artist(AppState &state, const Collection &artist) {
    OpenedArtist &opened = state.library.opened_artist;
    state.current_view = View::Artist;
    opened.scroll_to_top = true;
    const bool same = opened.info.ref == artist.ref;
    if(same && opened.loading) return;

    if(!same) opened.albums.clear();
    opened.info = artist;
    opened.loading = true;
    opened.error.clear();

    net::fetch_list<Collection>(
        state, net::build_url(state, "getArtist.view", {{"id", artist.ref.id}}), "artist", "album",
        parsing::parse_album,
        [ref = artist.ref](AppState &app, std::vector<Collection> albums, std::size_t, const std::string &error) {
            OpenedArtist &opened = app.library.opened_artist;
            // Another page was opened in the meantime.
            if(opened.info.ref != ref) return;

            opened.loading = false;
            if(error.empty()) {
                opened.albums = std::move(albums);
                sort_by_name(opened.albums, [](const Collection &album) -> const std::string & { return album.name; });
            } else if(opened.albums.empty()) {
                opened.error = error;
            }
        });
}
}

void open_collection(AppState &state, const Collection &collection) {
    if(collection.ref.kind == CollectionKind::Artist) {
        state.library.play_error.clear();
        open_artist(state, collection);
        return;
    }

    const bool album = collection.ref.kind == CollectionKind::Album;
    OpenedCollection Library::*member = album ? &Library::opened_album : &Library::opened_playlist;
    OpenedCollection &opened = state.library.*member;
    // The origin is preserved when retrying from the album page itself.
    if(state.current_view != View::Album) opened.from_artist = state.current_view == View::Artist;
    state.current_view = album ? View::Album : View::Playlist;
    state.library.play_error.clear();

    const bool same = opened.info.ref == collection.ref;
    if(same && opened.loading) return;

    if(!same) opened.songs.clear();
    opened.info = collection;
    opened.loading = true;
    opened.error.clear();

    net::fetch_songs(
        state, collection.ref,
        [member, ref = collection.ref](AppState &app, std::vector<Song> songs, std::size_t, const std::string &error) {
            OpenedCollection &opened = app.library.*member;
            // Another page was opened in the meantime.
            if(opened.info.ref != ref) return;

            opened.loading = false;
            if(error.empty()) {
                opened.songs = std::move(songs);
            } else if(opened.songs.empty()) {
                opened.error = error;
            }
        });
}

void update_lyrics(AppState &state, const std::string &song_id) {
    if(state.library.lyrics.song_id == song_id) return;

    state.library.lyrics = Lyrics{.song_id = song_id, .loading = true};
    net::fetch_list<Lyrics>(
        state, net::build_url(state, "getLyricsBySongId.view", {{"id", song_id}}), "lyricsList", "structuredLyrics",
        parsing::parse_lyrics,
        [song_id](AppState &app, std::vector<Lyrics> versions, std::size_t, const std::string &error) {
            Lyrics &lyrics = app.library.lyrics;
            if(lyrics.song_id != song_id) return; // Another song was requested in the meantime

                           // There may be several languages. Synchronized lyrics are preferred.
            const auto synced =
                std::find_if(versions.begin(), versions.end(), [](const Lyrics &version) { return version.synced; });
            if(synced != versions.end()) {
                lyrics = std::move(*synced);
            } else if(!versions.empty()) {
                lyrics = std::move(versions.front());
            }
            lyrics.song_id = song_id;
            lyrics.loading = false;
            lyrics.error = error;
        });
}
}
