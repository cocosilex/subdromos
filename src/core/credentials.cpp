/**
 * @file
 * @brief Implementation of credential and private file storage.
 */

#include "credentials.hpp"

#include <openssl/crypto.h>
#include <nlohmann/json.hpp>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>
#include <iostream>
#include <unistd.h>

namespace subdromos::core {
std::optional<Credentials> load_credentials(const std::filesystem::path &path) {
    if(!std::filesystem::exists(path)) {
        return std::nullopt;
    }

    std::ifstream file(path);
    if(!file.is_open()) {
        return std::nullopt;
    }

    try {
        auto data = nlohmann::json::parse(file);

        Credentials creds;
        creds.server_url = data.value("server_url", "");
        creds.username = data.value("username", "");
        creds.password = data.value("password", "");

        return creds;
    } catch(...) {
        return std::nullopt;
    }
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

bool write_private_file(const std::filesystem::path &path, const std::string &content) {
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

    bool ok = write_all(fd, content) && fsync(fd) == 0;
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

bool save_credentials(const Credentials &creds, const std::filesystem::path &path) {
    nlohmann::json data = {
        {"server_url", creds.server_url},
        {"username", creds.username},
        {"password", creds.password},
    };
    std::string content = data.dump(4) + '\n';

    const bool ok = write_private_file(path, content);
    wipe_string(content);
    return ok;
}

std::filesystem::path default_credentials_path() {
    const char *xdg_config = std::getenv("XDG_CONFIG_HOME");
    if(xdg_config && *xdg_config != '\0') {
        return std::filesystem::path(xdg_config) / "subdromos" / "credentials.json";
    }

    const char *home = std::getenv("HOME");
    if(home && *home != '\0') {
        return std::filesystem::path(home) / ".config" / "subdromos" / "credentials.json";
    }

    return std::filesystem::current_path() / "credentials.json";
}

void wipe_string(std::string &s) {
    if(!s.empty() || s.capacity() > 0) {
        OPENSSL_cleanse(&s[0], s.capacity());
        s.clear();
        s.shrink_to_fit();
    }
}
}
