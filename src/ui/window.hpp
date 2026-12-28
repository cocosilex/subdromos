/**
 * @file
 * @brief Application window.
 */
#pragma once

#include <SDL3/SDL_video.h>
#include <string>
#include <SDL3/SDL.h>

#include "core/state.hpp"
#include "ui/rendering/animation.hpp"
#include "ui/rendering/canvas.hpp"
#include "ui/style/fallback_fonts.hpp"
#include "ui/rendering/frame_diff.hpp"

namespace subdromos::ui {
/** @brief Owns the SDL window, the OpenGL context and the ImGui context. */
class Window {
public:
    /**
     * @brief Creates the window and initializes ImGui.
     * @param title Window title.
     * @param width Initial width.
     * @param height Initial height.
     * @param state Application state, must outlive the window.
     * @throws std::runtime_error if SDL, the window or the OpenGL context cannot be created.
     */
    Window(const std::string &title, int width, int height, core::AppState &state);
    /** @brief Releases the textures, then ImGui, the context and the window. */
    ~Window();

    /** @brief Not copyable, as it owns system resources. */
    Window(const Window &) = delete;
    /** @brief Not copy assignable. */
    Window &operator=(const Window &) = delete;

    /** @brief Starts a new ImGui frame. */
    void prepare_frame();
    /**
     * @brief Draws the current page, with the sidebar and player bar once logged in.
     * @param state Application state.
     */
    void render_ui(core::AppState &state);
    /**
     * @brief Renders the frame and swaps the buffers. Blocks to limit the frame rate, even without vsync. Only the
     * parts that differ from the frame being displayed are rendered, and nothing while the window is hidden.
     */
    void render_frame();
    /**
     * @brief Tells whether the window is not visible, so that animations are not needed.
     * @return true if it is reported as hidden, or if the display no longer asks for frames.
     */
    bool is_hidden() const { return is_reported_hidden() || display_stalled_; }
    /** @brief Forces the next frame to be rendered. Must be called when the content of the window may be lost. */
    void invalidate() { frame_diff_.reset(); }
    /** @brief Switches between borderless full screen and windowed mode. Main thread only. */
    void toggle_fullscreen();

private:
    core::AppState &state_; ///< Application state.
    SDL_Window *window_ = nullptr; ///< Owned window.
    SDL_GLContext gl_context_ = nullptr; ///< Owned OpenGL context.
    FallbackFonts fallback_fonts_; ///< Referenced by the ImGui context, which ~Window destroys first.
    Spring sidebar_expansion_; ///< From 0 when the sidebar is collapsed to 1 when expanded.
    Spring side_opening_; ///< From 0 when the side panel is hidden to 1 when fully visible.
    std::string backdrop_cover_; ///< Cover shown behind liquid glass.
    std::string previous_backdrop_cover_; ///< Cover it replaces, until it has completely appeared.
    float backdrop_opacity_ = 0.0f; ///< Opacity of backdrop_cover_, from 0 to 1.
    core::SidePanel side_shown_ = core::SidePanel::None; ///< Panel being drawn, including while it slides out.
    Canvas canvas_; ///< Image being displayed.
    FrameDiff frame_diff_; ///< Finds the parts of canvas_ to draw again.
    int slow_swaps_ = 0; ///< Number of consecutive swaps that timed out.
    bool display_stalled_ = false; ///< The display no longer asks for frames, see swap_buffers().
    Uint64 last_frame_end_ = 0; ///< Time at which the last frame ended, in nanoseconds since SDL was initialized.

    /**
     * @brief Advances the animations of the sidebar and the side panel.
     * @param state Application state.
     */
    void animate_panels(const core::AppState &state);

    /**
     * @brief Draws the background seen through liquid glass: the blurred cover of the current track, or a gradient of
     * the accent color.
     * @param state Application state.
     */
    void render_backdrop(core::AppState &state);

    /**
     * @brief Tells whether the window is minimized or completely covered. Some desktop environments do not report it.
     * @return true if drawing would have no visible effect.
     */
    bool is_reported_hidden() const;

    /**
     * @brief Swaps the buffers, and detects whether the window is on a hidden workspace. Wayland then stops asking for
     * frames, and SDL only swaps after a timeout.
     */
    void swap_buffers();

    /**
     * @brief Sleeps if the last frame was much shorter than the refresh period of the display, which means that
     * swapping the buffers did not wait for vsync. Must be called after each swap.
     */
    void limit_frame_rate();

    /**
     * @brief Loads the fonts and applies the active palette.
     * @param state Application state.
     */
    void setup_imgui_theme(core::AppState &state);
};

}
