/**
 * @file
 * @brief Authenticated URLs of a Subsonic session.
 */
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace subdromos::net {
/** @brief Unencoded key/value pairs. Encoding is handled by SubsonicSession::build_url(). */
using QueryParams = std::vector<std::pair<std::string, std::string>>;

/**
 * @brief Percent-encodes all characters except those unreserved in RFC 3986.
 * @param value String to encode.
 * @return The encoded string.
 */
std::string url_encode(const std::string &value);

/**
 * @brief Cleans up a server address typed by the user: removes surrounding spaces and trailing slashes, and ensures
 * that it has a scheme, as curl would otherwise assume http.
 * @param url Address, with or without a scheme.
 * @param force_https Replaces http with https. Otherwise, the given scheme is kept, and http is used if there is none.
 * @return The base URL, empty if there is no address.
 */
std::string normalize_server_url(const std::string &url, bool force_https);

/** @brief Server address and token of a user. Only builds URLs, performs no requests. */
class SubsonicSession {
public:
    /** @brief Creates an empty session. */
    SubsonicSession() = default;
    /**
     * @brief Derives a salted token from the password, which is not kept.
     * @param url Base URL of the server.
     * @param user User name.
     * @param password Password.
     * @throws std::runtime_error if the password cannot be hashed.
     */
    SubsonicSession(std::string url, std::string user, const std::string &password);

    /**
     * @brief Builds an authenticated URL.
     * @param endpoint API endpoint, used as is.
     * @param params Unencoded query parameters.
     * @return The URL.
     */
    std::string build_url(const std::string &endpoint, const QueryParams &params = {}) const;

    /**
     * @brief Returns the base URL of the server.
     * @return The URL, empty without a session.
     */
    const std::string &server() const { return server_url; }
    /**
     * @brief Returns the user name.
     * @return The name, empty without a session.
     */
    const std::string &user_name() const { return user; }

private:
    std::string server_url; ///< Base URL, used as is, see normalize_server_url().
    std::string user; ///< User name.
    std::string password_hash; ///< MD5 of the password followed by the salt.
    std::string salt; ///< Random salt of the token.
    std::string client_name = "subdromos"; ///< Client identifier sent to the server.
    std::string api_version = "1.16.1"; ///< API version sent to the server.
};

}
