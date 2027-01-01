/**
 * @file
 * @brief Implementation of CoverStore.
 */

#include "cover_store.hpp"
#include "files.hpp"
#include "net/md5.hpp"

#include <utility>

namespace subdromos::core {
std::filesystem::path default_covers_path() {
    const std::filesystem::path cache = cache_directory();
    return cache.empty() ? cache : cache / "covers";
}

CoverStore::CoverStore(std::filesystem::path directory)
    : DiskCache(std::move(directory), max_unused, default_limit_mb * megabyte) {}

std::string CoverStore::file_name(const std::string &server, const std::string &cover_art, int size) {
    return net::md5_hash(server).substr(0, 12) + '-' + net::md5_hash(cover_art + '\n' + std::to_string(size));
}

}
