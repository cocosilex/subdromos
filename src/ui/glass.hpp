/**
 * @file
 * @brief Liquid glass effect.
 */
#pragma once

#include "imgui.h"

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
    void draw(ImDrawList *draw, ImVec2 min, ImVec2 max, ImVec4 tint, float top_opacity, float bottom_opacity) const;

private:
    /** @brief Parameters of a panel, copied into the draw list. */
    struct Panel {
        const Glass *glass; ///< Object that draws the panel.
        ImVec2 min; ///< Top left corner.
        ImVec2 max; ///< Bottom right corner.
        ImVec4 tint; ///< Tint.
        float top_opacity; ///< Opacity of the tint at the top.
        float bottom_opacity; ///< Opacity of the tint at the bottom.
    };

    unsigned int program = 0; ///< Shader program, 0 if not available.
    unsigned int vertex_array = 0; ///< Empty vertex array, required by OpenGL.
    unsigned int texture = 0; ///< Copy of what is behind the panel.

    /**
     * @brief Draws a panel. Called by the ImGui backend.
     * @param command Command holding a Panel.
     */
    static void render(const ImDrawList *, const ImDrawCmd *command);
};
}
