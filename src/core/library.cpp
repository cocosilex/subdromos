/**
 * @file
 * @brief Loading and parsing of the server's library.
 */

#include "library.hpp"
#include "collation.hpp"
#include "state.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <utility>

namespace subdromos::core {
namespace {
constexpr std::size_t albums_per_page = 500; ///< Maximum allowed by the API.
constexpr std::size_t songs_per_page = 1000; ///< Page size for songs.
constexpr auto refresh_interval = std::chrono::minutes(5); ///< Delay between two refreshes of a list.
/** @brief Maximum age of a list if the server does not tell when it was last scanned, as changes may be missed. */
constexpr auto max_uncertain_age = std::chrono::hours(1);

/**
 * @brief Reads a string without throwing.
 * @param object JSON object.
 * @param key Member name.
 * @return The string or number as text, or an empty string if missing or of another type.
 */
std::string text(const nlohmann::json &object, const char *key) {
    const auto it = object.find(key);
    if(it == object.end()) return {};
    if(it->is_string()) return it->get<std::string>();
    if(it->is_number()) return it->dump();
    return {};
}

/**
 * @brief Reads a number without throwing.
 * @param object JSON object.
 * @param key Member name.
 * @return The value, or 0 if missing or not a number.
 */
float number(const nlohmann::json &object, const char *key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_number() ? it->get<float>() : 0.0f;
}

/**
 * @brief Finds response[outer][inner]. Servers may omit empty lists.
 * @param response Server response.
 * @param outer Name of the enclosing object.
 * @param inner Name of the list.
 * @return The list, owned by @p response, or nullptr if it is not a list.
 */
const nlohmann::json *find_list(const nlohmann::json &response, const char *outer, const char *inner) {
    const auto object = response.find(outer);
    if(object == response.end() || !object->is_object()) return nullptr;
    const auto list = object->find(inner);
    return list != object->end() && list->is_array() ? &*list : nullptr;
}

/**
 * @brief Builds an authenticated URL while holding the session mutex.
 * @param state Application state.
 * @param endpoint API endpoint.
 * @param params Unencoded query parameters.
 * @return The URL.
 */
std::string build_url(AppState &state, const std::string &endpoint, const net::QueryParams &params) {
    std::lock_guard lock(state.session_mut);
    return state.session.build_url(endpoint, params);
}

/**
 * @brief Same as number(), truncated to an integer.
 * @param object JSON object.
 * @param key Member name.
 * @return The value, or 0 if missing or not a number.
 */
int integer(const nlohmann::json &object, const char *key) { return static_cast<int>(number(object, key)); }

/**
 * @brief Parses an album.
 * @param item JSON entry.
 * @return The album, or std::nullopt if the entry has no identifier.
 */
std::optional<Collection> parse_album(const nlohmann::json &item) {
    if(!item.is_object() || text(item, "id").empty()) return std::nullopt;
    return Collection{{CollectionKind::Album, text(item, "id")},
                      text(item, "name"),
                      text(item, "artist"),
                      text(item, "coverArt"),
                      integer(item, "songCount")};
}

/**
 * @brief Parses a playlist.
 * @param item JSON entry.
 * @return The playlist, or std::nullopt if the entry has no identifier.
 */
std::optional<Collection> parse_playlist(const nlohmann::json &item) {
    if(!item.is_object() || text(item, "id").empty()) return std::nullopt;
    return Collection{{CollectionKind::Playlist, text(item, "id")},
                      text(item, "name"),
                      text(item, "owner"),
                      text(item, "coverArt"),
                      integer(item, "songCount")};
}

/**
 * @brief Parses an artist.
 * @param item JSON entry.
 * @return The artist, or std::nullopt if the entry has no identifier.
 */
std::optional<Collection> parse_artist(const nlohmann::json &item) {
    if(!item.is_object() || text(item, "id").empty()) return std::nullopt;
    return Collection{{CollectionKind::Artist, text(item, "id")},
                      text(item, "name"),
                      {},
                      text(item, "coverArt"),
                      integer(item, "albumCount")};
}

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
 * @brief Sorts collections or songs by name.
 * @tparam T Item type.
 * @param items Items to sort in place.
 */
template<typename T>
void sort_alphabetically(std::vector<T> &items) {
    sort_by_name(items, [](const T &item) -> const std::string & { return name_of(item); });
}

/**
 * @brief Parses one version of the lyrics of a song.
 * @param item JSON entry.
 * @return The lyrics, or std::nullopt if the entry has no lines.
 */
std::optional<Lyrics> parse_lyrics(const nlohmann::json &item) {
    if(!item.is_object()) return std::nullopt;
    const auto lines = item.find("line");
    if(lines == item.end() || !lines->is_array() || lines->empty()) return std::nullopt;

    Lyrics lyrics;
    const auto synced = item.find("synced");
    lyrics.synced = synced != item.end() && synced->is_boolean() && synced->get<bool>();

    // Times are in milliseconds. A positive offset makes the lyrics appear sooner.
    const float offset = number(item, "offset");
    for(const nlohmann::json &line : *lines) {
        if(!line.is_object()) continue;
        lyrics.lines.push_back({(number(line, "start") - offset) / 1000.0f, text(line, "value")});
    }
    if(lyrics.synced) {
        std::stable_sort(lyrics.lines.begin(), lyrics.lines.end(),
                         [](const LyricsLine &a, const LyricsLine &b) { return a.start < b.start; });
    }
    return lyrics;
}

/**
 * @brief Parses a song.
 * @param item JSON entry.
 * @return The song, or std::nullopt if the entry has no identifier.
 */
std::optional<Song> parse_song(const nlohmann::json &item) {
    if(!item.is_object() || text(item, "id").empty()) return std::nullopt;
    return Song{
        {text(item, "id"), text(item, "title"), text(item, "artist"), text(item, "suffix"), text(item, "coverArt"),
         number(item, "duration")},
        text(item, "album"),
        integer(item, "track"),
        integer(item, "discNumber"),
    };
}

/**
 * @brief Requests a list on a worker thread.
 *
 * Reads response[outer][inner] or, if @p group is set, concatenates all
 * response[outer][group][*][inner] lists.
 * @tparam T Item type.
 * @param state Application state.
 * @param url Request URL.
 * @param outer Name of the enclosing object. Must have static storage duration.
 * @param inner Name of the list. Must have static storage duration.
 * @param parse Converts an entry, invalid entries are skipped.
 * @param done Called on the main thread with the valid items, the number of items sent by the server
 * and an error message, empty on success. Not called if the library was reset in the meantime.
 * @param group Optional intermediate list. Must have static storage duration.
 */
template<typename T>
void fetch_list(AppState &state, std::string url, const char *outer, const char *inner,
                std::optional<T> (*parse)(const nlohmann::json &),
                std::function<void(AppState &, std::vector<T>, std::size_t, const std::string &)> done,
                const char *group = nullptr) {
    state.threadpool.enqueue([&state, url = std::move(url), outer, inner, group, parse, done = std::move(done),
                              generation = state.library.generation](net::SubsonicClient &client) {
        std::string error;
        std::vector<T> items;
        std::size_t received = 0;

        if(const std::optional<nlohmann::json> response = client.request(url, error)) {
            const auto add = [&](const nlohmann::json &list) {
                received += list.size();
                for(const nlohmann::json &item : list) {
                    if(std::optional<T> parsed = parse(item)) items.push_back(std::move(*parsed));
                }
            };
            if(const nlohmann::json *list = find_list(*response, outer, group ? group : inner)) {
                if(!group) {
                    add(*list);
                } else {
                    for(const nlohmann::json &entry : *list) {
                        if(!entry.is_object()) continue;
                        const auto content = entry.find(inner);
                        if(content != entry.end() && content->is_array()) add(*content);
                    }
                }
            }
        }

        push_event(state, [generation, done, error, received, items = std::move(items)](AppState &app) mutable {
            if(app.library.generation != generation) return;
            done(app, std::move(items), received, error);
        });
    });
}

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

/** @brief State of the server's library. */
struct ScanStatus {
    bool scanning = false; ///< A scan is in progress, the library may be changing.
    bool dated = false; ///< The version contains the date of the last scan, so that no change is missed.
    std::string version; ///< Changes with the library, empty if the server does not provide it.
};

/**
 * @brief Parses the response of getScanStatus.
 * @param response Content of the response.
 * @return The status, with an empty version if the response is not usable.
 */
ScanStatus parse_scan_status(const nlohmann::json &response) {
    ScanStatus status;
    if(!response.is_object()) return status;
    const auto item = response.find("scanStatus");
    if(item == response.end() || !item->is_object()) return status;

    const auto scanning = item->find("scanning");
    status.scanning = scanning != item->end() && scanning->is_boolean() && scanning->get<bool>();

    // The date is not part of the original API, but common servers provide it.
    const std::string date = text(*item, "lastScan");
    const auto count = item->find("count");
    status.dated = !date.empty();
    if(count != item->end() && count->is_number_integer()) status.version = std::to_string(count->get<long long>());
    if(status.dated) status.version += "@" + date;
    return status;
}

/**
 * @brief Requests the state of the server's library on a worker thread.
 * @param state Application state.
 * @param done Called on the main thread. The version is empty if the request failed. Not called if the library was
 * reset in the meantime.
 */
void fetch_scan_status(AppState &state, std::function<void(AppState &, const ScanStatus &)> done) {
    state.threadpool.enqueue([&state, url = build_url(state, "getScanStatus.view", {}), done = std::move(done),
                              generation = state.library.generation](net::SubsonicClient &client) {
        std::string error;
        ScanStatus status;
        if(const std::optional<nlohmann::json> response = client.request(url, error)) {
            status = parse_scan_status(*response);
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
        fetch_scan_status(state, [member](AppState &app, const ScanStatus &status) {
            // A list received during a scan may be outdated, so it must be refreshed.
            if(!status.scanning) (app.library.*member).next_version = status.version;
        });
        return true;
    }

    list.loading = true;
    fetch_scan_status(state, [member](AppState &app, const ScanStatus &status) {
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

    fetch_list<T>(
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

/**
 * @brief Requests the songs of an album or playlist.
 * @param state Application state.
 * @param ref Album or playlist.
 * @param done Completion callback, see fetch_list().
 */
void fetch_songs(AppState &state, const CollectionRef &ref,
                 std::function<void(AppState &, std::vector<Song>, std::size_t, const std::string &)> done) {
    const bool album = ref.kind == CollectionKind::Album;
    fetch_list<Song>(state, build_url(state, album ? "getAlbum.view" : "getPlaylist.view", {{"id", ref.id}}),
                     album ? "album" : "playlist", album ? "song" : "entry", parse_song, std::move(done));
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

    fetch_page(state, &Library::albums, true,
               build_url(state, "getAlbumList2.view",
                         {
                             {"type", "alphabeticalByName"},
                             {"size", std::to_string(albums_per_page)},
                             {"offset", std::to_string(albums.offset)},
                         }),
               "albumList2", "album", parse_album);
}

void update_songs(AppState &state) {
    const RemoteList<Song> &songs = state.library.songs;
    if(!needs_request(songs) || !check_version(state, &Library::songs)) return;

    // The API has no endpoint to list songs, but OpenSubsonic requires an empty query to return them all.
    fetch_page(state, &Library::songs, true,
               build_url(state, "search3.view",
                         {
                             {"query", ""},
                             {"artistCount", "0"},
                             {"albumCount", "0"},
                             {"songCount", std::to_string(songs_per_page)},
                             {"songOffset", std::to_string(songs.offset)},
                         }),
               "searchResult3", "song", parse_song);
}

void update_artists(AppState &state) {
    if(!needs_request(state.library.artists) || !check_version(state, &Library::artists)) return;

    // The server groups artists by first letter.
    fetch_page(state, &Library::artists, false, build_url(state, "getArtists.view", {}), "artists", "artist",
               parse_artist, "index");
}

void update_playlists(AppState &state) {
    if(!needs_request(state.library.playlists)) return;

    fetch_page(state, &Library::playlists, false, build_url(state, "getPlaylists.view", {}), "playlists", "playlist",
               parse_playlist);
}

namespace {
constexpr auto cover_check_retry = std::chrono::hours(1); ///< Delay before looking again whether a check is due.

/** @brief An item of any kind, reduced to its cover. */
struct CoverUse {
    std::string id; ///< Identifier of the item.
    std::string cover_art; ///< Identifier of the cover, may be empty.
};

/** @brief Search for unused covers. Used by a single thread at a time, as each step starts the next one. */
struct CoverCheck {
    /** @brief Lists of the server, in the order of the requests. Songs are last, as there are many. */
    enum class List {
        Albums, ///< All albums, in pages.
        Artists, ///< All artists.
        Playlists, ///< All playlists.
        Songs, ///< All songs, in pages.
        End ///< All lists were received.
    };

    std::string prefix; ///< Prefix of the files of the server.
    std::unordered_set<std::string> unused; ///< Files not found in the lists yet.
    List list = List::Albums; ///< List being received.
    std::size_t offset = 0; ///< Start of the next page.
    std::unordered_set<std::string> received_ids; ///< Items of the current list.
    bool has_albums = false; ///< The server has at least one album.
};

/**
 * @brief Parses the cover of an item.
 * @param item JSON entry.
 * @return The cover, or std::nullopt if the entry has no identifier.
 */
std::optional<CoverUse> parse_cover_use(const nlohmann::json &item) {
    if(!item.is_object() || text(item, "id").empty()) return std::nullopt;
    return CoverUse{text(item, "id"), text(item, "coverArt")};
}

/**
 * @brief Allows the next check. Main thread only.
 * @param state Application state.
 */
void end_cover_check(AppState &state) {
    state.library.checking_covers = false;
    state.library.next_cover_check = std::chrono::steady_clock::now() + cover_check_retry;
}

/**
 * @brief Requests the next page of a check, or deletes the unused covers if it was the last one. Main thread only.
 * @param state Application state.
 * @param check The check in progress.
 */
void continue_cover_check(AppState &state, const std::shared_ptr<CoverCheck> &check) {
    using List = CoverCheck::List;
    if(check->unused.empty() || check->list == List::End) {
        state.threadpool.enqueue([&state, check](net::SubsonicClient &) {
            state.cover_store.finish_check(check->prefix, check->unused);
            ui::redraw::wake(); // The size is shown on the settings page
        });
        end_cover_check(state);
        return;
    }

    const auto done = [check](AppState &app, std::vector<CoverUse> page, std::size_t received,
                              const std::string &error) {
        if(!error.empty()) {
            end_cover_check(app);
            return;
        }

        bool any_new = false;
        for(const CoverUse &use : page) any_new = check->received_ids.insert(use.id).second || any_new;
        check->offset += received;
        if(check->list == List::Albums && any_new) check->has_albums = true;
        // Some servers do not support listing the songs, in which case nothing is known about their covers.
        if(check->list == List::Songs && check->received_ids.empty() && check->has_albums) {
            end_cover_check(app);
            return;
        }
        // Same end of list as in fetch_page().
        const bool paged = check->list == List::Albums || check->list == List::Songs;
        if(!paged || !any_new) {
            check->list = static_cast<List>(static_cast<int>(check->list) + 1);
            check->offset = 0;
            check->received_ids.clear();
        }

        app.threadpool.enqueue(
            [&state = app, check, page = std::move(page), generation = app.library.generation](net::SubsonicClient &) {
                std::unordered_set<std::string> covers; // The songs of an album often share the same one
                for(const CoverUse &use : page) {
                    if(use.cover_art.empty() || !covers.insert(use.cover_art).second) continue;
                    for(const int size : cover_sizes) {
                        check->unused.erase(CoverStore::file_name(check->prefix, use.cover_art, size));
                    }
                }
                push_event(state, [check, generation](AppState &next) {
                    if(next.library.generation == generation) continue_cover_check(next, check);
                });
            });
    };

    const std::string offset = std::to_string(check->offset);
    switch(check->list) {
        case List::Albums:
            fetch_list<CoverUse>(
                state,
                build_url(
                    state, "getAlbumList2.view",
                    {{"type", "alphabeticalByName"}, {"size", std::to_string(albums_per_page)}, {"offset", offset}}),
                "albumList2", "album", parse_cover_use, done);
            break;
        case List::Artists:
            fetch_list<CoverUse>(state, build_url(state, "getArtists.view", {}), "artists", "artist", parse_cover_use,
                                 done, "index");
            break;
        case List::Playlists:
            fetch_list<CoverUse>(state, build_url(state, "getPlaylists.view", {}), "playlists", "playlist",
                                 parse_cover_use, done);
            break;
        case List::Songs:
            fetch_list<CoverUse>(state,
                                 build_url(state, "search3.view",
                                           {{"query", ""},
                                            {"artistCount", "0"},
                                            {"albumCount", "0"},
                                            {"songCount", std::to_string(songs_per_page)},
                                            {"songOffset", offset}}),
                                 "searchResult3", "song", parse_cover_use, done);
            break;
        case List::End: break; // Handled above
    }
}
}

void update_stored_covers(AppState &state) {
    Library &library = state.library;
    if(!state.store_covers || library.checking_covers) return;
    if(std::chrono::steady_clock::now() < library.next_cover_check) return;
    library.checking_covers = true;

    std::string server;
    {
        std::lock_guard lock(state.session_mut);
        server = state.session.server();
    }
    state.threadpool.enqueue([&state, server, generation = library.generation](net::SubsonicClient &) {
        const auto check = std::make_shared<CoverCheck>();
        check->prefix = CoverStore::prefix(server);
        check->unused = state.cover_store.covers_to_check(check->prefix);
        push_event(state, [check, generation](AppState &app) {
            if(app.library.generation != generation) return;
            if(check->unused.empty()) { // Nothing is stored, or it was checked recently
                end_cover_check(app);
            } else {
                continue_cover_check(app, check);
            }
        });
    });
}

void update_lyrics(AppState &state, const std::string &song_id) {
    if(state.library.lyrics.song_id == song_id) return;

    state.library.lyrics = Lyrics{.song_id = song_id, .loading = true};
    fetch_list<Lyrics>(state, build_url(state, "getLyricsBySongId.view", {{"id", song_id}}), "lyricsList",
                       "structuredLyrics", parse_lyrics,
                       [song_id](AppState &app, std::vector<Lyrics> versions, std::size_t, const std::string &error) {
                           Lyrics &lyrics = app.library.lyrics;
                           if(lyrics.song_id != song_id) return; // Another song was requested in the meantime

                           // There may be several languages. Synchronized lyrics are preferred.
                           const auto synced = std::find_if(versions.begin(), versions.end(),
                                                            [](const Lyrics &version) { return version.synced; });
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

void play_collection(AppState &state, const CollectionRef &ref) {
    state.library.starting = ref;
    state.library.play_error.clear();

    fetch_songs(state, ref, [ref](AppState &app, std::vector<Song> songs, std::size_t, const std::string &error) {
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

    fetch_list<Collection>(
        state, build_url(state, "getArtist.view", {{"id", artist.ref.id}}), "artist", "album", parse_album,
        [ref = artist.ref](AppState &app, std::vector<Collection> albums, std::size_t, const std::string &error) {
            OpenedArtist &opened = app.library.opened_artist;
            // Another page was opened in the meantime.
            if(opened.info.ref != ref) return;

            opened.loading = false;
            if(error.empty()) {
                opened.albums = std::move(albums);
                sort_alphabetically(opened.albums);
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

    fetch_songs(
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
        fetch_songs(state, artist.albums[i].ref,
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
