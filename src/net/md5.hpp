/**
 * @file
 * @brief MD5 digests, for the tokens of the Subsonic API and for file names.
 */
#pragma once

#include <string>

namespace subdromos::net {
/**
 * @brief Computes an MD5 digest.
 * @param input Data to hash.
 * @return The digest in lowercase hexadecimal.
 * @throws std::runtime_error if the digest cannot be computed.
 */
std::string md5_hash(const std::string &input);
}
