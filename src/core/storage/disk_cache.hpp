/**
 * @file
 * @brief Directory of downloaded files with a limited size.
 */
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>

namespace subdromos::core {

/**
 * @brief Base of the caches kept on the disk between two runs, which adds the naming of the files.
 *
 * Thread-safe. The methods that access the disk must be called on a worker: load(), save(), scan() and clear(). None
 * of these throws on a disk error: a file that cannot be read is downloaded again. Files are read and written at once,
 * so they must fit in memory.
 */
class DiskCache {
public:
    DiskCache(const DiskCache &) = delete; ///< Not copyable, as it owns its directory.
    DiskCache &operator=(const DiskCache &) = delete; ///< Not copyable, as it owns its directory.

    /**
     * @brief Reads a file.
     * @param name Name of the file, without directory.
     * @param[out] data Content of the file.
     * @return false if the file is missing, empty, too old or cannot be read.
     */
    bool load(const std::string &name, std::string &data) const;
    /**
     * @brief Writes a file, then deletes the oldest ones if over the limit.
     * @param name Name of the file, without directory.
     * @param data Content of the file.
     */
    void save(const std::string &name, const std::string &data);

    /** @brief Measures the files and deletes those that are too old or over the limit. */
    void scan();
    /** @brief Deletes all files. */
    void clear();

    /**
     * @brief Changes the limit of the total size. Never blocks: scan() must then be called to apply a lower limit.
     * @param bytes Limit in bytes, 0 for no limit.
     */
    void set_limit(std::uintmax_t bytes) { limit_bytes = bytes; }
    /**
     * @brief Returns the limit of the total size. Never blocks.
     * @return Limit in bytes, 0 for no limit.
     */
    std::uintmax_t limit() const { return limit_bytes; }

    /**
     * @brief Returns the size of the files. Never blocks.
     * @return Size in bytes, 0 until scan() is called.
     */
    std::uintmax_t used_bytes() const { return used; }

    static constexpr std::uintmax_t megabyte = 1024 * 1024; ///< In bytes.

protected:
    using FileClock = std::filesystem::file_time_type::clock; ///< Clock of the modification times.

    /**
     * @brief Creates a cache, without accessing the disk.
     * @param directory Directory reserved for the cache, created if needed. Nothing is stored if empty.
     * @param max_age Age after which a file is ignored and deleted.
     * @param limit Initial limit of the total size in bytes, 0 for no limit.
     */
    DiskCache(std::filesystem::path directory, std::chrono::hours max_age, std::uintmax_t limit);
    /** @brief Keeps the files. Not virtual, as caches are never deleted through this class. */
    ~DiskCache() = default;

    /** @brief Deletes the files that are too old or over the limit, if there is one. Requires mutex. */
    void apply_limit();

    const std::filesystem::path directory; ///< Location of the files, empty if unavailable.
    /** @brief Held while files are written or deleted. Reading needs no lock, as files are replaced at once. */
    std::mutex mutex;

private:
    /**
     * @brief Measures the files and deletes those that are too old, then the oldest ones. Empty files are only deleted
     * when too old, so that they can be used as markers. Requires mutex.
     * @param target Total size to keep, in bytes. 0 deletes all files, including the empty ones.
     */
    void trim(std::uintmax_t target);

    const std::chrono::hours max_age; ///< Age after which a file is ignored and deleted.
    std::atomic<std::uintmax_t> used{0}; ///< Total size of the files, written under mutex.
    std::atomic<std::uintmax_t> limit_bytes; ///< Limit of the total size, 0 for none.
};

}
