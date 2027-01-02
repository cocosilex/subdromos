/**
 * @file
 * @brief Tests of the server address and of the authenticated URLs.
 */

#include "net/md5.hpp"
#include "net/subsonic_session.hpp"

#include <doctest.h>

#include <string>

using namespace subdromos::net;

namespace {
/**
 * @brief Returns the value of a query parameter, without decoding it.
 * @param url URL.
 * @param key Name of the parameter.
 * @return The value, empty if missing.
 */
std::string parameter(const std::string &url, const std::string &key) {
    for(const char *separator : {"?", "&"}) {
        const std::string start = separator + key + "=";
        const std::size_t found = url.find(start);
        if(found == std::string::npos) continue;
        const std::size_t begin = found + start.size();
        return url.substr(begin, url.find('&', begin) - begin);
    }
    return {};
}
}

TEST_CASE("the scheme of the server address") {
    SUBCASE("https is used when forced") {
        CHECK(normalize_server_url("music.example.com", true) == "https://music.example.com");
        CHECK(normalize_server_url("http://music.example.com", true) == "https://music.example.com");
        CHECK(normalize_server_url("https://music.example.com", true) == "https://music.example.com");
    }
    SUBCASE("the given one is kept otherwise, http by default") {
        CHECK(normalize_server_url("192.168.1.5:4533", false) == "http://192.168.1.5:4533");
        CHECK(normalize_server_url("http://music.example.com", false) == "http://music.example.com");
        CHECK(normalize_server_url("https://music.example.com", false) == "https://music.example.com");
    }
    SUBCASE("its case is ignored") {
        CHECK(normalize_server_url("HTTP://host", true) == "https://host");
        CHECK(normalize_server_url("HttpS://host", false) == "https://host");
    }
}

TEST_CASE("the server address is cleaned up") {
    CHECK(normalize_server_url(" \thttps://host/ \n", true) == "https://host");
    CHECK(normalize_server_url("https://host/music///", true) == "https://host/music");
    CHECK(normalize_server_url("http://host:4533/", true) == "https://host:4533");
}

TEST_CASE("an address without a host is empty") {
    for(const char *address : {"", "   ", "https://", "http:///", "/"}) {
        CAPTURE(address);
        CHECK(normalize_server_url(address, true).empty());
        CHECK(normalize_server_url(address, false).empty());
    }
}

TEST_CASE("url_encode only keeps unreserved characters") {
    CHECK(url_encode("aZ09-._~") == "aZ09-._~");
    CHECK(url_encode("a b&c=d/e?f+g%") == "a%20b%26c%3Dd%2Fe%3Ff%2Bg%25");
    CHECK(url_encode("\u00e9") == "%C3%A9");
}

TEST_CASE("md5_hash matches the vectors of RFC 1321") {
    CHECK(md5_hash("") == "d41d8cd98f00b204e9800998ecf8427e");
    CHECK(md5_hash("abc") == "900150983cd24fb0d6963f7d28e17f72");
}

TEST_CASE("the URLs of a session") {
    const SubsonicSession session("https://host/music", "user & co", "secret&password");
    const std::string url = session.build_url("stream.view", {{"id", "1&2"}});

    CHECK(url.starts_with("https://host/music/rest/stream.view?"));
    CHECK(parameter(url, "u") == "user%20%26%20co");
    CHECK(parameter(url, "id") == "1%262");
    CHECK(parameter(url, "f") == "json");

    // The password is only sent as a salted hash.
    const std::string salt = parameter(url, "s");
    CHECK(salt.size() >= 6);
    CHECK(parameter(url, "t") == md5_hash("secret&password" + salt));
    CHECK(url.find("secret") == std::string::npos);

    const SubsonicSession other("https://host/music", "user & co", "secret&password");
    CHECK(parameter(other.build_url("ping.view"), "s") != salt);
}
