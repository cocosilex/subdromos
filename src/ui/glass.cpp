/**
 * @file
 * @brief Implementation of the liquid glass effect.
 */

#include "glass.hpp"

#include <SDL3/SDL_video.h>

#include <GL/gl.h>
#include <GL/glext.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <type_traits>

namespace subdromos::ui {
namespace {
constexpr float margin = 12.0f; ///< Space around the panel that is also copied, as the blur extends to it.

/** @brief OpenGL functions that must be loaded at run time. */
struct Functions {
    PFNGLCREATESHADERPROC CreateShader = nullptr; ///< glCreateShader.
    PFNGLSHADERSOURCEPROC ShaderSource = nullptr; ///< glShaderSource.
    PFNGLCOMPILESHADERPROC CompileShader = nullptr; ///< glCompileShader.
    PFNGLDELETESHADERPROC DeleteShader = nullptr; ///< glDeleteShader.
    PFNGLCREATEPROGRAMPROC CreateProgram = nullptr; ///< glCreateProgram.
    PFNGLATTACHSHADERPROC AttachShader = nullptr; ///< glAttachShader.
    PFNGLLINKPROGRAMPROC LinkProgram = nullptr; ///< glLinkProgram.
    PFNGLGETPROGRAMIVPROC GetProgramiv = nullptr; ///< glGetProgramiv.
    PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog = nullptr; ///< glGetShaderInfoLog.
    PFNGLDELETEPROGRAMPROC DeleteProgram = nullptr; ///< glDeleteProgram.
    PFNGLUSEPROGRAMPROC UseProgram = nullptr; ///< glUseProgram.
    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation = nullptr; ///< glGetUniformLocation.
    PFNGLUNIFORM1FPROC Uniform1f = nullptr; ///< glUniform1f.
    PFNGLUNIFORM2FPROC Uniform2f = nullptr; ///< glUniform2f.
    PFNGLUNIFORM4FPROC Uniform4f = nullptr; ///< glUniform4f.
    PFNGLGENVERTEXARRAYSPROC GenVertexArrays = nullptr; ///< glGenVertexArrays.
    PFNGLBINDVERTEXARRAYPROC BindVertexArray = nullptr; ///< glBindVertexArray.
    PFNGLDELETEVERTEXARRAYSPROC DeleteVertexArrays = nullptr; ///< glDeleteVertexArrays.
    PFNGLGENERATEMIPMAPPROC GenerateMipmap = nullptr; ///< glGenerateMipmap.
    PFNGLBINDSAMPLERPROC BindSampler = nullptr; ///< glBindSampler.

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
        get(CreateShader, "glCreateShader");
        get(ShaderSource, "glShaderSource");
        get(CompileShader, "glCompileShader");
        get(DeleteShader, "glDeleteShader");
        get(CreateProgram, "glCreateProgram");
        get(AttachShader, "glAttachShader");
        get(LinkProgram, "glLinkProgram");
        get(GetProgramiv, "glGetProgramiv");
        get(GetShaderInfoLog, "glGetShaderInfoLog");
        get(DeleteProgram, "glDeleteProgram");
        get(UseProgram, "glUseProgram");
        get(GetUniformLocation, "glGetUniformLocation");
        get(Uniform1f, "glUniform1f");
        get(Uniform2f, "glUniform2f");
        get(Uniform4f, "glUniform4f");
        get(GenVertexArrays, "glGenVertexArrays");
        get(BindVertexArray, "glBindVertexArray");
        get(DeleteVertexArrays, "glDeleteVertexArrays");
        get(GenerateMipmap, "glGenerateMipmap");
        get(BindSampler, "glBindSampler");
        return complete;
    }
};

Functions gl; ///< Loaded by Glass::create().

/** @brief Draws a rectangle without vertex data. */
constexpr const char *vertex_source = R"(#version 330 core
uniform vec4 area; // Corners in clip coordinates
void main() {
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    gl_Position = vec4(mix(area.xy, area.zw, corner), 0.0, 1.0);
}
)";

/** @brief Blurs and tints. Positions are in framebuffer pixels, from the bottom left corner. */
constexpr const char *fragment_source = R"(#version 330 core
uniform sampler2D behind; // Copy of the window, with mipmaps
uniform vec4 source; // Position and size of the copy
uniform vec2 range; // Bottom and top of the panel
uniform vec4 tint;
uniform vec2 opacity; // Opacity of the tint at the bottom and at the top
uniform float scale; // Framebuffer pixels per interface pixel
out vec4 result;

const int samples = 20;

void main() {
    // Averages points spread over a disc. Each one is already blurred by the mipmap, so few are needed.
    float radius = 11.0 * scale;
    float level = log2(max(radius * 0.4, 1.0));
    vec3 color = vec3(0.0);
    for(int i = 0; i < samples; ++i) {
        float angle = float(i) * 2.39996323;
        vec2 offset = vec2(cos(angle), sin(angle)) * sqrt((float(i) + 0.5) / float(samples)) * radius;
        color += textureLod(behind, (gl_FragCoord.xy + offset - source.xy) / source.zw, level).rgb;
    }
    color /= float(samples);

    // More saturated, to compensate for the tint.
    float gray = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = max(mix(vec3(gray), color, 1.35), 0.0);
    float height = clamp((gl_FragCoord.y - range.x) / max(range.y - range.x, 1.0), 0.0, 1.0);
    color = mix(color, tint.rgb, mix(opacity.x, opacity.y, height));

    // Hides the steps between similar colors.
    color += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    result = vec4(color, 1.0);
}
)";
}

bool Glass::create() {
    if(program) return true;
    if(!gl.load()) {
        std::cerr << "[WARN] Liquid glass is not available: missing OpenGL functions\n";
        return false;
    }

    const auto compile = [](GLenum type, const char *source) {
        const GLuint shader = gl.CreateShader(type);
        gl.ShaderSource(shader, 1, &source, nullptr);
        gl.CompileShader(shader);
        return shader;
    };
    const GLuint vertex = compile(GL_VERTEX_SHADER, vertex_source);
    const GLuint fragment = compile(GL_FRAGMENT_SHADER, fragment_source);
    program = gl.CreateProgram();
    gl.AttachShader(program, vertex);
    gl.AttachShader(program, fragment);
    gl.LinkProgram(program); // Fails if one of the shaders was not compiled

    GLint linked = GL_FALSE;
    gl.GetProgramiv(program, GL_LINK_STATUS, &linked);
    if(linked != GL_TRUE) {
        char log[1024] = "";
        gl.GetShaderInfoLog(fragment, sizeof(log), nullptr, log);
        std::cerr << "[WARN] Liquid glass is not available: " << log << "\n";
    }
    gl.DeleteShader(vertex);
    gl.DeleteShader(fragment);
    if(linked != GL_TRUE) {
        gl.DeleteProgram(program);
        program = 0;
        return false;
    }

    gl.GenVertexArrays(1, &vertex_array);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

void Glass::destroy() {
    if(!program) return;
    glDeleteTextures(1, &texture);
    gl.DeleteVertexArrays(1, &vertex_array);
    gl.DeleteProgram(program);
    program = vertex_array = texture = 0;
}

void Glass::draw(ImDrawList *draw, ImVec2 min, ImVec2 max, ImVec4 tint, float top_opacity, float bottom_opacity) const {
    if(max.x <= min.x || max.y <= min.y) return;
    Panel panel{this, min, max, tint, top_opacity, bottom_opacity};
    draw->AddCallback(render, &panel, sizeof(panel));
    draw->AddCallback(ImGui::GetPlatformIO().DrawCallback_ResetRenderState);
}

void Glass::render(const ImDrawList *, const ImDrawCmd *command) {
    const Panel &panel = *static_cast<const Panel *>(command->UserCallbackData);
    const ImGuiIO &io = ImGui::GetIO();
    const float scale = io.DisplayFramebufferScale.x;
    const float width = std::floor(io.DisplaySize.x * scale), height = std::floor(io.DisplaySize.y * scale);

    /** @brief Rectangle in framebuffer pixels. OpenGL starts from the bottom of the window. */
    struct Area {
        float left; ///< Left edge.
        float bottom; ///< Bottom edge.
        float right; ///< Right edge.
        float top; ///< Top edge.
    };
    const auto area_with = [&](float space) {
        return Area{std::clamp(std::round((panel.min.x - space) * scale), 0.0f, width),
                    std::clamp(std::round(height - (panel.max.y + space) * scale), 0.0f, height),
                    std::clamp(std::round((panel.max.x + space) * scale), 0.0f, width),
                    std::clamp(std::round(height - (panel.min.y - space) * scale), 0.0f, height)};
    };
    const Area area = area_with(0.0f), source = area_with(margin);
    if(area.right <= area.left || area.top <= area.bottom) return;

    glBindTexture(GL_TEXTURE_2D, panel.glass->texture);
    gl.BindSampler(0, 0); // Uses the settings of the texture
    glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, static_cast<GLint>(source.left), static_cast<GLint>(source.bottom),
                     static_cast<GLsizei>(source.right - source.left), static_cast<GLsizei>(source.top - source.bottom),
                     0);
    gl.GenerateMipmap(GL_TEXTURE_2D);

    const GLuint program = panel.glass->program;
    const auto uniform = [&](const char *name) { return gl.GetUniformLocation(program, name); };
    gl.UseProgram(program);
    gl.BindVertexArray(panel.glass->vertex_array);
    gl.Uniform4f(uniform("area"), area.left / width * 2.0f - 1.0f, area.bottom / height * 2.0f - 1.0f,
                 area.right / width * 2.0f - 1.0f, area.top / height * 2.0f - 1.0f);
    gl.Uniform4f(uniform("source"), source.left, source.bottom, source.right - source.left, source.top - source.bottom);
    gl.Uniform2f(uniform("range"), area.bottom, area.top);
    gl.Uniform4f(uniform("tint"), panel.tint.x, panel.tint.y, panel.tint.z, 1.0f);
    gl.Uniform2f(uniform("opacity"), panel.bottom_opacity, panel.top_opacity);
    gl.Uniform1f(uniform("scale"), scale);

    glScissor(static_cast<GLint>(area.left), static_cast<GLint>(area.bottom),
              static_cast<GLsizei>(area.right - area.left), static_cast<GLsizei>(area.top - area.bottom));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
}
