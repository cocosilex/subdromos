/**
 * @file
 * @brief Application of a palette to the ImGui style.
 */

#include "theme.hpp"

namespace subdromos::ui::theme {

void apply(const Palette &p) {
    ImGuiStyle &style = ImGui::GetStyle();
    ImVec4 *c = style.Colors;
    const ImVec4 transparent(0.0f, 0.0f, 0.0f, 0.0f);

    c[ImGuiCol_WindowBg] = p.root_bg;
    c[ImGuiCol_ChildBg] = transparent;
    c[ImGuiCol_PopupBg] = p.card_bg;

    c[ImGuiCol_Text] = p.text_normal;
    c[ImGuiCol_TextDisabled] = p.text_muted;
    c[ImGuiCol_TextSelectedBg] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.35f);
    c[ImGuiCol_InputTextCursor] = p.text_important;

    c[ImGuiCol_FrameBg] = p.input_bg;
    c[ImGuiCol_FrameBgHovered] = p.input_bg;
    c[ImGuiCol_FrameBgActive] = p.input_bg;

    c[ImGuiCol_Button] = p.accent;
    c[ImGuiCol_ButtonHovered] = p.accent_hover;
    c[ImGuiCol_ButtonActive] = p.accent_active;

    c[ImGuiCol_Header] = p.card_hover_bg;
    c[ImGuiCol_HeaderHovered] = p.card_hover_bg;
    c[ImGuiCol_HeaderActive] = p.card_hover_bg;

    c[ImGuiCol_Border] = p.delimiter;
    c[ImGuiCol_Separator] = p.delimiter;
    c[ImGuiCol_NavCursor] = p.accent;

    c[ImGuiCol_ScrollbarBg] = transparent;
    c[ImGuiCol_ScrollbarGrab] = p.delimiter;
    c[ImGuiCol_ScrollbarGrabHovered] = p.text_muted;
    c[ImGuiCol_ScrollbarGrabActive] = p.text_muted;

    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.PopupRounding = 8.0f;
    style.FrameRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;

    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 0.0f;
    style.FrameBorderSize = 1.0f;

    style.FramePadding = ImVec2(12.0f, 10.0f);
    style.ItemSpacing = ImVec2(8.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 6.0f);
}

}
