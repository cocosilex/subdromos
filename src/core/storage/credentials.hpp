/**
 * @file
 * @brief Server credentials.
 */
#pragma once

#include <string>
#include <filesystem>
#include <optional>

namespace subdromos::core {

/**
 * @brief Overwrites the whole buffer of a string, then empties it.
 * @param s String to erase.
 */
void wipe_string(std::string &s);

/** @brief Login information, wiped from memory on destruction. */
struct Credentials {
    std::string server_url; ///< Base URL of the server.
    std::string username; ///< User name.
    std::string password; ///< Password in plain text.
    bool force_https = true; ///< Never connect without encryption, see net::normalize_server_url(). Not erased.

    /** @brief Erases the address, user name and password. */
    void wipe() {
        wipe_string(server_url);
        wipe_string(username);
        wipe_string(password);
    }

    /** @brief Erases the address, user name and password. */
    ~Credentials() { wipe(); }
};

/**
 * @brief Reads credentials from a JSON file.
 * @param path File to read.
 * @return The credentials, or std::nullopt if the file is missing or invalid.
 * @throws std::filesystem::filesystem_error if the existence of the file cannot be checked.
 */
std::optional<Credentials> load_credentials(const std::filesystem::path &path);
/**
 * @brief Writes credentials to a private JSON file, in plain text.
 * @param creds Credentials to store.
 * @param path Destination file.
 * @return true on success.
 */
bool save_credentials(const Credentials &creds, const std::filesystem::path &path);

/**
 * @brief Returns the path of the credentials file, in config_directory().
 * @return The path.
 */
std::filesystem::path default_credentials_path();
}
