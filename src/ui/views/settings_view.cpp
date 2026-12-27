/**
 * @file
 * @brief Settings page.
 */

#include "core/state.hpp"
#include "ui/components/library_widgets.hpp"
#include "ui/components/widgets.hpp"
#include "ui/shortcuts.hpp"
#include "ui/theme.hpp"
#include "ui/views/views.hpp"

#include "imgui.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_misc.h>

#include <algorithm>
#include <iostream>
#include <string>

namespace subdromos::ui::views {
namespace {
/** @brief URL of the project repository. The corresponding row is hidden while this is empty. */
constexpr const char *repository_url = "https://github.com/cocosilex/subdromos";

/** @brief A project listed on the settings page. */
struct Credit {
    const char *name; ///< Project name.
    const char *purpose; ///< What it is used for.
    const char *license; ///< License name.
    const char *url; ///< Project page.
};

/** @brief Listed projects, limited to what users see and hear: graphics, fonts and audio. */
constexpr Credit credits[] = {
    {"Dear ImGui", "User interface", "MIT", "https://github.com/ocornut/imgui"},
    {"SDL", "Window and input", "Zlib", "https://github.com/libsdl-org/SDL"},
    {"Plus Jakarta Sans", "Font", "OFL 1.1", "https://github.com/tokotype/PlusJakartaSans"},
    {"Lucide", "Icon font", "ISC", "https://github.com/lucide-icons/lucide"},
    {"miniaudio", "Audio decoding and playback", "Public domain / MIT-0", "https://github.com/mackron/miniaudio"},
};

/**
 * @brief Draws right-aligned text.
 * @param right Right edge.
 * @param y Top.
 * @param max_width Available width.
 * @param size Font size.
 * @param color Color.
 * @param text Null-terminated string.
 */
void draw_text_right(float right, float y, float max_width, float size, ImU32 color, const char *text) {
    const float width = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
    components::draw_text_ellipsis(ImVec2(right - std::min(width, max_width), y), max_width, size, color, text);
}

/**
 * @brief Draws a row that opens a project page in the browser when clicked.
 * @param state Application state.
 * @param credit Project.
 */
void render_link(core::AppState &state, const Credit &credit) {
    const theme::Palette &theme = state.active_theme;
    const float height = 56.0f, padding = 12.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);

    if(ImGui::InvisibleButton(credit.name, ImVec2(width, height), ImGuiButtonFlags_EnableNav) &&
       !SDL_OpenURL(credit.url)) {
        std::cerr << "[DEBUG] SDL_OpenURL failed: " << SDL_GetError() << "\n";
    }
    const bool hovered = ImGui::IsItemHovered();
    if(hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height),
                                                  ImGui::GetColorU32(theme.card_hover_bg), 8.0f);
    }

    const float column = (width - padding * 3.0f) * 0.5f;
    const float right = pos.x + width - padding;
    const float first_y = pos.y + height * 0.5f - 18.0f, second_y = pos.y + height * 0.5f + 3.0f;
    const ImU32 muted = ImGui::GetColorU32(theme.text_muted);

    const std::string url = credit.url;
    const std::string address = url.substr(url.find("://") + 3);
    components::draw_text_ellipsis(ImVec2(pos.x + padding, first_y), column, theme::text_normal_size,
                                   ImGui::GetColorU32(theme.text_important), credit.name);
    components::draw_text_ellipsis(ImVec2(pos.x + padding, second_y), column, theme::text_small_size, muted,
                                   credit.purpose);
    draw_text_right(right, first_y + 2.0f, column, theme::text_small_size,
                    ImGui::GetColorU32(hovered ? theme.accent_hover : theme.accent), address.c_str());
    draw_text_right(right, second_y, column, theme::text_small_size, muted, credit.license);
}

/**
 * @brief Draws the account section, with the log out button.
 * @param state Application state.
 */
void render_account(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;

    ImGui::PushFont(nullptr, theme::text_large_size);
    ImGui::TextColored(theme.text_important, "Account");
    ImGui::PopFont();

    ImGui::PushStyleColor(ImGuiCol_Text, theme.on_accent);
    if(ImGui::Button("Log out")) state.logout();
    ImGui::PopStyleColor();
}

/**
 * @brief Draws the list of keyboard shortcuts.
 * @param state Application state.
 */
void render_shortcuts(const core::AppState &state) {
    const theme::Palette &theme = state.active_theme;

    ImGui::PushFont(nullptr, theme::text_large_size);
    ImGui::TextColored(theme.text_important, "Keyboard shortcuts");
    ImGui::PopFont();

    for(const ShortcutHelp &shortcut : shortcut_help) {
        ImGui::TextColored(theme.text_normal, "%s", shortcut.keys);
        ImGui::SameLine(220.0f);
        ImGui::TextColored(theme.text_muted, "%s", shortcut.action);
    }
}

/**
 * @brief Draws the info section.
 * @param state Application state.
 */
void render_info(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;

    ImGui::PushFont(nullptr, theme::text_large_size);
    ImGui::TextColored(theme.text_important, "About");
    ImGui::PopFont();
    ImGui::PushStyleColor(ImGuiCol_Text, theme.text_muted);
    ImGui::TextWrapped("subdromos is an OpenSubsonic music client. Repos for subdromos and main deps are linked below.");
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    if(*repository_url != '\0') {
        render_link(state, {"subdromos", "", "GPL-3", repository_url});
    }
    for(const Credit &credit : credits) {
        render_link(state, credit);
    }
    ImGui::PopStyleVar();
}
}

void render_settings(core::AppState &state) {
    components::page_title(state, "Settings");
    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    render_account(state);
    ImGui::Dummy(ImVec2(0.0f, 16.0f));
    render_shortcuts(state);
    ImGui::Dummy(ImVec2(0.0f, 16.0f));
    render_info(state);
}

}
