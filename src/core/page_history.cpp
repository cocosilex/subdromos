/**
 * @file
 * @brief Implementation of the history of pages.
 */

#include "page_history.hpp"

#include <utility>

namespace subdromos::core {
std::string Page::title() const {
    switch(view) {
        case View::Login: return "Login";
        case View::Albums: return "Albums";
        case View::Songs: return "Songs";
        case View::Artists: return "Artists";
        case View::Playlists: return "Playlists";
        case View::Settings: return "Settings";
        case View::Album:
        case View::Artist:
        case View::Playlist: return collection.name;
    }
    return {};
}

void PageHistory::open(Page page) {
    const Page &shown = current();
    if(page.view == shown.view && page.collection.ref == shown.collection.ref) return;
    page.section = page.has_collection() ? shown.section : page.view;

    pages.resize(position + 1);
    pages.push_back(std::move(page));
    if(pages.size() > max_pages) pages.erase(pages.begin());
    position = pages.size() - 1;
}

bool PageHistory::back() {
    if(position == 0) return false;
    --position;
    return true;
}

bool PageHistory::forward() {
    if(!has_next()) return false;
    ++position;
    return true;
}

void PageHistory::reset(View view) {
    pages.assign(1, Page{.view = view});
    position = 0;
}
}
