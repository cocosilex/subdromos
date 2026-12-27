/**
 * @file
 * @brief Implementation of SubsonicSession.
 */

#include "subsonic_session.hpp"
#include "subsonic_auth.hpp"

namespace subdromos::net {

// Percent-encodes all characters except those listed as unreserved in RFC 3986.
std::string url_encode(const std::string &value) {
    static constexpr char hex[] = "0123456789ABCDEF";

    std::string out;
    out.reserve(value.size());
    for(unsigned char c : value) {
        if((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' ||
           c == '_' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }

    return out;
}

SubsonicSession::SubsonicSession(std::string url, std::string user, const std::string &password)
    : server_url(std::move(url)), user(std::move(user)), salt(auth::generate_salt()) {
    password_hash = auth::md5_hash(password + salt);
}

std::string SubsonicSession::build_url(const std::string &endpoint, const QueryParams &params) const {
    std::string url = server_url + "/rest/" + endpoint + "?" + "u=" + url_encode(user) + "&t=" + password_hash +
                      "&s=" + salt + "&v=" + api_version + "&c=" + client_name + "&f=json";

    for(const auto &[key, value] : params) {
        url += "&" + url_encode(key) + "=" + url_encode(value);
    }

    return url;
}
}
