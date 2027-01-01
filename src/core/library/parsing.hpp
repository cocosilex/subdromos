/**
 * @file
 * @brief Conversion of server responses, without access to the application state. Used by the library and net/requests.hpp.
 */
#pragma once

#include "core/library/library.hpp"

#include <nlohmann/json_fwd.hpp>

#include <optional>
#include <string>

namespace subdromos::core::parsing {
/**
 * @brief Reads a string without throwing.
 * @param object JSON object.
 * @param key Member name.
 * @return The string or number as text, or an empty string if missing or of another type.
 */
std::string text(const nlohmann::json &object, const char *key);

/**
 * @brief Finds response[outer][inner]. Servers may omit empty lists.
 * @param response Server response.
 * @param outer Name of the enclosing object.
 * @param inner Name of the list.
 * @return The list, owned by @p response, or nullptr if it is not a list.
 */
const nlohmann::json *find_list(const nlohmann::json &response, const char *outer, const char *inner);

/**
 * @brief Parses an album.
 * @param item JSON entry.
 * @return The album, or std::nullopt if the entry has no identifier.
 */
std::optional<Collection> parse_album(const nlohmann::json &item);

/**
 * @brief Parses a playlist.
 * @param item JSON entry.
 * @return The playlist, or std::nullopt if the entry has no identifier.
 */
std::optional<Collection> parse_playlist(const nlohmann::json &item);

/**
 * @brief Parses an artist.
 * @param item JSON entry.
 * @return The artist, or std::nullopt if the entry has no identifier.
 */
std::optional<Collection> parse_artist(const nlohmann::json &item);

/**
 * @brief Parses a song.
 * @param item JSON entry.
 * @return The song, or std::nullopt if the entry has no identifier.
 */
std::optional<Song> parse_song(const nlohmann::json &item);

/**
 * @brief Parses one version of the lyrics of a song.
 * @param item JSON entry.
 * @return The lyrics, or std::nullopt if the entry has no lines.
 */
std::optional<Lyrics> parse_lyrics(const nlohmann::json &item);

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
ScanStatus parse_scan_status(const nlohmann::json &response);
}
