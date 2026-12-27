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
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_video.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

#include "core/state.hpp"
#include "lucide.hpp"
#include "plus_jakarta_sans.hpp"
#include "window.hpp"
#include "ui/app_icon.hpp"
#include "ui/theme.hpp"
#include "ui/views/views.hpp"
#include "ui/components/components.hpp"
#include "ui/components/widgets.hpp"

namespace subdromos::ui {
namespace {
/**
 * @brief Sets the icon of the window. Failures are logged, as some platforms do not support it.
 * @param window Window to decorate.
 */
void set_window_icon(SDL_Window *window) {
    const app_icon::Pixels pixels = app_icon::window_icon();
    SDL_Surface *icon = SDL_CreateSurfaceFrom(app_icon::window_size, app_icon::window_size, SDL_PIXELFORMAT_RGBA32,
                                              pixels.get(), app_icon::window_size * 4);
    if(!icon || !SDL_SetWindowIcon(window, icon)) {
        std::cerr << "[WARN] Cannot set the window icon: " << SDL_GetError() << "\n";
    }
    SDL_DestroySurface(icon);
}
}

Window::Window(const std::string &title, int width, int height, core::AppState &state) : state_(state) {
    // Lets the desktop environment associate the window with the application.
    SDL_SetAppMetadata("subdromos", nullptr, "subdromos");

    if(!SDL_Init(SDL_INIT_VIDEO)) {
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

    set_window_icon(window_);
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
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;

    ImGui_ImplSDL3_InitForOpenGL(window_, gl_context_);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    state.glass.create();
    setup_imgui_theme(state);
    sidebar_expansion_.value = state.sidebar_collapsed ? 0.0f : 1.0f; // Not animated at startup

    const app_icon::Pixels logo = app_icon::logo();
    state.logo = {create_texture(logo.get(), app_icon::logo_size, app_icon::logo_size), app_icon::logo_size,
                  app_icon::logo_size};
}

Window::~Window() {
    // The textures must be released before the OpenGL context is destroyed.
    state_.images.shutdown();
    state_.glass.destroy();
    delete_texture(state_.logo);
    state_.logo = {};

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

void Window::animate_panels(const core::AppState &state) {
    const float speed = 22.0f; // About a quarter of a second
    const float precision = 0.002f; // Less than a pixel
    const float seconds = std::min(ImGui::GetIO().DeltaTime, 0.05f); // A slow frame must not cause a jump

    const bool open = state.side_panel != core::SidePanel::None;
    sidebar_expansion_.update(state.sidebar_collapsed ? 0.0f : 1.0f, speed, seconds, precision);
    side_opening_.update(open ? 1.0f : 0.0f, speed, seconds, precision);

    if(open) {
        side_shown_ = state.side_panel;
    } else if(side_opening_.value <= 0.0f) {
        side_shown_ = core::SidePanel::None;
    }
}

void Window::render_backdrop(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 max(min.x + ImGui::GetWindowWidth(), min.y + ImGui::GetWindowHeight());
    const auto accent = [&](float opacity) {
        return ImGui::GetColorU32(ImVec4(theme.accent.x, theme.accent.y, theme.accent.z, opacity));
    };
    draw->AddRectFilledMultiColor(min, max, accent(0.30f), accent(0.04f), accent(0.22f), accent(0.10f));

    const std::optional<audio::Track> track = state.music_player.current_track();
    const std::string cover = track ? track->cover_art : std::string();
    if(cover != backdrop_cover_) {
        previous_backdrop_cover_ = backdrop_opacity_ > 0.5f ? backdrop_cover_ : previous_backdrop_cover_;
        backdrop_cover_ = cover;
        backdrop_opacity_ = 0.0f;
    }
    if(backdrop_opacity_ < 0.99f) {
        components::draw_blurred_cover(state, previous_backdrop_cover_, min, max,
                                       backdrop_cover_.empty() ? 1.0f - backdrop_opacity_ : 1.0f);
    }
    // Without a cover, the previous one fades out.
    if(components::draw_blurred_cover(state, backdrop_cover_, min, max, backdrop_opacity_) || backdrop_cover_.empty()) {
        backdrop_opacity_ += (1.0f - backdrop_opacity_) * (1.0f - std::exp(-3.0f * ImGui::GetIO().DeltaTime));
    }

    // Keeps the text of the page readable.
    ImVec4 shade = theme.root_bg;
    shade.w = state.theme_options.dark ? 0.68f : 0.74f;
    draw->AddRectFilled(min, max, ImGui::GetColorU32(shade));
}

void Window::render_ui(core::AppState &state) {
    if(state.current_view == core::View::Login) {
        // The main interface appears without animation after logging in.
        sidebar_expansion_ = {state.sidebar_collapsed ? 0.0f : 1.0f, 0.0f};
        side_opening_ = {};
        side_shown_ = core::SidePanel::None;
        views::render_login(state);
        return;
    }

    animate_panels(state);

    ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    // Prevents keyboard navigation from scrolling to the hidden part of a panel that is sliding.
    ImGui::SetNextWindowContentSize(viewport->WorkSize);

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
        // With liquid glass, the page continues behind the player bar.
        const bool glass = state.uses_glass();
        const float player_bar_height = 92.0f;
        const float side_width = 280.0f;
        const ImVec2 size = ImGui::GetWindowSize();
        const float panel_height = std::max(size.y - player_bar_height, 1.0f);
        state.covered_height = glass ? player_bar_height : 0.0f;

        // The side panel keeps its width and slides in from the edge, which avoids laying out its text again.
        const float side_visible = std::round(side_width * side_opening_.value);
        const float sidebar_width = std::round(
            components::sidebar_collapsed_width +
            (components::sidebar_expanded_width - components::sidebar_collapsed_width) * sidebar_expansion_.value);

        if(glass) render_backdrop(state);
        ImGui::SetCursorPos(ImVec2(0.0f, 0.0f));
        components::render_sidebar(state, sidebar_width, panel_height);

        ImGui::SetCursorPos(ImVec2(sidebar_width, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32.0f, 28.0f));
        // Each view has its own child window, which preserves its scroll position.
        const std::string content_id = "##Content" + std::to_string(static_cast<int>(state.current_view));
        ImGui::BeginChild(content_id.c_str(),
                          ImVec2(std::max(size.x - sidebar_width - side_visible, 1.0f), glass ? size.y : panel_height),
                          ImGuiChildFlags_AlwaysUseWindowPadding);
        // A new page is focused, so that the arrows work immediately.
        if(ImGui::IsWindowAppearing()) ImGui::SetWindowFocus();
        update_panel_focus(state, Panel::Content, false);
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
        // Lets the end of the page scroll above the player bar.
        if(state.covered_height > 0.0f) ImGui::Dummy(ImVec2(0.0f, state.covered_height));
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::PopStyleVar();

        // The page may have logged out.
        if(side_visible > 0.0f && state.current_view != core::View::Login) {
            ImGui::SetCursorPos(ImVec2(size.x - side_visible, 0.0f));
            if(side_shown_ == core::SidePanel::Queue) components::render_queue(state, side_width, panel_height);
            if(side_shown_ == core::SidePanel::Lyrics) components::render_lyrics(state, side_width, panel_height);
        }

        ImGui::SetCursorPos(ImVec2(0.0f, size.y - player_bar_height));
        components::render_player(state, size.x, player_bar_height);
    }
    ImGui::End();

    ImGui::PopStyleVar(4);
}

void Window::render_frame() {
    ImGui::Render();
    fallback_fonts_.release_after_use();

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

void Window::toggle_fullscreen() {
    const bool fullscreen = (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0;
    if(!SDL_SetWindowFullscreen(window_, !fullscreen)) {
        std::cerr << "[WARN] Cannot change the full screen mode: " << SDL_GetError() << "\n";
    }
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

    components::update_theme(state);
}

}
