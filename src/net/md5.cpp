/**
 * @file
 * @brief Implementation of MD5 digests.
 */

#include "md5.hpp"

#include <openssl/evp.h>

#include <cstddef>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace subdromos::net {
std::string md5_hash(const std::string &input) {
    unsigned char digest[16];
    size_t digest_len = 0;

    if(EVP_Q_digest(nullptr, "MD5", nullptr, input.data(), input.size(), digest, &digest_len) != 1) {
        throw std::runtime_error("EVP_Q_digest failed for MD5");
    }

    std::ostringstream ss;
    ss << std::hex << std::setfill('0');

    for(size_t i = 0; i < digest_len; ++i) {
        ss << std::setw(2) << static_cast<int>(digest[i]);
    }

    return ss.str();
}
}
