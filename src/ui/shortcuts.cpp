/**
 * @file
 * @brief Implementation of the keyboard shortcuts.
 */

#include "shortcuts.hpp"
#include "core/storage/settings.hpp"
#include "ui/navigation.hpp"

#include "imgui.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>

namespace subdromos::ui {
namespace {
constexpr float seek_step = 5.0f; ///< In seconds.
constexpr float volume_step = 0.05f; ///< From 0 to 1.

/**
 * @brief Moves within the current track. Does nothing if its length is unknown.
 * @param player Audio player.
 * @param seconds Offset from the current position.
 */
void seek_by(audio::Player &player, float seconds) {
    const float duration = player.duration();
    if(duration > 0.0f) player.seek(std::clamp(player.position() + seconds, 0.0f, duration));
}

/**
 * @brief Handles the shortcuts using Ctrl. They repeat while held, except for changing the track.
 * @param state Application state.
 * @param key Pressed key.
 * @return true if it is a shortcut.
 */
bool handle_ctrl(core::AppState &state, const SDL_KeyboardEvent &key) {
    audio::Player &player = state.music_player;
    switch(key.key) {
        case SDLK_LEFT:
            if(!key.repeat) player.previous();
            return true;
        case SDLK_RIGHT:
            if(!key.repeat) player.next();
            return true;
        case SDLK_UP:
        case SDLK_DOWN:
            if(!state.volume_unsaved) state.remember_volume(); // Only when the key is pressed, not while it is held
            player.set_volume(player.volume() + (key.key == SDLK_UP ? volume_step : -volume_step));
            state.volume_unsaved = true;
            return true;
        default: return false;
    }
}

/**
 * @brief Handles the shortcuts without modifier, which do not repeat while held.
 * @param state Application state.
 * @param key Pressed key.
 * @return true if it is a shortcut.
 */
bool handle_plain(core::AppState &state, const SDL_KeyboardEvent &key) {
    switch(key.key) {
        case SDLK_SPACE:
            if(!key.repeat) state.music_player.toggle_play_pause();
            return true;
        case SDLK_ESCAPE:
            // ImGui closes the popup itself.
            if(ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) return false;
            ImGui::SetNavCursorVisible(false);
            return true;
        case SDLK_BACKSPACE:
            if(!key.repeat) core::go_back(state);
            return true;
        case SDLK_M:
            if(key.repeat) return true;
            state.toggle_mute();
            break;
        case SDLK_S:
            if(key.repeat) return true;
            state.music_player.set_shuffle(!state.music_player.shuffle());
            break;
        case SDLK_R:
            if(key.repeat) return true;
            state.music_player.cycle_repeat();
            break;
        case SDLK_Q:
            if(!key.repeat) state.toggle_side_panel(core::SidePanel::Queue);
            return true;
        case SDLK_L:
            if(!key.repeat) state.toggle_side_panel(core::SidePanel::Lyrics);
            return true;
        default: return false;
    }
    core::save_settings(state, core::default_settings_path());
    return true;
}
}

bool handle_shortcut(core::AppState &state, Window &window, const SDL_Event &event) {
    if(event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F11 && !event.key.repeat) {
        window.toggle_fullscreen();
    }

    if(event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
       (event.button.button == SDL_BUTTON_X1 || event.button.button == SDL_BUTTON_X2)) {
        // The history only contains the login page before logging in.
        event.button.button == SDL_BUTTON_X1 ? core::go_back(state) : core::go_forward(state);
        return true;
    }

    // The volume is saved once the key is released.
    if(event.type == SDL_EVENT_KEY_UP && state.volume_unsaved &&
       (event.key.key == SDLK_UP || event.key.key == SDLK_DOWN)) {
        state.volume_unsaved = false;
        core::save_settings(state, core::default_settings_path());
    }

    if(event.type != SDL_EVENT_KEY_DOWN || state.pages.view() == core::View::Login || ImGui::GetIO().WantTextInput) {
        return false;
    }

    const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
    const bool shift = (event.key.mod & SDL_KMOD_SHIFT) != 0;
    const bool alt = (event.key.mod & SDL_KMOD_LALT) != 0;
    if(alt && !ctrl && !shift && (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT)) {
        if(event.key.repeat) return true;
        event.key.key == SDLK_LEFT ? core::go_back(state) : core::go_forward(state);
        return true;
    }
    if((event.key.mod & (SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0 || (ctrl && shift)) return false;

    if(event.key.key == SDLK_TAB) {
        if(!event.key.repeat) request_next_panel(state, shift);
        return true;
    }
    if(ctrl) return handle_ctrl(state, event.key);
    if(!shift) return handle_plain(state, event.key);
    if(event.key.key != SDLK_LEFT && event.key.key != SDLK_RIGHT) return false;
    seek_by(state.music_player, event.key.key == SDLK_RIGHT ? seek_step : -seek_step);
    return true;
}
}
