/**
 * @file
 * @brief Directory for the tests that access the disk.
 */
#pragma once

#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>

namespace subdromos::tests {
/** @brief New empty directory, deleted with its content on destruction. */
class TemporaryDirectory {
public:
    /**
     * @brief Creates the directory.
     * @throws std::runtime_error if it cannot be created.
     */
    TemporaryDirectory() {
        std::string name = (std::filesystem::temp_directory_path() / "subdromos-test-XXXXXX").string();
        if(!mkdtemp(name.data())) throw std::runtime_error("Cannot create a temporary directory");
        directory = name;
    }
    /** @brief Deletes the directory. */
    ~TemporaryDirectory() {
        std::error_code code;
        std::filesystem::remove_all(directory, code);
    }

    /** @brief Not copyable, as the directory has a single owner. */
    TemporaryDirectory(const TemporaryDirectory &) = delete;
    /** @brief Not copy assignable. */
    TemporaryDirectory &operator=(const TemporaryDirectory &) = delete;

    /**
     * @brief Returns the location of the directory.
     * @return The path.
     */
    const std::filesystem::path &path() const { return directory; }

private:
    std::filesystem::path directory; ///< Location.
};
}
