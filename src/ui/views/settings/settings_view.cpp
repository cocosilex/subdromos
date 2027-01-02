/**
 * @file
 * @brief Settings page: title and tabs. The sections are in their own files.
 */

#include "ui/views/views.hpp"
#include "ui/views/settings/settings_sections.hpp"
#include "ui/components/library_widgets.hpp"
#include "ui/components/widgets.hpp"
#include "ui/rendering/animation.hpp"
#include "ui/style/icons.hpp"
#include "ui/style/theme.hpp"

#include "imgui.h"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <iterator>

namespace subdromos::ui::views {
namespace {
/** @brief Tab of the settings page. */
struct Tab {
    const char *icon; ///< Icon.
    const char *label; ///< Name of the section.
};

/** @brief Tabs, in the order of core::SettingsSection. */
constexpr Tab tabs[] = {
    {icons::Palette, "Appearance"},
    {icons::Settings, "System"},
    {icons::Keyboard, "Shortcuts"},
    {icons::Info, "About"},
};

/**
 * @brief Draws the tabs, with a highlight that slides to the selected one. The labels are replaced by tooltips
 * if there is not enough room.
 * @param state Application state.
 */
void render_tabs(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    constexpr std::size_t count = std::size(tabs);
    const float height = 40.0f, inset = 4.0f, icon_width = 48.0f;
    ImFont *font = ImGui::GetFont();
    ImDrawList *draw = ImGui::GetWindowDrawList();

    float widths[count], total = inset * 2.0f;
    for(std::size_t i = 0; i < count; ++i) {
        widths[i] = icon_width + font->CalcTextSizeA(theme::text_normal_size, FLT_MAX, 0.0f, tabs[i].label).x + 10.0f;
        total += widths[i];
    }
    const bool labels = total <= ImGui::GetContentRegionAvail().x;
    if(!labels) {
        std::fill(std::begin(widths), std::end(widths), icon_width);
        total = inset * 2.0f + icon_width * static_cast<float>(count);
    }

    const ImVec2 start = ImGui::GetCursorScreenPos();
    draw->AddRectFilled(start, ImVec2(start.x + total, start.y + height + inset * 2.0f),
                        ImGui::GetColorU32(theme.card_bg), 12.0f);

    // The highlight moves between the edges of the two nearest tabs.
    const float target = static_cast<float>(state.settings_section);
    if(ImGui::IsWindowAppearing()) {
        state.settings_tab = {target, 0.0f};
    } else {
        state.settings_tab.update(target, 22.0f, animation_seconds(), 0.002f);
    }
    const float position = std::clamp(state.settings_tab.value, 0.0f, static_cast<float>(count - 1));
    const std::size_t first = static_cast<std::size_t>(position), second = std::min(first + 1, count - 1);
    const float progress = position - static_cast<float>(first);
    float left = start.x + inset;
    for(std::size_t i = 0; i < first; ++i) left += widths[i];
    left += widths[first] * progress;
    const float width = widths[first] + (widths[second] - widths[first]) * progress;
    draw->AddRectFilled(ImVec2(left, start.y + inset), ImVec2(left + width, start.y + inset + height),
                        ImGui::GetColorU32(ImVec4(theme.accent.x, theme.accent.y, theme.accent.z, 0.16f)), 9.0f);

    float x = start.x + inset;
    for(std::size_t i = 0; i < count; ++i) {
        const core::SettingsSection section = static_cast<core::SettingsSection>(i);
        const ImVec2 pos(x, start.y + inset);
        x += widths[i];

        ImGui::SetCursorScreenPos(pos);
        if(ImGui::InvisibleButton(tabs[i].label, ImVec2(widths[i], height), ImGuiButtonFlags_EnableNav) &&
           state.settings_section != section) {
            state.settings_section = section;
            ImGui::SetScrollY(0.0f);
        }
        const bool selected = state.settings_section == section, hovered = ImGui::IsItemHovered();
        if(hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if(!labels) components::item_tooltip(tabs[i].label);

        const ImVec4 &text = selected || hovered ? theme.text_important : theme.text_normal;
        components::draw_icon(state, tabs[i].icon, ImVec2(pos.x + icon_width * 0.5f, pos.y + height * 0.5f), 18.0f,
                              ImGui::GetColorU32(selected ? theme.accent : text));
        if(labels) {
            draw->AddText(font, theme::text_normal_size,
                          ImVec2(pos.x + icon_width - 8.0f, pos.y + (height - theme::text_normal_size) * 0.5f),
                          ImGui::GetColorU32(text), tabs[i].label);
        }
    }
    ImGui::SetCursorScreenPos(start);
    ImGui::Dummy(ImVec2(total, height + inset * 2.0f));
}
}

void render_settings(core::AppState &state) {
    components::page_title(state, "Settings");
    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f)); // The rows of a card touch each other
    render_tabs(state);
    ImGui::Dummy(ImVec2(0.0f, 24.0f));
    switch(state.settings_section) {
        case core::SettingsSection::Appearance: settings::render_appearance(state); break;
        case core::SettingsSection::System: settings::render_system(state); break;
        case core::SettingsSection::Shortcuts: settings::render_shortcuts(state); break;
        case core::SettingsSection::About: settings::render_about(state); break;
    }
    ImGui::PopStyleVar();
}
}
