/**
 * @file
 * @brief Implementation of TrackStream.
 */

#include "track_stream.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace subdromos::audio {
namespace {
/** @brief Upper bound on the memory reserved in advance from the size announced by the server. */
constexpr std::size_t max_reserved = 512 * 1024 * 1024;
}

TrackStream::~TrackStream() { close(); }

void TrackStream::open(std::string url) {
    is_finished = false; // No lock needed: the download thread does not exist yet

    thread = std::thread([this, url = std::move(url)] {
        const bool ok = client.download(
            url,
            [this](const char *bytes, std::size_t size, std::size_t total) {
                {
                    std::lock_guard lock(mut);
                    if(data.empty() && total > 0) {
                        expected_size = total;
                        data.reserve(std::min(total, max_reserved));
                    }
                    data.append(bytes, size);
                }
                changed.notify_all();
            },
            cancel_requested);

        {
            std::lock_guard lock(mut);
            is_finished = true;
            has_failed = !ok;
        }
        changed.notify_all();
    });
}

void TrackStream::close() {
    if(thread.joinable()) {
        cancel();
        thread.join();
    }

    std::string().swap(data);
    expected_size = 0;
    cursor = 0;
    is_finished = true;
    has_failed = false;
}

void TrackStream::cancel() {
    {
        // The lock prevents a reader that is about to wait from missing the notification.
        std::lock_guard lock(mut);
        cancel_requested = true;
    }
    changed.notify_all();
}

std::size_t TrackStream::read(void *out, std::size_t size) {
    std::unique_lock lock(mut);
    changed.wait(lock, [&] {
        return is_finished || cancel_requested || (data.size() >= cursor && data.size() - cursor >= size);
    });

    if(cancel_requested || cursor >= data.size()) return 0;

    const std::size_t count = std::min(size, data.size() - cursor);
    std::memcpy(out, data.data() + cursor, count);
    cursor += count;
    return count;
}

bool TrackStream::seek(std::int64_t target) {
    if(target < 0) return false;

    std::lock_guard lock(mut);
    const std::size_t position = static_cast<std::size_t>(target);
    if(is_finished ? position > data.size() : (expected_size > 0 && position > expected_size)) return false;

    cursor = position;
    return true;
}

std::size_t TrackStream::downloaded() const {
    std::lock_guard lock(mut);
    return data.size();
}

std::size_t TrackStream::ahead() const {
    std::lock_guard lock(mut);
    return data.size() > cursor ? data.size() - cursor : 0;
}

std::size_t TrackStream::total_size() const {
    std::lock_guard lock(mut);
    return is_finished ? data.size() : expected_size;
}

bool TrackStream::finished() const {
    std::lock_guard lock(mut);
    return is_finished;
}

bool TrackStream::failed() const {
    std::lock_guard lock(mut);
    return has_failed;
}

}
