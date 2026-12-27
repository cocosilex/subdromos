/**
 * @file
 * @brief Navigation sidebar.
 */

#include "core/settings.hpp"
#include "imgui.h"
#include "ui/components/components.hpp"
#include "ui/components/widgets.hpp"
#include "ui/icons.hpp"

#include <algorithm>

namespace subdromos::ui::components {
namespace {
constexpr float item_height = 40.0f; ///< Height of a navigation item.

/**
 * @brief Returns the opacity of the labels in the current window, which follows its width.
 * @return From 0 when collapsed to 1 when expanded.
 */
float label_opacity() {
    const float expansion =
        (ImGui::GetWindowWidth() - sidebar_collapsed_width) / (sidebar_expanded_width - sidebar_collapsed_width);
    return std::clamp(expansion * 2.0f - 1.0f, 0.0f, 1.0f); // Hidden before there is no room left
}

/**
 * @brief Draws a sidebar entry. The label becomes a tooltip while the sidebar is collapsed.
 * @param state Application state.
 * @param icon Icon glyph.
 * @param label Text, also used as identifier.
 * @param selected Whether to highlight it.
 * @return true when clicked.
 */
bool nav_item(core::AppState &state, const char *icon, const char *label, bool selected) {
    const theme::Palette &theme = state.active_theme;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 size(ImGui::GetContentRegionAvail().x, item_height);

    // Tab selects the entry of the current page. Exactly one entry is selected on every page.
    if(selected) update_panel_focus(state, Panel::Sidebar, true);
    const bool clicked = ImGui::InvisibleButton(label, size, ImGuiButtonFlags_EnableNav);
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList *draw = ImGui::GetWindowDrawList();

    if(selected || hovered) {
        ImVec4 background = theme.card_hover_bg;
        if(selected) background = ImVec4(theme.accent.x, theme.accent.y, theme.accent.z, 0.16f);
        draw->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), ImGui::GetColorU32(background), 8.0f);
    }

    const float center_y = pos.y + size.y * 0.5f;
    draw_icon(state, icon, ImVec2(pos.x + 22.0f, center_y), 18.0f,
              ImGui::GetColorU32(selected ? theme.accent : theme.text_normal));
    if(state.sidebar_collapsed) item_tooltip(label);

    ImVec4 color = selected || hovered ? theme.text_important : theme.text_normal;
    color.w *= label_opacity();
    draw->AddText(ImVec2(pos.x + 42.0f, center_y - ImGui::GetFontSize() * 0.5f), ImGui::GetColorU32(color), label);
    return clicked;
}

/**
 * @brief Draws a sidebar entry that opens a page.
 * @param state Application state.
 * @param icon Icon glyph.
 * @param label Text.
 * @param view Page to open.
 */
void nav_view(core::AppState &state, const char *icon, const char *label, core::View view) {
    // An album page belongs to either Albums or Artists, depending on where it was opened from.
    core::View current = state.current_view;
    if(current == core::View::Album)
        current = state.library.opened_album.from_artist ? core::View::Artists : core::View::Albums;
    if(current == core::View::Artist) current = core::View::Artists;
    if(current == core::View::Playlist) current = core::View::Playlists;
    if(nav_item(state, icon, label, current == view)) {
        state.current_view = view;
    }
}

/**
 * @brief Draws the logo and application name, which collapse or expand the sidebar when clicked.
 * @param state Application state.
 */
void render_logo(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float tile = 32.0f;
    ImDrawList *draw = ImGui::GetWindowDrawList();

    const bool collapsed = state.sidebar_collapsed;
    if(ImGui::InvisibleButton("##Logo", ImVec2(ImGui::GetContentRegionAvail().x, tile), ImGuiButtonFlags_EnableNav)) {
        state.sidebar_collapsed = !state.sidebar_collapsed;
        core::save_settings(state, core::default_settings_path());
    }
    if(ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    item_tooltip(collapsed ? "Expand sidebar" : "Collapse sidebar");

    draw->AddImage(state.logo.texture, ImVec2(pos.x + 6.0f, pos.y), ImVec2(pos.x + 6.0f + tile, pos.y + tile));
    ImVec4 color = theme.text_important;
    color.w *= label_opacity();
    draw->AddText(ImGui::GetFont(), theme::text_large_size,
                  ImVec2(pos.x + 6.0f + tile + 10.0f, pos.y + (tile - theme::text_large_size) * 0.5f),
                  ImGui::GetColorU32(color), "subdromos");
    ImGui::Dummy(ImVec2(0.0f, 12.0f));
}
}

void render_sidebar(core::AppState &state, float width, float height) {
    const theme::Palette &theme = state.active_theme;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme.sidebar_bg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 16.0f));
    ImGui::BeginChild("##Sidebar", ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoScrollbar);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 4.0f));

    const ImVec2 pos = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddLine(ImVec2(pos.x + size.x - 1.0f, pos.y), ImVec2(pos.x + size.x - 1.0f, pos.y + size.y),
                  ImGui::GetColorU32(theme.delimiter));

    render_logo(state);

    nav_view(state, icons::Disc, "Albums", core::View::Albums);
    nav_view(state, icons::User, "Artists", core::View::Artists);
    nav_view(state, icons::Music, "Songs", core::View::Songs);
    nav_view(state, icons::ListMusic, "Playlists", core::View::Playlists);

    // Items aligned to the bottom of the sidebar.
    ImGui::SetCursorPosY(size.y - 16.0f - item_height * 2.0f - 4.0f);
    if(nav_item(state, state.dark_theme ? icons::Sun : icons::Moon, state.dark_theme ? "Light theme" : "Dark theme",
                false)) {
        state.dark_theme = !state.dark_theme;
        state.active_theme = state.dark_theme ? theme::DarkTheme : theme::LightTheme;
        theme::apply(state.active_theme);
        core::save_settings(state, core::default_settings_path());
    }
    nav_view(state, icons::Settings, "Settings", core::View::Settings);

    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}
}
