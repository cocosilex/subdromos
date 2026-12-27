/**
 * @file
 * @brief Keyboard navigation between the panels of the main page.
 *
 * ImGui moves the selection inside the focused panel with the arrows. Tab focuses the next panel. The player
 * bar is excluded, as all its controls have a shortcut.
 */
#pragma once

namespace subdromos::core {
struct AppState;
}

namespace subdromos::ui {
/** @brief Part of the main page with its own keyboard navigation, in Tab order. */
enum class Panel {
    None, ///< No panel.
    Sidebar, ///< Left of the content.
    Content, ///< Current page.
    Side ///< Queue or lyrics, right of the content, if open.
};

/**
 * @brief Requests the focus for the panel after or before the focused one. Main thread only.
 * @param state Application state.
 * @param backwards Selects the previous panel.
 */
void request_next_panel(core::AppState &state, bool backwards);

/**
 * @brief Focuses the current ImGui window if its panel was requested, and records which panel is focused. To
 * be called inside the window of the panel, before the item to select. Main thread only.
 * @param state Application state.
 * @param panel Panel being drawn.
 * @param select_next Selects the next item. Otherwise, the last item used in the panel is selected.
 */
void update_panel_focus(core::AppState &state, Panel panel, bool select_next);
}
