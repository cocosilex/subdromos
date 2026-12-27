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
    const char *keys; ///< Keys to press.
    const char *action; ///< Effect.
};

/** @brief Listed shortcuts, including those handled by ImGui. */
inline constexpr ShortcutHelp shortcut_help[] = {
    {"Arrows", "Move inside a panel"},
    {"Tab / Shift + Tab", "Next or previous panel"},
    {"Enter", "Open or press the selected item"},
    {"Escape", "Hide the selection"},
    {"Backspace", "Return to the previous page"},
    {"Space", "Play or pause"},
    {"Ctrl + Left / Right", "Previous or next track"},
    {"Shift + Left / Right", "Seek 5 seconds back or forward"},
    {"Ctrl + Up / Down", "Change the volume"},
    {"M", "Mute or unmute"},
    {"S", "Turn shuffle on or off"},
    {"Q", "Show or hide the queue"},
    {"L", "Show or hide the lyrics"},
    {"F11", "Full screen"},
};

/**
 * @brief Runs the shortcut of a keyboard event, if any. Except for F11, they are disabled on the login page and while
 * typing. Main thread only, requires the ImGui context.
 * @param state Application state.
 * @param window Window switched to full screen by F11.
 * @param event Any SDL event.
 * @return true if the event was used, in which case it must not be forwarded to ImGui.
 */
bool handle_shortcut(core::AppState &state, Window &window, const SDL_Event &event);
}
