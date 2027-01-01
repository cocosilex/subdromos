/**
 * @file
 * @brief Cache of cover art textures.
 */
#pragma once

#include "imgui.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <unordered_map>

namespace subdromos::core {
struct AppState;
}

namespace subdromos::ui {

/** @brief An OpenGL texture and its size. */
struct Image {
    ImTextureID texture = ImTextureID_Invalid; ///< Texture handle.
    int width = 0; ///< In pixels.
    int height = 0; ///< In pixels.
};

/**
 * @brief Uploads an image to a new texture. Requires the OpenGL context, main thread only.
 * @param pixels RGBA data.
 * @param width In pixels.
 * @param height In pixels.
 * @return The texture handle, released by the caller with delete_texture().
 */
ImTextureID create_texture(const unsigned char *pixels, int width, int height);

/**
 * @brief Deletes the texture of an image, if any. Requires the OpenGL context, main thread only.
 * @param image Image to release.
 */
void delete_texture(const Image &image);

/**
 * @brief LRU cache of cover art, stored as OpenGL textures.
 *
 * The limit applies to memory. Must be used from the main thread only.
 * Downloads and decoding run on the thread pool. If state.store_covers is set, covers are read from
 * state.cover_store when possible, and downloaded ones are added to it.
 */
class ImageCache {
public:
    /**
     * @brief Returns an image, requesting it if necessary.
     *
     * Must be called on every frame for each visible image: when too many downloads are running, the
     * request is not queued and a later call starts it.
     * @param state Application state.
     * @param cover_art The coverArt field of an album, artist or song.
     * @param pixels Displayed size.
     * @param blurred Returns a strongly blurred version, intended as a background.
     * @return The image, or nullptr until it is available. Only valid during the current frame.
     */
    const Image *get(core::AppState &state, const std::string &cover_art, float pixels, bool blurred = false);

    /** @brief Removes all images. */
    void clear();
    /** @brief Clears the cache and cancels the downloads. Must be called while the OpenGL context exists. */
    void shutdown();

    /**
     * @brief Returns the memory used by the cached textures.
     * @return Size in bytes.
     */
    std::size_t used_bytes() const { return used; }

    static constexpr std::size_t budget_bytes = 128 * 1024 * 1024; ///< Memory limit of the textures.
private:
    /** @brief Loading state of an entry. */
    enum class Status {
        Loading, ///< Download in progress.
        Ready, ///< The texture is available.
        Failed ///< Download or decoding failed.
    };

    /** @brief One cached image. */
    struct Entry {
        std::string key; ///< Cover art identifier, requested size and effect.
        Status status = Status::Loading; ///< Loading state.
        Image image; ///< Valid when status is Ready.
        std::size_t bytes = 0; ///< Texture memory.
        int last_used_frame = 0; ///< ImGui frame of the last request.
        double retry_time = 0.0; ///< ImGui time after which a failed download is retried.
    };

    std::list<Entry> entries; ///< Most recently used first.
    std::unordered_map<std::string, std::list<Entry>::iterator> index; ///< Entries by key.
    std::size_t used = 0; ///< Total texture memory.
    int in_flight = 0; ///< Downloads in progress.
    std::uint64_t generation = 0; ///< Incremented by clear() to discard outdated downloads.
    std::atomic<bool> cancel{false}; ///< Aborts the downloads.

    /**
     * @brief Stores the result of a download. Main thread only.
     * @param key Entry key.
     * @param request_generation Value of generation when the download started.
     * @param pixels RGBA data, or nullptr if the download or decoding failed.
     * @param width In pixels.
     * @param height In pixels.
     */
    void finish(const std::string &key, std::uint64_t request_generation, const unsigned char *pixels, int width,
                int height);
    /**
     * @brief Deletes the least recently used textures while over budget. Images of the last frame are kept,
     * as they would immediately be downloaded again.
     */
    void evict();
};

}
