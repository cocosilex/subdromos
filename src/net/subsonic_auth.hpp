/**
 * @file
 * @brief Authentication against an OpenSubsonic server.
 */
#pragma once

#include "core/state.hpp"

#include <stdexcept>
#include <string>

namespace subdromos::net::auth {
/** @brief Authentication error. */
struct SubsonicAuthError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

/**
 * @brief Generates a random alphanumeric salt.
 * @param length Number of characters.
 * @return The salt.
 */
std::string generate_salt(std::size_t length = 12);
/**
 * @brief Computes an MD5 digest.
 * @param input Data to hash.
 * @return The digest in lowercase hexadecimal.
 * @throws std::runtime_error if the digest cannot be computed.
 */
std::string md5_hash(const std::string &input);

/**
 * @brief Checks the credentials of state.creds in the background.
 *
 * On success, stores the session, saves the credentials, wipes state.creds and shows the albums.
 * On failure, sets state.error_message. Main thread only.
 * @param state Application state.
 * @throws std::runtime_error if the password cannot be hashed.
 */
void login(core::AppState &state);
}
