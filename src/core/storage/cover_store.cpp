/**
 * @file
 * @brief Implementation of CoverStore.
 */

#include "cover_store.hpp"
#include "files.hpp"
#include "net/subsonic_auth.hpp"

#include <iostream>
#include <system_error>
#include <utility>

namespace subdromos::core {
std::filesystem::path default_covers_path() {
    const std::filesystem::path cache = cache_directory();
    return cache.empty() ? cache : cache / "covers";
}

CoverStore::CoverStore(std::filesystem::path directory)
    : DiskCache(std::move(directory), max_age, default_limit_mb * megabyte) {}

std::string CoverStore::prefix(const std::string &server) { return net::auth::md5_hash(server).substr(0, 12) + '-'; }

std::string CoverStore::file_name(const std::string &prefix, const std::string &cover_art, int size) {
    return prefix + net::auth::md5_hash(cover_art + '\n' + std::to_string(size));
}

std::filesystem::path CoverStore::check_file(const std::string &prefix) const {
    return directory / ("checked-" + prefix + "covers");
}

std::unordered_set<std::string> CoverStore::covers_to_check(const std::string &prefix) const {
    std::unordered_set<std::string> names;
    if(directory.empty()) return names;

    std::error_code code;
    const auto checked = std::filesystem::last_write_time(check_file(prefix), code);
    if(!code && FileClock::now() - checked < check_interval) return names;

    code.clear();
    std::filesystem::directory_iterator it(directory, code);
    for(; !code && it != std::filesystem::directory_iterator(); it.increment(code)) {
        std::string name = it->path().filename().string();
        if(name.starts_with(prefix)) names.insert(std::move(name));
    }
    return names;
}

void CoverStore::finish_check(const std::string &prefix, const std::unordered_set<std::string> &unused) {
    if(directory.empty()) return;

    std::lock_guard lock(mutex);
    std::error_code code;
    for(const std::string &name : unused) {
        std::filesystem::remove(directory / name, code);
        if(code) std::cerr << "[WARN] Cannot delete an unused cover: " << code.message() << "\n";
    }
    write_private_file(check_file(prefix), "", false);
    apply_limit();
}

}
