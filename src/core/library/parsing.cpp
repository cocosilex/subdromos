/**
 * @file
 * @brief Implementation of the conversion of server responses.
 */

#include "parsing.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <utility>

namespace subdromos::core::parsing {
namespace {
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
 * @brief Same as number(), truncated to an integer.
 * @param object JSON object.
 * @param key Member name.
 * @return The value, or 0 if missing or not a number.
 */
int integer(const nlohmann::json &object, const char *key) { return static_cast<int>(number(object, key)); }
}

const nlohmann::json *find_list(const nlohmann::json &response, const char *outer, const char *inner) {
    const auto object = response.find(outer);
    if(object == response.end() || !object->is_object()) return nullptr;
    const auto list = object->find(inner);
    return list != object->end() && list->is_array() ? &*list : nullptr;
}

std::optional<Collection> parse_album(const nlohmann::json &item) {
    if(!item.is_object() || text(item, "id").empty()) return std::nullopt;
    return Collection{{CollectionKind::Album, text(item, "id")},
                      text(item, "name"),
                      text(item, "artist"),
                      text(item, "coverArt"),
                      integer(item, "songCount")};
}

std::optional<Collection> parse_playlist(const nlohmann::json &item) {
    if(!item.is_object() || text(item, "id").empty()) return std::nullopt;
    return Collection{{CollectionKind::Playlist, text(item, "id")},
                      text(item, "name"),
                      text(item, "owner"),
                      text(item, "coverArt"),
                      integer(item, "songCount")};
}

std::optional<Collection> parse_artist(const nlohmann::json &item) {
    if(!item.is_object() || text(item, "id").empty()) return std::nullopt;
    return Collection{{CollectionKind::Artist, text(item, "id")},
                      text(item, "name"),
                      {},
                      text(item, "coverArt"),
                      integer(item, "albumCount")};
}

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
}
