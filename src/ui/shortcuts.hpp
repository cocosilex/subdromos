/**
 * @file
 * @brief Keyboard shortcuts of the main page.
 */
#pragma once

#include "core/state.hpp"
#include "ui/window.hpp"

#include <SDL3/SDL_events.h>

namespace subdromos::ui {
/** @brief A shortcut listed on the settings page. */
struct ShortcutHelp {
    const char *group; ///< Heading. Shortcuts of the same group are consecutive.
    const char *keys; ///< Keys to press, where keys, "+" and "/" are separated by spaces.
    const char *action; ///< Effect.
};

/** @brief Listed shortcuts, including those handled by ImGui. */
inline constexpr ShortcutHelp shortcut_help[] = {
    {"Navigation", "Arrows", "Move inside a panel"},
    {"Navigation", "Tab / Shift + Tab", "Next or previous panel"},
    {"Navigation", "Enter", "Open or press the selected item"},
    {"Navigation", "Escape", "Close a menu or hide the selection"},
    {"Navigation", "Backspace", "Return to the previous page"},
    {"Navigation", "Alt + Left / Right", "Previous or next page"},
    {"Playback", "Space", "Play or pause"},
    {"Playback", "Ctrl + Left / Right", "Previous or next track"},
    {"Playback", "Shift + Left / Right", "Seek 5 seconds back or forward"},
    {"Playback", "Ctrl + Up / Down", "Change the volume"},
    {"Playback", "M", "Mute or unmute"},
    {"Playback", "S", "Turn shuffle on or off"},
    {"Playback", "R", "Repeat the track, the queue or nothing"},
    {"Display", "Q", "Show or hide the queue"},
    {"Display", "L", "Show or hide the lyrics"},
    {"Display", "F11", "Full screen"},
};

/**
 * @brief Runs the shortcut of a keyboard event or of a side button of the mouse, if any. Except for F11, they are disabled on the login page and while
 * typing. Main thread only, requires the ImGui context.
 * @param state Application state.
 * @param window Window switched to full screen by F11.
 * @param event Any SDL event.
 * @return true if the event was used, in which case it must not be forwarded to ImGui.
 */
bool handle_shortcut(core::AppState &state, Window &window, const SDL_Event &event);
}
