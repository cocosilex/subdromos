/**
 * @file
 * @brief Tests of the conversion of server responses, which must never throw.
 */

#include "core/library/parsing.hpp"

#include <doctest.h>
#include <nlohmann/json.hpp>

using namespace subdromos::core;
using nlohmann::json;

TEST_CASE("find_list") {
    const json response = json::parse(R"({"albumList2": {"album": [1, 2], "other": {}}, "text": "a"})");
    const json *list = parsing::find_list(response, "albumList2", "album");
    REQUIRE(list != nullptr);
    CHECK(list->size() == 2);

    // Servers may omit empty lists.
    CHECK(parsing::find_list(response, "albumList2", "missing") == nullptr);
    CHECK(parsing::find_list(response, "albumList2", "other") == nullptr);
    CHECK(parsing::find_list(response, "missing", "album") == nullptr);
    CHECK(parsing::find_list(response, "text", "album") == nullptr);
    CHECK(parsing::find_list(json(nullptr), "albumList2", "album") == nullptr);
    CHECK(parsing::find_list(json::array(), "albumList2", "album") == nullptr);
}

TEST_CASE("a complete song") {
    const auto song = parsing::parse_song(json::parse(R"({
        "id": "s1", "title": "Title", "artist": "Artist", "album": "Album", "suffix": "flac", "coverArt": "c1",
        "duration": 245, "track": 3, "discNumber": 2
    })"));
    REQUIRE(song);
    CHECK(song->track.id == "s1");
    CHECK(song->track.title == "Title");
    CHECK(song->track.artist == "Artist");
    CHECK(song->track.suffix == "flac");
    CHECK(song->track.cover_art == "c1");
    CHECK(song->track.duration == 245.0f);
    CHECK(song->album == "Album");
    CHECK(song->number == 3);
    CHECK(song->disc == 2);
}

TEST_CASE("missing fields and fields of another type are ignored") {
    const auto song = parsing::parse_song(json::parse(
        R"({"id": "s1", "title": null, "artist": ["a"], "duration": "245", "track": {}, "discNumber": false})"));
    REQUIRE(song);
    CHECK(song->track.title.empty());
    CHECK(song->track.artist.empty());
    CHECK(song->track.duration == 0.0f);
    CHECK(song->number == 0);
    CHECK(song->disc == 0);
}

TEST_CASE("numeric identifiers are accepted") {
    const auto album = parsing::parse_album(json::parse(R"({"id": 12, "name": "Album", "coverArt": 34})"));
    REQUIRE(album);
    CHECK(album->ref.id == "12");
    CHECK(album->cover_art == "34");
}

TEST_CASE("entries without an identifier are rejected") {
    for(const char *text : {"null", "[]", "\"text\"", "1", "{}", R"({"id": ""})", R"({"id": null, "name": "a"})"}) {
        CAPTURE(text);
        const json item = json::parse(text);
        CHECK_FALSE(parsing::parse_song(item));
        CHECK_FALSE(parsing::parse_album(item));
        CHECK_FALSE(parsing::parse_artist(item));
        CHECK_FALSE(parsing::parse_playlist(item));
    }
}

TEST_CASE("collections") {
    const json item = json::parse(
        R"({"id": "1", "name": "Name", "artist": "Artist", "owner": "Owner", "songCount": 12, "albumCount": 3})");
    const auto album = parsing::parse_album(item);
    const auto playlist = parsing::parse_playlist(item);
    const auto artist = parsing::parse_artist(item);
    REQUIRE((album && playlist && artist));

    CHECK(album->ref == CollectionRef{CollectionKind::Album, "1"});
    CHECK(album->author == "Artist");
    CHECK(album->count == 12);
    CHECK(playlist->ref == CollectionRef{CollectionKind::Playlist, "1"});
    CHECK(playlist->author == "Owner");
    CHECK(playlist->count == 12);
    CHECK(artist->ref == CollectionRef{CollectionKind::Artist, "1"});
    CHECK(artist->author.empty());
    CHECK(artist->count == 3);
}

TEST_CASE("synchronized lyrics are sorted and use the offset") {
    const auto lyrics = parsing::parse_lyrics(json::parse(R"({"synced": true, "offset": 500, "line": [
        {"start": 4500, "value": "second"}, {"start": 1500, "value": "first"}, 7, {"start": 6500}
    ]})"));
    REQUIRE(lyrics);
    CHECK(lyrics->synced);
    REQUIRE(lyrics->lines.size() == 3);
    CHECK(lyrics->lines[0].text == "first");
    CHECK(lyrics->lines[0].start == doctest::Approx(1.0));
    CHECK(lyrics->lines[1].text == "second");
    CHECK(lyrics->lines[1].start == doctest::Approx(4.0));
    CHECK(lyrics->lines[2].text.empty());
}

TEST_CASE("lyrics without timing keep their order") {
    const auto lyrics = parsing::parse_lyrics(json::parse(R"({"line": [{"value": "b"}, {"value": "a"}]})"));
    REQUIRE(lyrics);
    CHECK_FALSE(lyrics->synced);
    REQUIRE(lyrics->lines.size() == 2);
    CHECK(lyrics->lines[0].text == "b");
    CHECK(lyrics->lines[1].text == "a");
}

TEST_CASE("lyrics without lines are rejected") {
    for(const char *text : {"null", "[]", "{}", R"({"line": []})", R"({"line": "a"})"}) {
        CAPTURE(text);
        CHECK_FALSE(parsing::parse_lyrics(json::parse(text)));
    }
}

TEST_CASE("scan status") {
    const auto parse = [](const char *text) { return parsing::parse_scan_status(json::parse(text)); };

    const auto dated = parse(R"({"scanStatus": {"scanning": false, "count": 5, "lastScan": "2026-01-01"}})");
    CHECK_FALSE(dated.scanning);
    CHECK(dated.dated);
    CHECK_FALSE(dated.version.empty());
    CHECK(dated.version != parse(R"({"scanStatus": {"count": 5, "lastScan": "2026-01-02"}})").version);
    CHECK(dated.version != parse(R"({"scanStatus": {"count": 6, "lastScan": "2026-01-01"}})").version);

    const auto undated = parse(R"({"scanStatus": {"scanning": true, "count": 5}})");
    CHECK(undated.scanning);
    CHECK_FALSE(undated.dated);
    CHECK_FALSE(undated.version.empty());

    for(const char *text : {"null", "[]", "{}", R"({"scanStatus": 1})", R"({"scanStatus": {"count": "5"}})"}) {
        CAPTURE(text);
        CHECK(parse(text).version.empty());
    }
}
