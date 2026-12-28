/**
 * @file
 * @brief Liquid glass effect.
 */
#pragma once

#include "imgui.h"

#include <array>
#include <optional>
#include <vector>

namespace subdromos::ui {
/**
 * @brief Draws translucent rectangles that blur what is behind them.
 *
 * What is behind is read from the window during rendering, so it includes everything drawn before the panel.
 * Main thread only. The OpenGL context must exist from create() to destroy().
 */
class Glass {
public:
    /** @brief Creates an object that draws nothing. */
    Glass() = default;
    /** @brief Not copyable, as it owns OpenGL objects. */
    Glass(const Glass &) = delete;
    /** @brief Not copy assignable. */
    Glass &operator=(const Glass &) = delete;

    /**
     * @brief Compiles the shader. On failure, the reason is logged and the effect is not available.
     * @return true on success.
     */
    bool create();
    /** @brief Releases the OpenGL objects. Has no effect if there are none. */
    void destroy();
    /**
     * @brief Tells whether the effect can be used.
     * @return true after a successful create().
     */
    bool available() const { return program != 0; }

    /**
     * @brief Adds a panel to a draw list. Must only be called if available.
     * @param draw Destination. The panel covers what was drawn before, in this list and in the preceding ones.
     * @param min Top left corner.
     * @param max Bottom right corner.
     * @param tint Color mixed with the background. Its opacity is ignored.
     * @param top_opacity Opacity of the tint at the top.
     * @param bottom_opacity Opacity of the tint at the bottom.
     */
    void draw(ImDrawList *draw, ImVec2 min, ImVec2 max, ImVec4 tint, float top_opacity, float bottom_opacity);

    /** @brief Position of a panel, in interface coordinates. */
    struct Placement {
        ImVec2 min; ///< Top left corner.
        ImVec2 max; ///< Bottom right corner.
        float margin; ///< Space around the panel that also affects its content, due to the blur.
    };
    /**
     * @brief Returns the position of a panel.
     * @param command Command of a draw list.
     * @return The position, or std::nullopt if the command does not draw a panel.
     */
    static std::optional<Placement> placement(const ImDrawCmd &command);
    /**
     * @brief Sets how a panel is rendered. By default, it is entirely computed and not kept.
     * @param command Command that draws a panel.
     * @param slot Position of the panel in the frame, which identifies its last content.
     * @param reuse Draws the last content again, instead of computing it from what is behind.
     * @param scissor Left edge, bottom edge, width and height of the part to draw, in framebuffer pixels from the bottom
     * left corner. Must include the whole panel and its margin unless @p reuse is set.
     */
    static void configure(const ImDrawCmd &command, int slot, bool reuse, const std::array<int, 4> &scissor);

private:
    /** @brief Parameters of a panel, copied into the draw list. */
    struct Panel {
        Glass *glass; ///< Object that draws the panel.
        ImVec2 min; ///< Top left corner.
        ImVec2 max; ///< Bottom right corner.
        ImVec4 tint; ///< Tint.
        float top_opacity; ///< Opacity of the tint at the top.
        float bottom_opacity; ///< Opacity of the tint at the bottom.
        int slot; ///< Index in contents, or -1 if the content is not kept.
        int reuse; ///< Whether to draw the last content again. An integer, so that the structure has no unused bytes.
        std::array<int, 4> scissor; ///< Part to draw, see configure(). Not used if the slot is -1.
    };

    unsigned int program = 0; ///< Shader program, 0 if not available.
    unsigned int vertex_array = 0; ///< Empty vertex array, required by OpenGL.
    unsigned int texture = 0; ///< Copy of what is behind the panel.
    std::vector<unsigned int> contents; ///< Textures holding the last content of each panel.

    /**
     * @brief Draws a panel. Called by the ImGui backend.
     * @param command Command holding a Panel.
     */
    static void render(const ImDrawList *, const ImDrawCmd *command);
};
}
