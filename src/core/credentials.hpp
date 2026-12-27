/**
 * @file
 * @brief Server credentials and private file storage.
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

    /** @brief Erases all fields. */
    void wipe() {
        wipe_string(server_url);
        wipe_string(username);
        wipe_string(password);
    }

    /** @brief Erases all fields. */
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
 * @brief Atomically replaces a file, which is readable by its owner only. Creates the parent directory
 * if needed.
 * @param path Destination file.
 * @param content New content.
 * @return true on success. On failure, the previous file is preserved.
 */
bool write_private_file(const std::filesystem::path &path, const std::string &content);

/**
 * @brief Returns the path of the credentials file, under XDG_CONFIG_HOME or ~/.config, falling back to
 * the current directory.
 * @return The path.
 */
std::filesystem::path default_credentials_path();
}
