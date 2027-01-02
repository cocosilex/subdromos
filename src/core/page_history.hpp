/**
 * @file
 * @brief Displayed page, and the pages to which the user can return.
 */
#pragma once

#include "core/library/library.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace subdromos::core {
struct AppState;

/** @brief Page displayed by the window. */
enum class View {
    Login, ///< Login form.
    Albums, ///< Grid of albums.
    Album, ///< Page of library.opened_album.
    Songs, ///< List of songs.
    Artists, ///< Grid of artists.
    Artist, ///< Page of library.opened_artist.
    Playlists, ///< Grid of playlists.
    Playlist, ///< Page of library.opened_playlist.
    Settings ///< Settings page.
};

/** @brief A page, with what is needed to display it again. */
struct Page {
    View view = View::Login; ///< Type of the page.
    Collection collection = {}; ///< Album, artist or playlist displayed. Unused by the other pages.
    View section = view; ///< Entry of the sidebar to which the page belongs. Set by PageHistory::open().

    /**
     * @brief Tells whether the page displays a single album, artist or playlist.
     * @return true if collection is used.
     */
    bool has_collection() const { return view == View::Album || view == View::Artist || view == View::Playlist; }
    /**
     * @brief Returns the name of the page, as shown by the button that returns to it.
     * @return The name of the collection, or of the type of page.
     */
    std::string title() const;
};

/** @brief Visited pages, as in a web browser. Never empty. Main thread only. */
class PageHistory {
public:
    /**
     * @brief Returns the displayed page.
     * @return The page, valid until the history is changed.
     */
    const Page &current() const { return pages[position]; }
    /**
     * @brief Returns the type of the displayed page.
     * @return The type.
     */
    View view() const { return current().view; }
    /**
     * @brief Returns the page displayed by back().
     * @return The page, valid until the history is changed, or nullptr if there is none.
     */
    const Page *previous() const { return position > 0 ? &pages[position - 1] : nullptr; }
    /**
     * @brief Tells whether back() was used since the last page was opened.
     * @return true if there is a next page.
     */
    bool has_next() const { return position + 1 < pages.size(); }

    /**
     * @brief Displays a page and forgets the next ones. Does nothing if it is already displayed. The page of a
     * collection belongs to the same section as the current page, any other page is its own section.
     * @param page Page to display.
     */
    void open(Page page);
    /**
     * @brief Returns to the previous page.
     * @return false if there is none.
     */
    bool back();
    /**
     * @brief Returns to the page left by back().
     * @return false if there is none.
     */
    bool forward();
    /**
     * @brief Displays a page and forgets all others.
     * @param view Type of the page, which must not need a collection.
     */
    void reset(View view);

    static constexpr std::size_t max_pages = 100; ///< Number of pages kept, the oldest ones are forgotten.

private:
    std::vector<Page> pages{Page{}}; ///< Visited pages, the oldest first.
    std::size_t position = 0; ///< Index of the displayed page.
};

/**
 * @brief Returns to the previous page, if any, and loads its content again if it was replaced. Main thread only.
 * @param state Application state.
 */
void go_back(AppState &state);
/**
 * @brief Returns to the page left by go_back(), if any. Main thread only.
 * @param state Application state.
 */
void go_forward(AppState &state);
}
