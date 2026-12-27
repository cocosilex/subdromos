/**
 * @file
 * @brief System fonts for scripts missing from the embedded font.
 */
#pragma once

#include "imgui.h"

#include <cstddef>
#include <vector>

namespace subdromos::ui {

/**
 * @brief Extends a font with fonts installed on the system.
 *
 * Files are memory-mapped rather than read, as they can be large and only a few glyphs are used.
 * Must be destroyed after the ImGui context, which refers to the mapped files.
 */
class FallbackFonts {
public:
    /** @brief Creates an object without mappings. */
    FallbackFonts() = default;
    /** @brief Unmaps the font files. */
    ~FallbackFonts();

    /** @brief Not copyable, as it owns the mappings. */
    FallbackFonts(const FallbackFonts &) = delete;
    /** @brief Not copy assignable. */
    FallbackFonts &operator=(const FallbackFonts &) = delete;

    /**
     * @brief Merges installed fonts into a font. Has no effect if no suitable font is installed.
     * @param font Target, must have been added from memory.
     */
    void merge_into(ImFont *font);

    /**
     * @brief Removes the font files from memory if glyphs were read during the frame. They are in the atlas from
     * then on, and the files are read again when others are needed.
     * Must be called on each frame, after ImGui::Render() and before the backend uploads the atlas.
     */
    void release_after_use();

private:
    /** @brief A memory-mapped file. */
    struct Mapping {
        void *data = nullptr; ///< Start of the mapping, nullptr on failure.
        std::size_t size = 0; ///< Length in bytes.
    };

    std::vector<Mapping> mappings; ///< Mappings released by the destructor.

    /**
     * @brief Maps a file and records the mapping.
     * @param path File to map.
     * @return The mapping, empty on failure.
     */
    Mapping map_file(const char *path);

    /** @brief Removes the pages of all mapped files from memory. The mappings remain valid. */
    void release_pages();
};

}
