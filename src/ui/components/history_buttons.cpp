/**
 * @file
 * @brief Back and forward buttons.
 */

#include "ui/components/components.hpp"

#include "imgui.h"

namespace subdromos::ui::components {
namespace {
constexpr float button_size = 32.0f; ///< Side length of a button.

/**
 * @brief Draws one button, which is not reached by the arrow keys as it has a shortcut.
 * @param state Application state.
 * @param id ImGui identifier.
 * @param pos Top left corner on screen.
 * @param direction -1 to point to the left, 1 to the right.
 * @param enabled Whether it can be clicked.
 * @return true when clicked.
 */
bool history_button(const core::AppState &state, const char *id, ImVec2 pos, float direction, bool enabled) {
    const theme::Palette &theme = state.active_theme;
    ImDrawList *draw = ImGui::GetWindowDrawList();

    ImGui::SetCursorScreenPos(pos);
    ImGui::BeginDisabled(!enabled);
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(button_size, button_size));
    const bool hovered = ImGui::IsItemHovered();
    if(hovered) {
        draw->AddRectFilled(pos, ImVec2(pos.x + button_size, pos.y + button_size),
                            ImGui::GetColorU32(theme.card_hover_bg), 8.0f);
    }

    const ImVec2 center(pos.x + button_size * 0.5f, pos.y + button_size * 0.5f);
    const ImVec2 chevron[] = {ImVec2(center.x - 3.0f * direction, center.y - 6.0f),
                              ImVec2(center.x + 3.0f * direction, center.y),
                              ImVec2(center.x - 3.0f * direction, center.y + 6.0f)};
    draw->AddPolyline(chevron, 3, ImGui::GetColorU32(hovered ? theme.text_important : theme.text_normal), 2.0f);
    ImGui::EndDisabled();
    return clicked;
}
}

void render_history_buttons(core::AppState &state) {
    const ImGuiStyle &style = ImGui::GetStyle();
    const ImVec2 window = ImGui::GetWindowPos();
    // Space is always reserved for the scrollbar, as in collection_grid().
    const float right = window.x + ImGui::GetWindowWidth() - style.WindowPadding.x - style.ScrollbarSize;
    const float top = window.y + style.WindowPadding.y - ImGui::GetScrollY();

    const ImVec2 forward_pos(right - button_size, top);
    const ImVec2 back_pos(forward_pos.x - button_size - 4.0f, top);
    const bool back = history_button(state, "##HistoryBack", back_pos, -1.0f, state.pages.previous() != nullptr);
    const bool forward = history_button(state, "##HistoryForward", forward_pos, 1.0f, state.pages.has_next());
    if(back) core::go_back(state);
    if(forward) core::go_forward(state);
}
}
