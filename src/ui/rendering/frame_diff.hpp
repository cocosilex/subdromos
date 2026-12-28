/**
 * @file
 * @brief Detection of the parts of the window that change.
 */
#pragma once

#include "imgui.h"

#include <array>
#include <cstddef>
#include <vector>

namespace subdromos::ui {
/** @brief Rectangle in framebuffer pixels, from the top left corner. */
struct Region {
    int left = 0; ///< Left edge.
    int top = 0; ///< Top edge.
    int right = 0; ///< Right edge, not included.
    int bottom = 0; ///< Bottom edge, not included.

    /**
     * @brief Tells whether there are no pixels.
     * @return true if empty.
     */
    bool empty() const { return right <= left || bottom <= top; }
    /**
     * @brief Tells whether two regions have pixels in common.
     * @param other Other region.
     * @return true if they overlap.
     */
    bool intersects(const Region &other) const {
        return left < other.right && other.left < right && top < other.bottom && other.top < bottom;
    }
    /**
     * @brief Extends the region to include another one.
     * @param other Other region, ignored if empty.
     */
    void add(const Region &other);
};

/** @brief Parts of a frame that must be rendered. */
struct FrameChanges {
    std::vector<Region> regions; ///< Regions that do not overlap, none if the frame is identical to the last one.
    std::vector<bool> glass; ///< For each panel of liquid glass, whether what is behind it has changed.
};

/** @brief Compares each frame prepared by ImGui with the previous one. Main thread only. */
class FrameDiff {
public:
    /**
     * @brief Finds what must be drawn again, and remembers the frame. The content of the textures is not compared.
     * @param data Frame to compare.
     * @return What must be rendered. If something changes behind a panel of liquid glass, this includes the whole panel.
     * Each panel must be the first thing drawn in its window, as the rest is considered to be above it.
     */
    FrameChanges update(const ImDrawData &data);
    /** @brief Forgets the last frame, so that the next one is entirely drawn. */
    void reset() { known_ = false; }

private:
    /** @brief Copy of an ImDrawCmd, without its pointers that change in each frame. */
    struct Command {
        std::array<float, 4> clip{}; ///< Clipping rectangle.
        ImTextureID texture = ImTextureID_Invalid; ///< Texture, if it is not a callback.
        ImDrawCallback callback = nullptr; ///< Function to call instead of drawing.
        unsigned int vertex_offset = 0; ///< First vertex.
        unsigned int index_offset = 0; ///< First index.
        unsigned int count = 0; ///< Number of indices.
        /**
         * @brief Compares all members.
         * @param other Other command.
         * @return true if they are equal.
         */
        bool operator==(const Command &other) const = default;
    };
    /** @brief Copy of an ImDrawList, which holds the content of a window. */
    struct List {
        std::vector<ImDrawVert> vertices; ///< Vertices.
        std::vector<ImDrawIdx> indices; ///< Indices.
        std::vector<Command> commands; ///< Commands.
        std::vector<unsigned char> parameters; ///< Parameters of the callbacks.
    };

    bool known_ = false; ///< Whether there is a previous frame.
    std::array<float, 4> size_{}; ///< Size and scale of the last frame.
    std::vector<List> lists_; ///< Content of the last frame.
    std::vector<List> next_; ///< Content of the new frame, kept to reuse its memory.

    /**
     * @brief Finds the part of a window that differs.
     * @param before Previous content.
     * @param after New content.
     * @param width Framebuffer width.
     * @param height Framebuffer height.
     * @return The rectangle around the triangles that differ, or around everything if their number differs.
     */
    Region compare(const List &before, const List &after, int width, int height) const;
};

/**
 * @brief Renders a part of a frame, without changing the other pixels of the current framebuffer.
 * @param data Frame. Temporarily modified.
 * @param region Part to render.
 * @param glass For each panel of liquid glass, whether to compute its content again. If so, the region must either
 * include the whole panel with its margin, or not touch it.
 * @param background Color of the pixels before drawing.
 */
void render_region(ImDrawData &data, const Region &region, const std::vector<bool> &glass, const ImVec4 &background);

/**
 * @brief Returns the size of a frame.
 * @param data Frame.
 * @return Region covering the whole framebuffer.
 */
Region frame_region(const ImDrawData &data);
}
