/**
 * @file
 * @brief Window creation and layout of each frame.
 */

#include <imgui.h>
#include <GL/gl.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_opengl3.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>
#include <cassert>
#include <stdexcept>
#include <string>

#include "core/state.hpp"
#include "lucide.hpp"
#include "plus_jakarta_sans.hpp"
#include "window.hpp"
#include "ui/theme.hpp"
#include "ui/views/views.hpp"
#include "ui/components/components.hpp"

namespace subdromos::ui {
Window::Window(const std::string &title, int width, int height, core::AppState &state) : state_(state) {
    if(!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO)) {
        throw std::runtime_error(std::string("SDL_Init error: ") + SDL_GetError());
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    Uint64 window_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    window_ = SDL_CreateWindow(title.c_str(), width, height, window_flags);
    if(!window_) {
        throw std::runtime_error(std::string("SDL_CreateWindow Error: ") + SDL_GetError());
    }

    SDL_SetWindowMinimumSize(window_, 800, 500);
    SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    gl_context_ = SDL_GL_CreateContext(window_);
    if(!gl_context_) {
        throw std::runtime_error(std::string("SDL_GL_CreateContext Error: ") + SDL_GetError());
    }

    SDL_GL_MakeCurrent(window_, gl_context_);
    SDL_GL_SetSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;

    ImGui_ImplSDL3_InitForOpenGL(window_, gl_context_);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    setup_imgui_theme(state);
}

Window::~Window() {
    // The textures must be released before the OpenGL context is destroyed.
    state_.images.shutdown();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();

    if(gl_context_) {
        SDL_GL_DestroyContext(gl_context_);
    }
    if(window_) {
        SDL_DestroyWindow(window_);
    }
    SDL_Quit();
}

void Window::prepare_frame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void Window::render_ui(core::AppState &state) {
    if(state.current_view == core::View::Login) {
        views::render_login(state);
        return;
    }

    ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    // clang-format off
    ImGuiWindowFlags root_flags = 
        ImGuiWindowFlags_NoDecoration | 
        ImGuiWindowFlags_NoMove | 
        ImGuiWindowFlags_NoResize | 
        ImGuiWindowFlags_NoSavedSettings | 
        ImGuiWindowFlags_NoBringToFrontOnFocus;
    // clang-format on

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));

    if(ImGui::Begin("##RootCanvas", nullptr, root_flags)) {
        const float player_bar_height = 92.0f;
        const float content_height = -player_bar_height;

        components::render_sidebar(state, content_height);

        ImGui::SameLine();

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32.0f, 28.0f));
        // Each view has its own child window, which preserves its scroll position.
        const std::string content_id = "##Content" + std::to_string(static_cast<int>(state.current_view));
        ImGui::BeginChild(content_id.c_str(), ImVec2(0.0f, content_height), ImGuiChildFlags_AlwaysUseWindowPadding);
        // Applied inside the child only, otherwise EndChild would leave a gap above the player bar.
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 8.0f));
        switch(state.current_view) {
            case core::View::Login:
                assert(false); // Unreachable: handled at the beginning of the function
                break;
            case core::View::Albums: views::render_albums(state); break;
            case core::View::Album: views::render_album(state); break;
            case core::View::Artists: views::render_artists(state); break;
            case core::View::Artist: views::render_artist(state); break;
            case core::View::Songs: views::render_songs(state); break;
            case core::View::Playlists: views::render_playlists(state); break;
            case core::View::Playlist: views::render_playlist(state); break;
            case core::View::Settings: views::render_settings(state); break;
        }
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::PopStyleVar();

        components::render_player(state, player_bar_height);
    }
    ImGui::End();

    ImGui::PopStyleVar(4);
}

void Window::render_frame() {
    ImGui::Render();

    ImGuiIO &io = ImGui::GetIO();
    int fb_w = static_cast<int>(io.DisplaySize.x * io.DisplayFramebufferScale.x);
    int fb_h = static_cast<int>(io.DisplaySize.y * io.DisplayFramebufferScale.y);

    glViewport(0, 0, fb_w, fb_h);

    const ImVec4 &background = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
    glClearColor(background.x, background.y, background.z, background.w);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    SDL_GL_SwapWindow(window_);
}

void Window::setup_imgui_theme(core::AppState &state) {
    ImGuiIO &io = ImGui::GetIO();

    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;

    // The first font added becomes the default one.
    state.fonts.regular = io.Fonts->AddFontFromMemoryCompressedTTF(
        font_plus_jakarta_sans_compressed_data, static_cast<int>(font_plus_jakarta_sans_compressed_size),
        theme::text_normal_size, &config);

    fallback_fonts_.merge_into(state.fonts.regular);

    state.fonts.icons = io.Fonts->AddFontFromMemoryCompressedTTF(
        font_lucide_compressed_data, static_cast<int>(font_lucide_compressed_size), theme::text_normal_size, &config);

    theme::apply(state.active_theme);
}

}
