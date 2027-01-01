/**
 * @file
 * @brief Implementation of DiskCache.
 */

#include "disk_cache.hpp"
#include "files.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <system_error>
#include <utility>
#include <vector>

namespace subdromos::core {
DiskCache::DiskCache(std::filesystem::path directory, std::chrono::hours max_unused, std::uintmax_t limit)
    : directory(std::move(directory)), max_unused(max_unused), limit_bytes(limit) {}

bool DiskCache::load(const std::string &name, std::string &data) const {
    data.clear();
    if(directory.empty()) return false;

    const std::filesystem::path path = directory / name;
    std::ifstream file(path, std::ios::binary);
    if(!file.is_open()) return false;
    data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    if(file.bad() || data.empty()) return false;

    // The modification time is the one of the last use, as access times are not reliable. If this fails, the file is
    // only deleted sooner.
    std::error_code code;
    std::filesystem::last_write_time(path, FileClock::now(), code);
    return true;
}

void DiskCache::save(const std::string &name, const std::string &data) {
    if(directory.empty()) return;
    const std::filesystem::path path = directory / name;

    std::lock_guard lock(mutex);
    std::error_code code;
    const std::uintmax_t size = std::filesystem::file_size(path, code);
    const std::uintmax_t previous = code ? 0 : size;
    // A file damaged by a power failure is downloaded again, so there is no need to wait for the disk.
    if(!write_private_file(path, data, false)) return;

    used = used - std::min<std::uintmax_t>(previous, used) + data.size();
    // Leaves some room, so that the directory is not read again for each new file.
    const std::uintmax_t limit = limit_bytes;
    if(limit > 0 && used > limit) {
        trim(limit / 10 * 9);
    } else if(FileClock::now() >= next_cleanup) {
        apply_limit();
    }
}

void DiskCache::scan() {
    std::lock_guard lock(mutex);
    apply_limit();
}

void DiskCache::clear() {
    std::lock_guard lock(mutex);
    trim(0);
}

void DiskCache::apply_limit() {
    const std::uintmax_t limit = limit_bytes;
    trim(limit > 0 ? limit : std::numeric_limits<std::uintmax_t>::max());
}

void DiskCache::trim(std::uintmax_t target) {
    if(directory.empty()) return;

    /** @brief A stored file. */
    struct File {
        std::filesystem::path path; ///< Location.
        std::filesystem::file_time_type last_used; ///< Time of the last use.
        std::uintmax_t size; ///< In bytes.
    };
    std::vector<File> files;
    std::uintmax_t total = 0;

    std::error_code code;
    std::filesystem::directory_iterator it(directory, code);
    for(; !code && it != std::filesystem::directory_iterator(); it.increment(code)) {
        std::error_code file_code;
        if(!it->is_regular_file(file_code)) continue;
        const std::uintmax_t size = it->file_size(file_code);
        if(file_code) continue;
        const auto last_used = it->last_write_time(file_code);
        if(file_code) continue;
        files.push_back({it->path(), last_used, size});
        total += size;
    }
    if(code && code != std::errc::no_such_file_or_directory) {
        std::cerr << "[WARN] Cannot read a cache: " << code.message() << "\n";
    }

    std::sort(files.begin(), files.end(), [](const File &a, const File &b) { return a.last_used < b.last_used; });
    const auto now = FileClock::now();
    for(const File &file : files) {
        // With a target of 0, empty files left by a failure are deleted too.
        if(target > 0 && total <= target && now - file.last_used <= max_unused) break;
        std::filesystem::remove(file.path, code);
        if(code) {
            std::cerr << "[WARN] Cannot delete a cached file: " << code.message() << "\n";
            continue;
        }
        total -= file.size;
    }
    used = total;
    next_cleanup = now + cleanup_interval;
}

}
