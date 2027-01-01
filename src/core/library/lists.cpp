/**
 * @file
 * @brief Loading and refresh of the lists of albums, songs, artists and playlists.
 */

#include "collation.hpp"
#include "library.hpp"
#include "net/requests.hpp"

#include <chrono>

namespace subdromos::core {
namespace {
constexpr auto refresh_interval = std::chrono::minutes(5); ///< Delay between two refreshes of a list.
/** @brief Maximum age of a list if the server does not tell when it was last scanned, as changes may be missed. */
constexpr auto max_uncertain_age = std::chrono::hours(1);

/**
 * @brief Returns the sort name of a collection.
 * @param collection The collection.
 * @return Its name.
 */
const std::string &name_of(const Collection &collection) { return collection.name; }

/**
 * @brief Returns the sort name of a song.
 * @param song The song.
 * @return Its name.
 */
const std::string &name_of(const Song &song) { return song.track.title; }

/**
 * @brief Returns the identifier of a collection.
 * @param collection The collection.
 * @return Its identifier.
 */
const std::string &id_of(const Collection &collection) { return collection.ref.id; }

/**
 * @brief Returns the identifier of a song.
 * @param song The song.
 * @return Its identifier.
 */
const std::string &id_of(const Song &song) { return song.track.id; }

/**
 * @brief Tells whether a list must be loaded or refreshed.
 * @tparam T Item type.
 * @param list List to check.
 * @return true if a request should be sent.
 */
template<typename T>
bool needs_request(const RemoteList<T> &list) {
    if(list.loading || !list.error.empty()) return false;
    return !list.complete || std::chrono::steady_clock::now() >= list.next_refresh;
}

/**
 * @brief Ends a load or a refresh, successful or not.
 * @tparam T Item type.
 * @param list List to reset for the next refresh.
 */
template<typename T>
void finish_refresh(RemoteList<T> &list) {
    list.received = {};
    list.received_ids = {};
    list.offset = 0;
    list.version_checked = false;
    list.next_refresh = std::chrono::steady_clock::now() + refresh_interval;
}

/**
 * @brief Requests the state of the server's library on a worker thread.
 * @param state Application state.
 * @param done Called on the main thread. The version is empty if the request failed. Not called if the library was
 * reset in the meantime.
 */
void fetch_scan_status(AppState &state, std::function<void(AppState &, const parsing::ScanStatus &)> done) {
    state.threadpool.enqueue([&state, url = net::build_url(state, "getScanStatus.view", {}), done = std::move(done),
                              generation = state.library.generation](net::SubsonicClient &client) {
        std::string error;
        parsing::ScanStatus status;
        if(const std::optional<nlohmann::json> response = client.request(url, error)) {
            status = parsing::parse_scan_status(*response);
        }
        push_event(state, [generation, done, status](AppState &app) {
            if(app.library.generation == generation) done(app, status);
        });
    });
}

/**
 * @brief Avoids downloading a list again if the server's library has not changed. Must be called before each
 * request of a list for which needs_request() is true.
 *
 * The first load is not delayed. Before a refresh, the state of the library is requested, and the refresh is
 * postponed if it is unchanged or if a scan is in progress. If the state is unknown, the refresh takes place.
 * @tparam T Item type.
 * @param state Application state.
 * @param member List of the library.
 * @return true if the list can be requested now.
 */
template<typename T>
bool check_version(AppState &state, RemoteList<T> Library::*member) {
    RemoteList<T> &list = state.library.*member;
    if(list.version_checked) return true;
    list.version_checked = true;
    list.next_version.clear();

    if(!list.complete) {
        fetch_scan_status(state, [member](AppState &app, const parsing::ScanStatus &status) {
            // A list received during a scan may be outdated, so it must be refreshed.
            if(!status.scanning) (app.library.*member).next_version = status.version;
        });
        return true;
    }

    list.loading = true;
    fetch_scan_status(state, [member](AppState &app, const parsing::ScanStatus &status) {
        RemoteList<T> &checked = app.library.*member;
        checked.loading = false;

        const bool same = !status.version.empty() && status.version == checked.version;
        const bool recent = std::chrono::steady_clock::now() - checked.loaded_at < max_uncertain_age;
        if(status.scanning || (same && (status.dated || recent))) {
            finish_refresh(checked);
        } else {
            checked.next_version = status.version;
        }
    });
    return false;
}

/**
 * @brief Sorts a completely received list, then publishes it. The comparison is slow for large libraries, so it
 * runs on a worker thread, which only receives the names. The list is marked as loading in the meantime.
 * @tparam T Item type.
 * @param state Application state.
 * @param member List of the library.
 */
template<typename T>
void sort_and_publish(AppState &state, RemoteList<T> Library::*member) {
    /** @brief Name of an item and its position in the unsorted list. */
    struct Entry {
        std::string name; ///< Sort name.
        std::size_t index = 0; ///< Position before sorting.
    };

    RemoteList<T> &list = state.library.*member;
    list.loading = true;
    const std::vector<T> &unsorted = list.complete ? list.received : list.items;
    std::vector<Entry> entries;
    entries.reserve(unsorted.size());
    for(const T &item : unsorted) entries.push_back({name_of(item), entries.size()});

    state.threadpool.enqueue([&state, member, entries = std::move(entries),
                              generation = state.library.generation](net::SubsonicClient &) mutable {
        sort_by_name(entries, [](const Entry &entry) -> const std::string & { return entry.name; });
        std::vector<std::size_t> order;
        order.reserve(entries.size());
        for(const Entry &entry : entries) order.push_back(entry.index);

        push_event(state, [member, generation, order = std::move(order)](AppState &app) {
            if(app.library.generation != generation) return;
            RemoteList<T> &sorted_list = app.library.*member;
            std::vector<T> &source = sorted_list.complete ? sorted_list.received : sorted_list.items;
            std::vector<T> sorted;
            sorted.reserve(order.size());
            for(const std::size_t index : order) sorted.push_back(std::move(source[index]));

            sorted_list.items = std::move(sorted);
            sorted_list.complete = true;
            sorted_list.version = sorted_list.next_version;
            sorted_list.loaded_at = std::chrono::steady_clock::now();
            sorted_list.loading = false;
            finish_refresh(sorted_list);
        });
    });
}

/**
 * @brief Requests a page, or the entire list. The first load shows each page, a refresh replaces the items after
 * the last one.
 * @tparam T Item type.
 * @param state Application state.
 * @param member List of the library to fill.
 * @param paged Whether further pages must be requested.
 * @param url Request URL.
 * @param outer Name of the enclosing object.
 * @param inner Name of the list.
 * @param parse Converts an entry.
 * @param group Optional intermediate list, see fetch_list().
 */
template<typename T>
void fetch_page(AppState &state, RemoteList<T> Library::*member, bool paged, const std::string &url, const char *outer,
                const char *inner, std::optional<T> (*parse)(const nlohmann::json &), const char *group = nullptr) {
    (state.library.*member).loading = true;

    net::fetch_list<T>(
        state, url, outer, inner, parse,
        [member, paged](AppState &app, std::vector<T> page, std::size_t received, const std::string &error) {
            RemoteList<T> &list = app.library.*member;
            list.loading = false;

            if(!error.empty()) {
                // A failed refresh is not reported, as the current items are still valid. After a failed
                // first load, the pages already received are kept for the next attempt.
                if(list.complete)
                    finish_refresh(list);
                else
                    list.error = error;
                return;
            }

            // Items may be received twice if the library changes on the server between two pages.
            std::vector<T> &target = list.complete ? list.received : list.items;
            bool any_new = false;
            for(T &item : page) {
                if(!list.received_ids.insert(id_of(item)).second) continue;
                target.push_back(std::move(item));
                any_new = true;
            }
            list.offset += received;

            // Servers may limit the page size, so a short page does not mark the end of the list. A page
            // without new items does: it is either empty or sent by a server that ignores the offset.
            if(paged && any_new) return;

            sort_and_publish(app, member);
        },
        group);
}
}

void Library::reset() {
    const std::uint64_t next_generation = generation + 1;
    *this = Library{};
    generation = next_generation;
}

void update_albums(AppState &state) {
    const RemoteList<Collection> &albums = state.library.albums;
    if(!needs_request(albums) || !check_version(state, &Library::albums)) return;

    fetch_page(state, &Library::albums, true, net::albums_url(state, albums.offset), "albumList2", "album",
               parsing::parse_album);
}

void update_songs(AppState &state) {
    const RemoteList<Song> &songs = state.library.songs;
    if(!needs_request(songs) || !check_version(state, &Library::songs)) return;

    fetch_page(state, &Library::songs, true, net::songs_url(state, songs.offset), "searchResult3", "song",
               parsing::parse_song);
}

void update_artists(AppState &state) {
    if(!needs_request(state.library.artists) || !check_version(state, &Library::artists)) return;

    // The server groups artists by first letter.
    fetch_page(state, &Library::artists, false, net::build_url(state, "getArtists.view", {}), "artists", "artist",
               parsing::parse_artist, "index");
}

void update_playlists(AppState &state) {
    if(!needs_request(state.library.playlists)) return;

    fetch_page(state, &Library::playlists, false, net::build_url(state, "getPlaylists.view", {}), "playlists",
               "playlist", parsing::parse_playlist);
}
}
