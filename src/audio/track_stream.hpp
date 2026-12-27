/**
 * @file
 * @brief Encoded track that can be read while it downloads.
 */
#pragma once

#include "net/subsonic_client.hpp"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

namespace subdromos::audio {

/**
 * @brief An encoded track that can be read while it is still being downloaded.
 *
 * Received data is kept in memory until close(), so seeking backwards never requires the network.
 * open(), read(), seek() and close() must be called from a single thread. cancel() is thread-safe.
 */
class TrackStream {
public:
    /** @brief Creates a closed stream. */
    TrackStream() = default;
    /** @brief Closes the stream. */
    ~TrackStream();

    /** @brief Not copyable, as the download thread refers to the object. */
    TrackStream(const TrackStream &) = delete;
    /** @brief Not copy assignable. */
    TrackStream &operator=(const TrackStream &) = delete;

    /**
     * @brief Starts the download on a dedicated thread. The stream must be closed beforehand.
     * @param url Address of the track.
     */
    void open(std::string url);
    /** @brief Cancels the download, waits for its thread to finish and releases the data. */
    void close();

    /** @brief Aborts the download and unblocks any pending read. Remains in effect until allow() is called. */
    void cancel();
    /** @brief Clears a previous cancellation. */
    void allow() { cancel_requested = false; }
    /**
     * @brief Returns whether cancel() is in effect.
     * @return true if cancelled.
     */
    bool cancelled() const { return cancel_requested; }

    /**
     * @brief Blocks until the requested bytes are available.
     * @param out Destination of at least @p size bytes.
     * @param size Number of bytes requested.
     * @return Number of bytes copied, less than @p size only at the end of the data, or 0 after a cancellation.
     */
    std::size_t read(void *out, std::size_t size);
    /**
     * @brief Moves the read position. The target may lie beyond the downloaded data, in which case the
     * next read blocks.
     * @param target Offset from the start in bytes.
     * @return false if the target is out of bounds.
     */
    bool seek(std::int64_t target);
    /**
     * @brief Returns the read position in bytes.
     * @return Offset from the start.
     */
    std::int64_t position() const { return static_cast<std::int64_t>(cursor); }

    /**
     * @brief Returns the number of bytes downloaded.
     * @return Size in bytes.
     */
    std::size_t downloaded() const;
    /**
     * @brief Returns the number of bytes downloaded beyond the read position.
     * @return Size in bytes.
     */
    std::size_t ahead() const;
    /**
     * @brief Returns the total size in bytes, or 0 if the server did not provide it.
     * @return Size in bytes.
     */
    std::size_t total_size() const;

    /**
     * @brief Returns whether the download has ended, successfully or not.
     * @return true once the download has ended.
     */
    bool finished() const;
    /**
     * @brief Returns whether the download ended in failure.
     * @return true if the download failed.
     */
    bool failed() const;

private:
    net::SubsonicClient client; ///< Used by the download thread only.
    std::thread thread; ///< Download thread.
    std::atomic<bool> cancel_requested{false}; ///< Aborts the download and pending reads.
    std::size_t cursor = 0; ///< Read position, used by the reading thread only.

    mutable std::mutex mut; ///< Guards the members below.
    std::condition_variable changed; ///< Signalled on new data, completion and cancellation.
    std::string data; ///< Downloaded bytes.
    std::size_t expected_size = 0; ///< Size announced by the server, 0 if unknown.
    bool is_finished = true; ///< The download has ended.
    bool has_failed = false; ///< The download ended in failure.
};

}
