/**
 * @file
 * @brief Implementation of file locations and writing.
 */

#include "files.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <system_error>
#include <unistd.h>

namespace subdromos::core {
std::filesystem::path config_directory() {
    const char *xdg_config = std::getenv("XDG_CONFIG_HOME");
    if(xdg_config && *xdg_config != '\0') return std::filesystem::path(xdg_config) / "subdromos";

    const char *home = std::getenv("HOME");
    if(home && *home != '\0') return std::filesystem::path(home) / ".config" / "subdromos";

    return std::filesystem::current_path();
}

std::filesystem::path cache_directory() {
    // Relative paths are invalid according to the XDG specification.
    const char *xdg_cache = std::getenv("XDG_CACHE_HOME");
    if(xdg_cache && *xdg_cache == '/') return std::filesystem::path(xdg_cache) / "subdromos";

    const char *home = std::getenv("HOME");
    if(home && *home != '\0') return std::filesystem::path(home) / ".cache" / "subdromos";

    return {};
}

/**
 * @brief Writes a whole buffer to a file descriptor, retrying partial and interrupted writes.
 * @param fd Open file descriptor.
 * @param data Bytes to write.
 * @return true on success.
 */
static bool write_all(int fd, const std::string &data) {
    std::size_t written = 0;
    while(written < data.size()) {
        ssize_t n = write(fd, data.data() + written, data.size() - written);
        if(n == -1) {
            if(errno == EINTR) continue;
            return false;
        }
        written += static_cast<std::size_t>(n);
    }
    return true;
}

bool write_private_file(const std::filesystem::path &path, const std::string &content, bool durable) {
    std::error_code code;

    if(path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), code);
        if(code) {
            std::cerr << "[DEBUG] create_directories failed: " << code.message() << "\n";
            return false;
        }
    }

    // mkstemp creates the file with mode 0600, so the content is never readable by other users.
    // Renaming it into place preserves the previous file if writing fails.
    std::string tmp_path = path.string() + ".XXXXXX";
    int fd = mkstemp(tmp_path.data());
    if(fd == -1) {
        std::cerr << "[DEBUG] mkstemp failed: " << std::strerror(errno) << "\n";
        return false;
    }

    bool ok = write_all(fd, content) && (!durable || fsync(fd) == 0);
    ok = (close(fd) == 0) && ok;

    if(ok) {
        std::filesystem::rename(tmp_path, path, code);
        ok = !code;
    }

    if(!ok) {
        std::cerr << "[DEBUG] saving " << path.filename() << " failed\n";
        std::filesystem::remove(tmp_path, code);
    }

    return ok;
}
}
