/**
 * @file
 * @brief Local copy of the server's library.
 */
#pragma once

#include "audio/player.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace subdromos::core {
struct AppState;

/** @brief A track with its place in an album. */
struct Song {
    audio::Track track; ///< Playable track.
    std::string album; ///< Album name.
    int number = 0; ///< Position on the disc, 0 if unknown.
    int disc = 0; ///< Disc number, 0 if unknown.
};

/** @brief Type of a collection. Each kind has its own identifiers, which may overlap on some servers. */
enum class CollectionKind {
    Album, ///< An album.
    Playlist, ///< A playlist.
    Artist ///< An artist.
};

/** @brief Unique reference to a collection. */
struct CollectionRef {
    CollectionKind kind = CollectionKind::Album; ///< Type of the collection.
    std::string id; ///< Server identifier.

    /**
     * @brief Compares both kind and identifier.
     * @return true if both are equal.
     */
    bool operator==(const CollectionRef &) const = default;
};

/** @brief Summary of an album, playlist or artist, without its content. */
struct Collection {
    CollectionRef ref; ///< Reference to the collection.
    std::string name; ///< Display name.
    std::string author; ///< Artist of an album or owner of a playlist, empty for an artist.
    std::string cover_art; ///< Identifier for getCoverArt, may be empty.
    int count = 0; ///< Number of songs, or number of albums for an artist.
};

/** @brief Album or playlist displayed on its own page. */
struct OpenedCollection {
    Collection info; ///< Summary of the collection.
    std::vector<Song> songs; ///< Content, may be the previous version while loading.
    bool loading = false; ///< A request is in progress.
    std::string error; ///< Only set if there are no songs to display.
    bool from_artist = false; ///< Opened from an artist page, to which the back button returns.
};

/** @brief Artist displayed on their own page. */
struct OpenedArtist {
    Collection info; ///< Summary of the artist.
    std::vector<Collection> albums; ///< Albums, may be the previous version while loading.
    bool loading = false; ///< A request is in progress.
    std::string error; ///< Only set if there are no albums to display.
    bool scroll_to_top = false; ///< Set when the page is opened, but not when returning from an album.
};

/**
 * @brief List refreshed in the background. The first load shows the items as they arrive, in the order of the
 * server. A refresh only replaces them once the new version is complete.
 * @tparam T Item type.
 */
template<typename T>
struct RemoteList {
    std::vector<T> items; ///< Sorted alphabetically once complete.
    bool complete = false; ///< False until all items were received for the first time.
    std::string error; ///< Set if the first load failed. Clearing it resumes the load.
    std::chrono::steady_clock::time_point next_refresh =
        std::chrono::steady_clock::time_point::min(); ///< When the next refresh is due.

    // Detection of changes, unused by playlists
    std::string version; ///< State of the server's library when the items were requested, empty if unknown.
    std::string next_version; ///< Same as version, for the load in progress.
    bool version_checked = false; ///< The state was requested for the load in progress.
    std::chrono::steady_clock::time_point loaded_at; ///< When the items were last replaced.

    // Request in progress
    bool loading = false; ///< A request is in progress, or the items are being sorted.
    std::vector<T> received; ///< Pages of a refresh received so far, unsorted. Unused by the first load.
    std::unordered_set<std::string> received_ids; ///< Identifiers of the received items.
    std::size_t offset = 0; ///< Start of the next page, counting invalid entries.
};

/** @brief One line of lyrics. */
struct LyricsLine {
    float start = 0.0f; ///< Time at which it is sung, in seconds. Unused without synchronization.
    std::string text; ///< Content, empty between verses.
};

/** @brief Lyrics of a song. */
struct Lyrics {
    std::string song_id; ///< Song they were requested for, empty if none.
    bool synced = false; ///< The lines have a start time, by which they are sorted.
    std::vector<LyricsLine> lines; ///< Content, empty if the song has no lyrics.
    bool loading = false; ///< A request is in progress.
    std::string error; ///< Why the request failed.
};

/** @brief Local copy of the server's library. Must be accessed from the main thread only. */
struct Library {
    RemoteList<Collection> albums; ///< All albums, loaded in pages.
    RemoteList<Song> songs; ///< All songs, loaded in pages.
    RemoteList<Collection> artists; ///< All artists, loaded in a single request.
    RemoteList<Collection> playlists; ///< All playlists, loaded in a single request.

    OpenedCollection opened_album; ///< Shown by View::Album.
    OpenedCollection opened_playlist; ///< Shown by View::Playlist.
    OpenedArtist opened_artist; ///< Shown by View::Artist.

    Lyrics lyrics; ///< Last lyrics requested by update_lyrics().

    std::optional<CollectionRef> starting; ///< Collection to play once its songs are received.
    bool starting_shuffled = false; ///< The artist in starting will be shuffled. Unused for other kinds.
    std::string play_error; ///< Why the last play_collection() call failed.

    bool checking_covers = false; ///< update_stored_covers() is in progress.
    std::chrono::steady_clock::time_point next_cover_check =
        std::chrono::steady_clock::time_point::min(); ///< When update_stored_covers() may run again.

    std::uint64_t generation = 0; ///< Incremented on reset to discard outdated responses.

    /** @brief Discards all content and invalidates the requests in progress. */
    void reset();
};

/**
 * @brief Keeps the album list up to date.
 *
 * To be called on every frame while the list is displayed: it loads the list, one page after the
 * other, then refreshes it periodically. Has no effect while a request is in progress or after an
 * error. Main thread only.
 * @param state Application state.
 */
void update_albums(AppState &state);
/**
 * @brief Keeps the song list up to date. Same contract as update_albums().
 * @param state Application state.
 */
void update_songs(AppState &state);
/**
 * @brief Keeps the artist list up to date. Same contract as update_albums(), in a single request.
 * @param state Application state.
 */
void update_artists(AppState &state);
/**
 * @brief Keeps the playlist list up to date. Same contract as update_albums(), in a single request.
 * @param state Application state.
 */
void update_playlists(AppState &state);

/**
 * @brief Deletes the covers of AppState::cover_store that the server no longer uses, because the item was removed or
 * its cover replaced. To be called on every frame while logged in.
 *
 * Runs in the background once per CoverStore::check_interval. As names of files cannot be converted back to
 * identifiers, the lists of the server are requested until all files are found in them. Nothing is deleted if a
 * request fails. Has no effect if AppState::store_covers is not set. Main thread only.
 * @param state Application state.
 */
void update_stored_covers(AppState &state);

/**
 * @brief Fetches the lyrics of a song into Library::lyrics, unless they are already there. To be called on
 * every frame while they are displayed. Requires the songLyrics extension of OpenSubsonic. Main thread only.
 * @param state Application state.
 * @param song_id Server identifier of the song.
 */
void update_lyrics(AppState &state, const std::string &song_id);

/**
 * @brief Fetches the songs of an album or playlist, then replaces the queue with them. Only the most
 * recent call takes effect.
 * @param state Application state.
 * @param ref Album or playlist to play.
 */
void play_collection(AppState &state, const CollectionRef &ref);

/**
 * @brief Displays the page of an album, playlist or artist and fetches its content. If it was the last
 * one opened, the previous content remains displayed in the meantime.
 * @param state Application state.
 * @param collection Collection to open.
 */
void open_collection(AppState &state, const Collection &collection);

/**
 * @brief Replaces the queue with songs that are already loaded and starts playing.
 * @param state Application state.
 * @param songs New queue. Nothing happens if it is empty.
 * @param start_index Position of the song to play first. If not set, it is the first one, or a random one in
 * shuffle mode.
 */
void play_songs(AppState &state, const std::vector<Song> &songs, std::optional<std::size_t> start_index = std::nullopt);

/**
 * @brief Replaces the queue with songs in random order and starts playing.
 * @param state Application state.
 * @param songs Songs to shuffle. Nothing happens if it is empty.
 */
void shuffle_songs(AppState &state, std::vector<Song> songs);

/**
 * @brief Fetches the songs of all albums of the opened artist, then replaces the queue with them. Albums that
 * cannot be loaded are skipped. Library::starting refers to the artist in the meantime, and a later call to
 * this function or play_collection() takes precedence. Main thread only.
 * @param state Application state.
 * @param shuffled Plays the songs in random order, instead of album after album as displayed.
 */
void play_opened_artist(AppState &state, bool shuffled);
}
