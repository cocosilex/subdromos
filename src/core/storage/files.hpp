/**
 * @file
 * @brief Location and writing of the files of the application.
 */
#pragma once

#include <filesystem>
#include <string>

namespace subdromos::core {
/**
 * @brief Returns the directory of the settings and credentials, under XDG_CONFIG_HOME or ~/.config, falling back to
 * the current directory.
 * @return The path.
 */
std::filesystem::path config_directory();

/**
 * @brief Returns the directory of the files that can be downloaded again, under XDG_CACHE_HOME or ~/.cache. Each
 * DiskCache needs its own subdirectory.
 * @return The path, empty if neither is available.
 */
std::filesystem::path cache_directory();

/**
 * @brief Atomically replaces a file, which is readable by its owner only. Creates the parent directory
 * if needed.
 * @param path Destination file.
 * @param content New content.
 * @param durable Waits until the content is on the disk. Otherwise, a power failure may leave a damaged file.
 * @return true on success. On failure, the previous file is preserved.
 */
bool write_private_file(const std::filesystem::path &path, const std::string &content, bool durable = true);
}
