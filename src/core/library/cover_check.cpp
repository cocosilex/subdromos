/**
 * @file
 * @brief Implementation of the search for unused covers.
 */

#include "cover_check.hpp"
#include "net/requests.hpp"

#include <chrono>
#include <memory>
#include <mutex>
#include <unordered_set>

namespace subdromos::core {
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
    if(!item.is_object() || parsing::text(item, "id").empty()) return std::nullopt;
    return CoverUse{parsing::text(item, "id"), parsing::text(item, "coverArt")};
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

    switch(check->list) {
        case List::Albums:
            net::fetch_list<CoverUse>(state, net::albums_url(state, check->offset), "albumList2", "album",
                                      parse_cover_use, done);
            break;
        case List::Artists:
            net::fetch_list<CoverUse>(state, net::build_url(state, "getArtists.view", {}), "artists", "artist",
                                      parse_cover_use, done, "index");
            break;
        case List::Playlists:
            net::fetch_list<CoverUse>(state, net::build_url(state, "getPlaylists.view", {}), "playlists", "playlist",
                                      parse_cover_use, done);
            break;
        case List::Songs:
            net::fetch_list<CoverUse>(state, net::songs_url(state, check->offset), "searchResult3", "song",
                                      parse_cover_use, done);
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
}
