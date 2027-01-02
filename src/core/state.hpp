/**
 * @file
 * @brief Central application state.
 */
#pragma once

#include "audio/player.hpp"
#include "core/storage/cover_store.hpp"
#include "core/storage/credentials.hpp"
#include "core/library/library.hpp"
#include "core/threadpool.hpp"
#include "net/subsonic_session.hpp"
#include "ui/rendering/animation.hpp"
#include "ui/rendering/glass.hpp"
#include "ui/rendering/image_cache.hpp"
#include "ui/components/lyrics_view.hpp"
#include "ui/navigation.hpp"
#include "ui/rendering/redraw.hpp"
#include "ui/style/theme.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <iostream>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

namespace subdromos::core {
/** @brief Page displayed by the window. */
enum class View {
    Login, ///< Login form.
    Albums, ///< Grid of albums.
    Album, ///< Page of library.opened_album.
    Songs, ///< List of songs.
    Artists, ///< Grid of artists.
    Artist, ///< Page of library.opened_artist.
    Playlists, ///< Grid of playlists.
    Playlist, ///< Page of library.opened_playlist.
    Settings ///< Settings page.
};

/** @brief Section of the settings page, in the order of the tabs. */
enum class SettingsSection {
    Appearance, ///< Theme and layout.
    System, ///< Server, user, log out and stored covers.
    Shortcuts, ///< Keyboard shortcuts.
    About ///< Project links and credits.
};

/** @brief Panel displayed on the right of the page. */
enum class SidePanel {
    None, ///< Closed.
    Queue, ///< Play queue.
    Lyrics ///< Lyrics of the current track.
};

/** @brief Input of the space limit of the stored covers, on the settings page. */
struct CoverLimitInput {
    std::int64_t value = -1; ///< Number shown, in the selected unit. 0 for no limit, negative until read.
    bool gigabytes = false; ///< The unit is GB instead of MB.
    bool edited = false; ///< The input was changed, but not applied yet.
    bool unit_open = false; ///< The list of units was open in the last frame.
};

/**
 * @brief State of the application, owned by main().
 *
 * Only the main thread may write it. Workers hand results back through push_event().
 */
struct AppState {
    std::mutex session_mut; ///< Guards session.
    net::SubsonicSession session; ///< Authenticated session.
    audio::Player music_player{session, session_mut, ui::redraw::wake}; ///< Audio player.

    core::Library library; ///< Local copy of the server's library.
    View current_view = View::Login; ///< Displayed page.

    ui::theme::Options theme_options; ///< Choices of the user, see components::update_theme().
    ui::theme::Palette active_theme = ui::theme::DarkTheme; ///< Colors in use, derived from theme_options.
    ui::Glass glass; ///< Liquid glass effect, owned by ui::Window.
    float covered_height = 0.0f; ///< Bottom part of the page hidden by the player bar, 0 without liquid glass.
    unsigned int revealed_item = 0; ///< Last item moved out of the covered part, see components::reveal_focused_item().
    bool sidebar_collapsed = false; ///< The sidebar only displays icons.
    ui::theme::Fonts fonts; ///< Loaded fonts.
    ui::ImageCache images; ///< Cover art textures.
    CoverStore cover_store{default_covers_path()}; ///< Cover art files. Thread-safe, also used by the workers.
    bool store_covers = true; ///< Covers are read from and written to cover_store.
    CoverLimitInput cover_limit_input; ///< Limit of cover_store being typed.
    ui::LyricsView lyrics_view; ///< Animations of the lyrics panel.
    SettingsSection settings_section = SettingsSection::Appearance; ///< Section shown by View::Settings.
    ui::Spring settings_tab; ///< Position of the highlight on the settings page, as a section index.
    ui::Image logo; ///< Application icon texture, owned by ui::Window.

    // State of the player bar controls.
    ui::Panel requested_panel = ui::Panel::None; ///< Panel to focus in this frame, see ui/navigation.hpp.
    ui::Panel focused_panel = ui::Panel::None; ///< Last focused panel.
    SidePanel side_panel = SidePanel::None; ///< Panel shown on the right.
    bool seeking = false; ///< The seek slider is being dragged.
    float seek_target = 0.0f; ///< Position of the seek slider, from 0 to 1.
    float volume_before_mute = 1.0f; ///< Volume restored when unmuting.
    bool volume_unsaved = false; ///< The volume was changed with a key that is still held.

    std::mutex event_mutex; ///< Guards appstate_events.
    std::vector<std::function<void(AppState &)>> appstate_events; ///< Callbacks to run on the main thread.

    /**
     * @brief Shows a side panel instead of the current one, or closes it if it is already shown.
     * @param panel Panel to toggle.
     */
    void toggle_side_panel(SidePanel panel) { side_panel = side_panel == panel ? SidePanel::None : panel; }

    /**
     * @brief Tells whether the panels are made of liquid glass.
     * @return true if the option is on and the effect is available.
     */
    bool uses_glass() const { return theme_options.glass && glass.available(); }

    /**
     * @brief Remembers the volume restored when unmuting, unless it is 0. Must be called before the user starts
     * changing the volume, and not during the change, which may pass through low values. Main thread only.
     */
    void remember_volume() {
        const float volume = music_player.volume();
        if(volume > 0.0f) volume_before_mute = volume;
    }

    /** @brief Mutes, or restores the previous volume. Does not save the settings. Main thread only. */
    void toggle_mute() {
        remember_volume();
        music_player.set_volume(music_player.volume() > 0.0f ? 0.0f : volume_before_mute);
    }

    /**
     * @brief Returns to the login page, discards the session, queue, images and library, and deletes the
     * saved credentials. The stored covers are kept. Main thread only, between two frames: the interface must
     * call it through push_event(), as the frame being prepared refers to the deleted textures.
     */
    void logout() {
        current_view = View::Login;
        side_panel = SidePanel::None;
        music_player.clear_queue();
        {
            std::lock_guard lock(session_mut);
            session = net::SubsonicSession();
        }
        images.clear();
        library.reset();
        error_message.clear();

        std::error_code code;
        std::filesystem::remove(default_credentials_path(), code);
        if(code) std::cerr << "[WARN] Cannot delete the saved credentials: " << code.message() << "\n";
    }

    std::string error_message; ///< Error shown on the login page.
    bool is_authenticating = false; ///< A login request is in progress.
    Credentials creds; ///< Login form input, wiped after a successful login.

    static constexpr int worker_count = 4; ///< Number of network workers. Covers must not use all of them.

    /**
     * @brief Network workers. Must remain the last member: it is destroyed first, so that the workers are
     * joined while the objects they use are still alive.
     */
    core::ThreadPool threadpool{worker_count};
};

/**
 * @brief Queues a callback to run on the main thread, and wakes the main loop. Thread-safe.
 * @param state Application state.
 * @param event Callback.
 */
void push_event(AppState &state, std::function<void(AppState &)> event);

/**
 * @brief Runs the callbacks queued by the workers. Main thread only.
 * @param state Application state.
 */
void process_appstate_events(AppState &state);
}
