/**
 * @file
 * @brief Tests of the storage of credentials.
 */

#include "core/storage/credentials.hpp"
#include "temporary_directory.hpp"

#include <doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

using namespace subdromos;

namespace {
/**
 * @brief Replaces the content of a file.
 * @param path File.
 * @param content New content.
 */
void write(const std::filesystem::path &path, const std::string &content) { std::ofstream(path) << content; }
}

TEST_CASE("saved credentials can be loaded") {
    const tests::TemporaryDirectory directory;
    const std::filesystem::path path = directory.path() / "config" / "credentials.json"; // Created when needed
    core::Credentials credentials;
    credentials.server_url = "http://host:4533";
    credentials.username = "us\"er";
    credentials.password = "p\u00e4ss\\word";

    for(const bool force_https : {false, true}) {
        CAPTURE(force_https);
        credentials.force_https = force_https;
        REQUIRE(core::save_credentials(credentials, path));
        const auto loaded = core::load_credentials(path);
        REQUIRE(loaded);
        CHECK(loaded->server_url == credentials.server_url);
        CHECK(loaded->username == credentials.username);
        CHECK(loaded->password == credentials.password);
        CHECK(loaded->force_https == force_https);
    }
}

TEST_CASE("only the owner can read the credentials") {
    const tests::TemporaryDirectory directory;
    const std::filesystem::path path = directory.path() / "credentials.json";
    write(path, "{}");
    std::filesystem::permissions(path, std::filesystem::perms(0644));
    REQUIRE(core::save_credentials({}, path));
    CHECK(std::filesystem::status(path).permissions() == std::filesystem::perms(0600));
}

TEST_CASE("files of older versions keep http servers reachable") {
    const tests::TemporaryDirectory directory;
    const std::filesystem::path path = directory.path() / "credentials.json";
    const auto force_https = [&](const std::string &url) {
        write(path, R"({"server_url": ")" + url + R"(", "username": "u", "password": "p"})");
        const auto loaded = core::load_credentials(path);
        REQUIRE(loaded);
        return loaded->force_https;
    };
    CHECK_FALSE(force_https("http://host"));
    CHECK(force_https("https://host"));
    CHECK(force_https("host"));
}

TEST_CASE("missing and damaged files are ignored") {
    const tests::TemporaryDirectory directory;
    const std::filesystem::path path = directory.path() / "credentials.json";
    CHECK_FALSE(core::load_credentials(path));
    for(const char *content : {"", "{", "[]", "null", R"({"password": 1})", R"({"force_https": "yes"})"}) {
        CAPTURE(content);
        write(path, content);
        CHECK_FALSE(core::load_credentials(path));
    }
}

TEST_CASE("wiped credentials are empty") {
    core::Credentials credentials;
    credentials.server_url = "https://host";
    credentials.username = "user";
    credentials.password = "password";
    credentials.wipe();
    CHECK(credentials.server_url.empty());
    CHECK(credentials.username.empty());
    CHECK(credentials.password.empty());
}
