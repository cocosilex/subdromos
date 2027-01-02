/**
 * @file
 * @brief Tests of DiskCache, through CoverStore.
 */

#include "core/storage/cover_store.hpp"
#include "temporary_directory.hpp"

#include <doctest.h>

#include <chrono>
#include <filesystem>
#include <string>

using namespace subdromos;
using namespace std::chrono_literals;

namespace {
/**
 * @brief Changes the time of the last use of a file.
 * @param path File.
 * @param age Time since its last use.
 */
void set_age(const std::filesystem::path &path, std::chrono::hours age) {
    std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now() - age);
}

const std::string content(300, 'x'); ///< Content of most files.
}

TEST_CASE("saved files can be loaded") {
    const tests::TemporaryDirectory directory;
    core::CoverStore store(directory.path() / "covers"); // Created when needed
    std::string data = "previous";

    CHECK_FALSE(store.load("a", data));
    CHECK(data.empty());

    const std::string binary("a\0b\n\xff", 5);
    store.save("a", binary);
    CHECK(store.load("a", data));
    CHECK(data == binary);
    CHECK(store.used_bytes() == 5);

    store.save("a", content);
    CHECK(store.load("a", data));
    CHECK(data == content);
    CHECK(store.used_bytes() == content.size());
}

TEST_CASE("the least recently used files are deleted first") {
    const tests::TemporaryDirectory directory;
    core::CoverStore store(directory.path());
    store.set_limit(1000);
    for(const char *name : {"a", "b", "c"}) store.save(name, content);
    set_age(directory.path() / "a", 3h);
    set_age(directory.path() / "b", 2h);
    set_age(directory.path() / "c", 1h);

    std::string data;
    CHECK(store.load("a", data)); // Now the most recently used
    store.save("d", content);

    CHECK_FALSE(store.load("b", data));
    CHECK(store.load("a", data));
    CHECK(store.load("c", data));
    CHECK(store.load("d", data));
    CHECK(store.used_bytes() == 900);
}

TEST_CASE("a lower limit is applied by scan") {
    const tests::TemporaryDirectory directory;
    core::CoverStore store(directory.path());
    store.set_limit(0); // No limit
    for(const char *name : {"a", "b", "c"}) store.save(name, content);
    store.scan();
    CHECK(store.used_bytes() == 900);

    set_age(directory.path() / "b", 1h);
    store.set_limit(600);
    store.scan();
    CHECK(store.used_bytes() == 600);
    CHECK_FALSE(std::filesystem::exists(directory.path() / "b"));
}

TEST_CASE("unused files are deleted") {
    const tests::TemporaryDirectory directory;
    {
        core::CoverStore store(directory.path());
        store.save("old", content);
        store.save("recent", content);
    }
    set_age(directory.path() / "old", core::CoverStore::max_unused + 1h);
    set_age(directory.path() / "recent", core::CoverStore::max_unused - 1h);

    core::CoverStore store(directory.path());
    CHECK(store.used_bytes() == 0); // Unknown until the first scan
    store.scan();
    CHECK(store.used_bytes() == content.size());
    CHECK_FALSE(std::filesystem::exists(directory.path() / "old"));
    CHECK(std::filesystem::exists(directory.path() / "recent"));
}

TEST_CASE("clear deletes all files") {
    const tests::TemporaryDirectory directory;
    core::CoverStore store(directory.path());
    store.save("a", content);
    store.save("b", content);
    store.clear();
    CHECK(store.used_bytes() == 0);
    CHECK(std::filesystem::is_empty(directory.path()));
}

TEST_CASE("nothing is stored without a directory") {
    core::CoverStore store{std::filesystem::path()};
    std::string data;
    store.save("a", content);
    store.scan();
    store.clear();
    CHECK_FALSE(store.load("a", data));
    CHECK(store.used_bytes() == 0);
}

TEST_CASE("names of cover files") {
    const std::string name = core::CoverStore::file_name("https://host", "../a/b", 320);
    CHECK(name.find_first_not_of("0123456789abcdef-") == std::string::npos);
    CHECK(name == core::CoverStore::file_name("https://host", "../a/b", 320));
    CHECK(name != core::CoverStore::file_name("https://other", "../a/b", 320));
    CHECK(name != core::CoverStore::file_name("https://host", "../a/c", 320));
    CHECK(name != core::CoverStore::file_name("https://host", "../a/b", 640));
}
