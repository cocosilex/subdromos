/**
 * @file
 * @brief Implementation of ImageCache.
 */

#include "ui/rendering/image_cache.hpp"
#include "ui/rendering/blur.hpp"
#include "core/state.hpp"

#include <GL/gl.h>
#include <stb_image.h>

#include <algorithm>
#include <iterator>
#include <memory>
#include <mutex>
#include <utility>

namespace subdromos::ui {
namespace {
/** @brief Maximum number of simultaneous downloads. Leaves a worker for the other requests if the server is slow. */
constexpr int max_in_flight = core::AppState::worker_count - 1;
static_assert(max_in_flight > 0);
constexpr double retry_delay = 30.0; ///< In seconds.
constexpr int blur_divisor = 12; ///< Image size divided by the blur radius.
/** @brief Size of blurred images, which have no detail left whatever the displayed size. */
constexpr int blurred_size = core::cover_sizes[1];

/**
 * @brief Rounds up to a few fixed sizes, so that similar layouts share the same images.
 * @param pixels Displayed size.
 * @return Size to request from the server.
 */
int size_for(float pixels) {
    for(const int size : core::cover_sizes) {
        if(pixels <= static_cast<float>(size)) return size;
    }
    return *std::rbegin(core::cover_sizes);
}
}

void delete_texture(const Image &image) {
    if(image.texture == ImTextureID_Invalid) return;
    const GLuint texture = static_cast<GLuint>(image.texture);
    glDeleteTextures(1, &texture);
}

ImTextureID create_texture(const unsigned char *pixels, int width, int height) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    return static_cast<ImTextureID>(texture);
}

const Image *ImageCache::get(core::AppState &state, const std::string &cover_art, float pixels, bool blurred) {
    if(cover_art.empty() || cancel) return nullptr;

    const int size = blurred ? blurred_size : size_for(pixels);
    const std::string key = cover_art + "@" + std::to_string(size) + (blurred ? "@blur" : "");

    const auto found = index.find(key);
    if(found != index.end()) {
        Entry &entry = *found->second;
        entries.splice(entries.begin(), entries, found->second);
        entry.last_used_frame = ImGui::GetFrameCount();

        if(entry.status == Status::Ready) return &entry.image;
        if(entry.status == Status::Loading || ImGui::GetTime() < entry.retry_time) return nullptr;
    }

    if(in_flight >= max_in_flight) return nullptr;

    if(found != index.end()) {
        found->second->status = Status::Loading;
    } else {
        entries.push_front(Entry{.key = key, .last_used_frame = ImGui::GetFrameCount()});
        index[key] = entries.begin();
    }
    ++in_flight;

    std::string url, server;
    {
        std::lock_guard lock(state.session_mut);
        url = state.session.build_url("getCoverArt.view", {{"id", cover_art}, {"size", std::to_string(size)}});
        server = state.session.server();
    }
    // Blurred images are stored as received, and share the file of the sharp image of the same size.
    std::string file = state.store_covers ? core::CoverStore::file_name(server, cover_art, size) : std::string();

    state.threadpool.enqueue([&state, &cancel = cancel, key, blurred, url = std::move(url), file = std::move(file),
                              request_generation = generation](net::SubsonicClient &client) {
        std::shared_ptr<unsigned char> decoded;
        int width = 0, height = 0;

        std::string data;
        const auto decode = [&] {
            int channels = 0;
            decoded.reset(stbi_load_from_memory(reinterpret_cast<const stbi_uc *>(data.data()),
                                                static_cast<int>(data.size()), &width, &height, &channels, 4),
                          stbi_image_free);
            return decoded != nullptr;
        };

        // A damaged file is replaced by a new download.
        const bool stored = !file.empty() && !cancel && state.cover_store.load(file, data) && decode();
        if(!stored && client.download(url, data, cancel) && decode() && !file.empty()) {
            state.cover_store.save(file, data);
        }
        if(decoded && blurred) blur_image(decoded.get(), width, height, std::max(width, height) / blur_divisor);

        core::push_event(state, [key, request_generation, decoded, width, height](core::AppState &app) {
            app.images.finish(key, request_generation, decoded.get(), width, height);
        });
    });

    return nullptr;
}

void ImageCache::finish(const std::string &key, std::uint64_t request_generation, const unsigned char *pixels,
                        int width, int height) {
    --in_flight;

    const auto found = index.find(key);
    if(request_generation != generation || found == index.end()) return;

    Entry &entry = *found->second;
    if(!pixels) {
        entry.status = Status::Failed;
        entry.retry_time = ImGui::GetTime() + retry_delay;
        return;
    }

    entry.image = {create_texture(pixels, width, height), width, height};
    entry.status = Status::Ready;
    entry.bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    used += entry.bytes;

    evict();
}

// Runs between frames, when no pending draw command refers to the deleted textures.
void ImageCache::evict() {
    // Images displayed in the last frame are kept even when over budget, as they would immediately be
    // downloaded again.
    const int last_frame = ImGui::GetFrameCount();

    auto it = entries.end();
    while(used > budget_bytes && it != entries.begin()) {
        --it;
        if(it->last_used_frame >= last_frame) break; // All preceding entries are at least as recent
        if(it->status == Status::Loading) continue;

        delete_texture(it->image);
        used -= it->bytes;
        index.erase(it->key);
        it = entries.erase(it);
    }
}

void ImageCache::clear() {
    for(const Entry &entry : entries) {
        delete_texture(entry.image);
    }
    entries.clear();
    index.clear();
    used = 0;
    ++generation;
}

void ImageCache::shutdown() {
    cancel = true;
    clear();
}

}
