/**
 * @file
 * @brief Tests of the back and forward navigation.
 */

#include "core/page_history.hpp"

#include <doctest.h>

#include <string>

using namespace subdromos::core;

namespace {
/**
 * @brief Creates the page of a collection.
 * @param kind Type of the collection.
 * @param id Identifier, also used as name.
 * @return The page.
 */
Page page_of(CollectionKind kind, const std::string &id) {
    const View view = kind == CollectionKind::Album    ? View::Album
                      : kind == CollectionKind::Artist ? View::Artist
                                                       : View::Playlist;
    Page page{.view = view};
    page.collection.ref = {kind, id};
    page.collection.name = id;
    return page;
}

/**
 * @brief Creates a history as it is after logging in.
 * @return The history, which displays the albums.
 */
PageHistory logged_in() {
    PageHistory history;
    history.reset(View::Albums);
    return history;
}
}

TEST_CASE("a new history only has the login page") {
    PageHistory history;
    CHECK(history.view() == View::Login);
    CHECK(history.previous() == nullptr);
    CHECK_FALSE(history.has_next());
    CHECK_FALSE(history.back());
    CHECK_FALSE(history.forward());
    CHECK(history.view() == View::Login);
}

TEST_CASE("back and forward visit the same pages") {
    PageHistory history = logged_in();
    history.open({.view = View::Artists});
    history.open(page_of(CollectionKind::Artist, "artist"));
    history.open(page_of(CollectionKind::Album, "album"));

    REQUIRE(history.previous() != nullptr);
    CHECK(history.previous()->title() == "artist");
    CHECK(history.back());
    CHECK(history.back());
    CHECK(history.view() == View::Artists);
    CHECK(history.previous()->title() == "Albums");

    CHECK(history.forward());
    CHECK(history.forward());
    CHECK(history.current().collection.ref.id == "album");
    CHECK_FALSE(history.has_next());
}

TEST_CASE("opening a page forgets the next ones") {
    PageHistory history = logged_in();
    history.open({.view = View::Songs});
    history.back();
    history.open({.view = View::Settings});
    CHECK_FALSE(history.has_next());
    CHECK(history.previous()->view == View::Albums);
}

TEST_CASE("opening the displayed page does nothing") {
    PageHistory history = logged_in();
    history.open({.view = View::Albums});
    CHECK(history.previous() == nullptr);

    history.open(page_of(CollectionKind::Album, "a"));
    history.back();
    history.open({.view = View::Albums});
    CHECK(history.has_next());

    history.open(page_of(CollectionKind::Album, "a"));
    history.open(page_of(CollectionKind::Album, "b"));
    CHECK(history.previous()->title() == "a");
}

TEST_CASE("a collection belongs to the section it was opened from") {
    PageHistory history = logged_in();
    history.open(page_of(CollectionKind::Album, "first"));
    CHECK(history.current().section == View::Albums);

    history.open({.view = View::Artists});
    history.open(page_of(CollectionKind::Artist, "artist"));
    history.open(page_of(CollectionKind::Album, "second"));
    CHECK(history.current().section == View::Artists);

    while(history.current().title() != "first") REQUIRE(history.back());
    CHECK(history.current().section == View::Albums);
}

TEST_CASE("the oldest pages are forgotten") {
    PageHistory history = logged_in();
    for(std::size_t i = 0; i < PageHistory::max_pages * 2; ++i) {
        history.open(page_of(CollectionKind::Album, std::to_string(i)));
    }
    CHECK(history.current().title() == std::to_string(PageHistory::max_pages * 2 - 1));

    std::size_t count = 1;
    while(history.back()) ++count;
    CHECK(count == PageHistory::max_pages);
}

TEST_CASE("logging out forgets all pages") {
    PageHistory history = logged_in();
    history.open({.view = View::Songs});
    history.open({.view = View::Settings});
    history.back();
    history.reset(View::Login);
    CHECK(history.view() == View::Login);
    CHECK(history.previous() == nullptr);
    CHECK_FALSE(history.has_next());
}
