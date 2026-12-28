/**
 * @file
 * @brief Implementation of the persistent image of the window.
 */

#include "ui/rendering/canvas.hpp"

#include <SDL3/SDL_video.h>

#include <GL/gl.h>
#include <GL/glext.h>

#include <iostream>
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

void Canvas::present() {
    if(!framebuffer_) return;
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer_);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST); // Also applies to copies
    gl.BlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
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
}
}
