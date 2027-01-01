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
 * The names of the files are given by file_name().
 */
class CoverStore : public DiskCache {
public:
    /**
     * @brief Creates a store, without accessing the disk.
     * @param directory Directory reserved for the store, created if needed. Nothing is stored if empty.
     */
    explicit CoverStore(std::filesystem::path directory);

    /**
     * @brief Returns the name of the file of a cover.
     * @param server Base URL of the server, as identifiers are only unique for a server.
     * @param cover_art The coverArt field of an album, artist or song.
     * @param size Size requested from the server, one of cover_sizes.
     * @return The name, which is safe whatever the identifier contains.
     * @throws std::runtime_error if the name cannot be hashed.
     */
    static std::string file_name(const std::string &server, const std::string &cover_art, int size);

    static constexpr std::uintmax_t default_limit_mb = 256; ///< Limit used if none is chosen, in megabytes.
    static constexpr std::uintmax_t max_limit_mb = 1024 * 1024; ///< Highest limit that can be chosen, in megabytes.
    static constexpr std::chrono::hours max_unused{24 * 30}; ///< Time without use after which a cover is deleted.
};

}
