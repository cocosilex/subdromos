/**
 * @file
 * @brief Implementation of the persistent image of the window.
 */

#include "ui/rendering/canvas.hpp"

#include <SDL3/SDL_video.h>

#include <GL/gl.h>
#include <GL/glext.h>

#define EGL_NO_X11 ///< Avoids the macros of the X11 headers.
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <iostream>
#include <string_view>
#include <type_traits>

namespace subdromos::ui {
namespace {
/** @brief OpenGL functions that must be loaded at run time. */
struct Functions {
    PFNGLGENFRAMEBUFFERSPROC GenFramebuffers = nullptr; ///< glGenFramebuffers.
    PFNGLDELETEFRAMEBUFFERSPROC DeleteFramebuffers = nullptr; ///< glDeleteFramebuffers.
    PFNGLBINDFRAMEBUFFERPROC BindFramebuffer = nullptr; ///< glBindFramebuffer.
    PFNGLFRAMEBUFFERTEXTURE2DPROC FramebufferTexture2D = nullptr; ///< glFramebufferTexture2D.
    PFNGLCHECKFRAMEBUFFERSTATUSPROC CheckFramebufferStatus = nullptr; ///< glCheckFramebufferStatus.
    PFNGLBLITFRAMEBUFFERPROC BlitFramebuffer = nullptr; ///< glBlitFramebuffer.

    /**
     * @brief Loads all functions. The OpenGL context must be current.
     * @return true if all of them exist.
     */
    bool load() {
        bool complete = true;
        const auto get = [&](auto &function, const char *name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(SDL_GL_GetProcAddress(name));
            complete = complete && function;
        };
        get(GenFramebuffers, "glGenFramebuffers");
        get(DeleteFramebuffers, "glDeleteFramebuffers");
        get(BindFramebuffer, "glBindFramebuffer");
        get(FramebufferTexture2D, "glFramebufferTexture2D");
        get(CheckFramebufferStatus, "glCheckFramebufferStatus");
        get(BlitFramebuffer, "glBlitFramebuffer");
        return complete;
    }
};

Functions gl; ///< Loaded by the first call to Canvas::prepare().

constexpr std::size_t max_age = 4; ///< Age of the oldest buffer that is updated instead of written entirely.

/**
 * @brief Returns the age of the buffer about to be written. The functions are loaded at run time, as SDL may not use
 * EGL.
 * @return Number of frames since the buffer was displayed, 0 if its content is unknown.
 */
std::size_t buffer_age() {
    static const auto get_display =
        reinterpret_cast<decltype(&eglGetCurrentDisplay)>(SDL_EGL_GetProcAddress("eglGetCurrentDisplay"));
    static const auto get_surface =
        reinterpret_cast<decltype(&eglGetCurrentSurface)>(SDL_EGL_GetProcAddress("eglGetCurrentSurface"));
    static const auto query_surface =
        reinterpret_cast<decltype(&eglQuerySurface)>(SDL_EGL_GetProcAddress("eglQuerySurface"));
    static const auto query_string =
        reinterpret_cast<decltype(&eglQueryString)>(SDL_EGL_GetProcAddress("eglQueryString"));
    if(!get_display || !get_surface || !query_surface || !query_string) return 0;

    const EGLDisplay display = get_display();
    if(display == EGL_NO_DISPLAY) return 0;
    static const bool supported = [&] {
        const char *extensions = query_string(display, EGL_EXTENSIONS);
        return extensions && std::string_view(extensions).find("EGL_EXT_buffer_age") != std::string_view::npos;
    }();
    EGLint age = 0;
    if(!supported || !query_surface(display, get_surface(EGL_DRAW), EGL_BUFFER_AGE_EXT, &age)) return 0;
    return age > 0 ? static_cast<std::size_t>(age) : 0;
}
}

bool Canvas::prepare(int width, int height) {
    if(failed_ || width <= 0 || height <= 0) return false;
    if(framebuffer_ && width == width_ && height == height_) {
        gl.BindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
        return true;
    }

    destroy();
    bool complete = gl.load();
    if(complete) {
        glGenTextures(1, &texture_);
        glBindTexture(GL_TEXTURE_2D, texture_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl.GenFramebuffers(1, &framebuffer_);
        gl.BindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
        gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_, 0);
        complete = gl.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    if(!complete) {
        std::cerr << "[WARN] The window cannot be partially redrawn: framebuffers are not available\n";
        destroy();
        failed_ = true;
        return false;
    }
    width_ = width;
    height_ = height;
    return false;
}

void Canvas::present(const std::vector<Region> &changes) {
    if(!framebuffer_) return;
    history_.push_front(changes);
    if(history_.size() > max_age) history_.pop_back();

    // The window has several buffers, so this one also lacks the changes of the frames shown by the others.
    std::vector<Region> regions;
    const std::size_t age = buffer_age();
    if(age == 0 || age > history_.size()) {
        regions.push_back({0, 0, width_, height_});
    } else {
        for(std::size_t i = 0; i < age; ++i) regions.insert(regions.end(), history_[i].begin(), history_[i].end());
    }

    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer_);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST); // Also applies to copies
    for(const Region &region : regions) {
        const int bottom = height_ - region.bottom, top = height_ - region.top; // The origin is at the bottom
        gl.BlitFramebuffer(region.left, bottom, region.right, top, region.left, bottom, region.right, top,
                           GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Canvas::destroy() {
    if(framebuffer_) {
        gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
        gl.DeleteFramebuffers(1, &framebuffer_);
    }
    if(texture_) glDeleteTextures(1, &texture_);
    framebuffer_ = texture_ = 0;
    width_ = height_ = 0;
    history_.clear();
}
}
