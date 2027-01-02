/**
 * @file
 * @brief Login, and requests to the server that fill the library.
 */
#pragma once

#include "core/library/library.hpp"
#include "core/library/parsing.hpp"
#include "core/state.hpp"
#include "net/subsonic_client.hpp"
#include "net/subsonic_session.hpp"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace subdromos::net {
/**
 * @brief Checks the credentials of state.creds in the background.
 *
 * The server address is first replaced by the result of normalize_server_url().
 * On success, stores the session, saves the credentials, wipes state.creds and shows the albums.
 * On failure, sets state.error_message. Main thread only.
 * @param state Application state.
 * @throws std::runtime_error if the password cannot be hashed.
 */
void login(core::AppState &state);

/**
 * @brief Builds an authenticated URL while holding the session mutex.
 * @param state Application state.
 * @param endpoint API endpoint.
 * @param params Unencoded query parameters.
 * @return The URL.
 */
std::string build_url(core::AppState &state, const std::string &endpoint, const QueryParams &params);

/**
 * @brief Builds the URL of a page of the list of albums, which is response["albumList2"]["album"].
 * @param state Application state.
 * @param offset Number of albums before the page.
 * @return The URL.
 */
std::string albums_url(core::AppState &state, std::size_t offset);

/**
 * @brief Builds the URL of a page of the list of songs, which is response["searchResult3"]["song"].
 * @param state Application state.
 * @param offset Number of songs before the page.
 * @return The URL.
 */
std::string songs_url(core::AppState &state, std::size_t offset);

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
void fetch_list(core::AppState &state, std::string url, const char *outer, const char *inner,
                std::optional<T> (*parse)(const nlohmann::json &),
                std::function<void(core::AppState &, std::vector<T>, std::size_t, const std::string &)> done,
                const char *group = nullptr) {
    state.threadpool.enqueue([&state, url = std::move(url), outer, inner, group, parse, done = std::move(done),
                              generation = state.library.generation](SubsonicClient &client) {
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
            if(const nlohmann::json *list = core::parsing::find_list(*response, outer, group ? group : inner)) {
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

        core::push_event(state,
                         [generation, done, error, received, items = std::move(items)](core::AppState &app) mutable {
                             if(app.library.generation != generation) return;
                             done(app, std::move(items), received, error);
                         });
    });
}

/**
 * @brief Requests the songs of an album or playlist.
 * @param state Application state.
 * @param ref Album or playlist.
 * @param done Completion callback, see fetch_list().
 */
void fetch_songs(core::AppState &state, const core::CollectionRef &ref,
                 std::function<void(core::AppState &, std::vector<core::Song>, std::size_t, const std::string &)> done);
}
