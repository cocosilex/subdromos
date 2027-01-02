/**
 * @file
 * @brief Implementation of credential storage.
 */

#include "credentials.hpp"
#include "files.hpp"

#include <openssl/crypto.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <optional>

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
        creds.force_https = data.value("force_https", !creds.server_url.starts_with("http://"));

        return creds;
    } catch(...) {
        return std::nullopt;
    }
}

bool save_credentials(const Credentials &creds, const std::filesystem::path &path) {
    nlohmann::json data = {
        {"server_url", creds.server_url},
        {"username", creds.username},
        {"password", creds.password},
        {"force_https", creds.force_https},
    };
    std::string content = data.dump(4) + '\n';

    const bool ok = write_private_file(path, content);
    wipe_string(content);
    return ok;
}

std::filesystem::path default_credentials_path() { return config_directory() / "credentials.json"; }

void wipe_string(std::string &s) {
    if(!s.empty() || s.capacity() > 0) {
        OPENSSL_cleanse(&s[0], s.capacity());
        s.clear();
        s.shrink_to_fit();
    }
}
}
