/**
 * @file
 * @brief Cover art files kept between two runs.
 */
#pragma once

#include "core/storage/disk_cache.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_set>

namespace subdromos::core {

/**
 * @brief Returns the directory of the stored covers, in cache_directory().
 * @return The path, empty if there is no such directory.
 */
std::filesystem::path default_covers_path();

inline constexpr int cover_sizes[] = {64, 128, 192, 320, 640}; ///< Sizes in which covers are requested, ascending.

/**
 * @brief Directory of cover art files, as sent by the server.
 *
 * The names of the files are given by file_name(). As for those of DiskCache, covers_to_check() and finish_check() must
 * be called on a worker and do not throw on a disk error.
 */
class CoverStore : public DiskCache {
public:
    /**
     * @brief Creates a store, without accessing the disk.
     * @param directory Directory reserved for the store, created if needed. Nothing is stored if empty.
     */
    explicit CoverStore(std::filesystem::path directory);

    /**
     * @brief Returns the start of the names of all covers of a server, as identifiers are only unique for a server.
     * @param server Base URL of the server.
     * @return The prefix.
     * @throws std::runtime_error if the prefix cannot be hashed.
     */
    static std::string prefix(const std::string &server);
    /**
     * @brief Returns the name of the file of a cover.
     * @param prefix Result of prefix().
     * @param cover_art The coverArt field of an album, artist or song.
     * @param size Size requested from the server, one of cover_sizes.
     * @return The name, which is safe whatever the identifier contains.
     * @throws std::runtime_error if the name cannot be hashed.
     */
    static std::string file_name(const std::string &prefix, const std::string &cover_art, int size);

    /**
     * @brief Starts looking for the covers that the server no longer uses.
     * @param prefix Result of prefix().
     * @return Names of the stored covers of the server, empty if they were checked less than check_interval ago.
     */
    std::unordered_set<std::string> covers_to_check(const std::string &prefix) const;
    /**
     * @brief Deletes the covers that the server no longer uses, and remembers when it was done.
     * @param prefix Result of prefix().
     * @param unused Names returned by covers_to_check(), without those still in use.
     */
    void finish_check(const std::string &prefix, const std::unordered_set<std::string> &unused);

    static constexpr std::uintmax_t default_limit_mb = 256; ///< Limit used if none is chosen, in megabytes.
    static constexpr std::uintmax_t max_limit_mb = 1024 * 1024; ///< Highest limit that can be chosen, in megabytes.
    static constexpr std::chrono::hours max_age{24 * 30}; ///< Age after which a cover is downloaded again.
    static constexpr std::chrono::hours check_interval{24}; ///< Delay between two searches for unused covers.

private:
    /**
     * @brief Returns the empty file whose modification time is the one of the last check.
     * @param prefix Result of prefix().
     * @return The path.
     */
    std::filesystem::path check_file(const std::string &prefix) const;
};

}
