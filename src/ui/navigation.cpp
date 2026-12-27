/**
 * @file
 * @brief Implementation of the navigation between panels.
 */

#include "navigation.hpp"
#include "core/state.hpp"

#include "imgui.h"

namespace subdromos::ui {

void request_next_panel(core::AppState &state, bool backwards) {
    Panel next = Panel::Content;
    switch(state.focused_panel) {
        case Panel::None: break;
        case Panel::Sidebar: next = backwards ? Panel::Side : Panel::Content; break;
        case Panel::Content: next = backwards ? Panel::Sidebar : Panel::Side; break;
        case Panel::Side: next = backwards ? Panel::Content : Panel::Sidebar; break;
    }
    if(next == Panel::Side && state.side_panel == core::SidePanel::None)
        next = backwards ? Panel::Content : Panel::Sidebar;
    state.requested_panel = next;
}

void update_panel_focus(core::AppState &state, Panel panel, bool select_next) {
    if(state.requested_panel == panel) {
        state.requested_panel = Panel::None;
        ImGui::SetWindowFocus();
        ImGui::SetNavCursorVisible(true);
        if(select_next) ImGui::SetKeyboardFocusHere();
    }
    if(ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) state.focused_panel = panel;
}

}
