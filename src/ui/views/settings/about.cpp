/**
 * @file
 * @brief About section of the settings page: project links and credits.
 */

#include "ui/views/settings/settings_sections.hpp"
#include "ui/views/settings/settings_widgets.hpp"
#include "ui/components/widgets.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_misc.h>

#include <algorithm>
#include <cfloat>
#include <iostream>
#include <iterator>
#include <string>

namespace subdromos::ui::views::settings {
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
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width();

    if(ImGui::InvisibleButton(credit.name, ImVec2(width, row_height), ImGuiButtonFlags_EnableNav) &&
       !SDL_OpenURL(credit.url)) {
        std::cerr << "[DEBUG] SDL_OpenURL failed: " << SDL_GetError() << "\n";
    }
    components::reveal_focused_item(state);
    const bool hovered = ImGui::IsItemHovered();
    if(hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        draw_row_highlight(state, pos, width);
    }

    const float column = std::max((width - row_padding * 3.0f) * 0.5f, 1.0f);
    const float right = pos.x + width - row_padding, center = pos.y + row_height * 0.5f;
    const std::string url = credit.url;
    const std::string address = url.substr(url.find("://") + 3);
    draw_row_text(state, ImVec2(pos.x + row_padding, pos.y), column, credit.name, credit.purpose);
    draw_text_right(right, center - 17.0f, column, theme::text_small_size,
                    ImGui::GetColorU32(hovered ? theme.accent_hover : theme.accent), address.c_str());
    draw_text_right(right, center + 4.0f, column, theme::text_small_size, ImGui::GetColorU32(theme.text_muted),
                    credit.license);
}
}

void render_about(core::AppState &state) {
    const bool has_repository = *repository_url != '\0';
    if(has_repository) {
        draw_card(state, 1, row_height);
        render_link(state, {"subdromos", "OpenSubsonic music client", "GPL-3", repository_url});
        ImGui::Dummy(ImVec2(0.0f, 20.0f));
    }
    render_heading(state, "Built with");
    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    draw_card(state, std::size(credits), row_height);
    for(const Credit &credit : credits) {
        render_link(state, credit);
    }
}
}
