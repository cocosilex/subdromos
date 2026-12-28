/**
 * @file
 * @brief Persistent image of the window.
 */
#pragma once

#include <deque>
#include <vector>

#include "ui/rendering/frame_diff.hpp"

namespace subdromos::ui {
/**
 * @brief Image of the window that is kept between frames, so that only the parts that change are drawn again. The
 * buffers of the window itself have an undefined content after each swap.
 *
 * Main thread only. The OpenGL context must exist from the first prepare() to destroy().
 */
class Canvas {
public:
    /** @brief Creates an object without image. */
    Canvas() = default;
    /** @brief Not copyable, as it owns OpenGL objects. */
    Canvas(const Canvas &) = delete;
    /** @brief Not copy assignable. */
    Canvas &operator=(const Canvas &) = delete;

    /**
     * @brief Makes the next drawing commands apply to the image, which is created or resized if needed. If this is not
     * possible, they apply to the window instead.
     * @param width Width in pixels.
     * @param height Height in pixels.
     * @return true if the image still holds the last frame, false if everything must be drawn.
     */
    bool prepare(int width, int height);
    /**
     * @brief Copies the image to the window, to which the next drawing commands apply. Must be called once before each
     * swap. If EGL tells which frame the buffer of the window holds, only the parts that changed since are copied.
     * @param changes Regions that differ from the last frame presented.
     */
    void present(const std::vector<Region> &changes);
    /** @brief Releases the OpenGL objects. Has no effect if there are none. */
    void destroy();

private:
    unsigned int framebuffer_ = 0; ///< Framebuffer drawing to texture_, 0 if there is no image.
    unsigned int texture_ = 0; ///< Content of the image.
    int width_ = 0; ///< Width in pixels.
    int height_ = 0; ///< Height in pixels.
    std::deque<std::vector<Region>> history_; ///< Changes of the last frames, starting with the most recent one.
    bool failed_ = false; ///< Framebuffers are not supported.
};
}
