/**
 * @file
 * @brief Player bar.
 */

#include "core/storage/settings.hpp"
#include "imgui.h"
#include "ui/components/components.hpp"
#include "ui/components/widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/rendering/redraw.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

namespace subdromos::ui::components {
namespace {
constexpr float padding = 16.0f; ///< Horizontal margin of the bar.

/**
 * @brief Draws the cover, title and artist or error of the current track.
 * @param state Application state.
 * @param track Current track, if any.
 * @param bar Top left corner of the bar.
 * @param width Available width.
 * @param height Bar height.
 */
void render_track_info(core::AppState &state, const std::optional<audio::Track> &track, ImVec2 bar, float width,
                       float height) {
    const theme::Palette &theme = state.active_theme;

    const float cover = 56.0f;
    const ImVec2 cover_min(bar.x + padding, bar.y + (height - cover) * 0.5f);
    draw_cover(state, track ? track->cover_art : std::string(), icons::Music, cover_min, cover, 8.0f);

    const float text_x = cover_min.x + cover + 12.0f;
    const float text_width = bar.x + width - text_x;
    const float center_y = bar.y + height * 0.5f;

    if(!track) {
        draw_text_ellipsis(ImVec2(text_x, center_y - theme::text_normal_size * 0.5f), text_width,
                           theme::text_normal_size, ImGui::GetColorU32(theme.text_muted), "Nothing playing");
        return;
    }

    draw_text_ellipsis(ImVec2(text_x, center_y - 20.0f), text_width, theme::text_normal_size,
                       ImGui::GetColorU32(theme.text_important), track->title.c_str());

    const std::string error = state.music_player.error();
    draw_text_ellipsis(ImVec2(text_x, center_y + 3.0f), text_width, theme::text_small_size,
                       ImGui::GetColorU32(error.empty() ? theme.text_muted : theme.error),
                       error.empty() ? track->artist.c_str() : error.c_str());
}

/**
 * @brief Draws the play and pause button, or a spinner while loading.
 * @param state Application state.
 * @param size Diameter.
 */
void render_play_button(core::AppState &state, float size) {
    const theme::Palette &theme = state.active_theme;
    const audio::State playback = state.music_player.state();
    ImDrawList *draw = ImGui::GetWindowDrawList();

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    if(ImGui::InvisibleButton("##PlayPause", ImVec2(size, size), ImGuiButtonFlags_EnableNav)) {
        state.music_player.toggle_play_pause();
    }

    const ImVec2 center(pos.x + size * 0.5f, pos.y + size * 0.5f);
    const ImVec4 &background = ImGui::IsItemActive()    ? theme.accent_active
                               : ImGui::IsItemHovered() ? theme.accent_hover
                                                        : theme.accent;
    const ImU32 color = ImGui::GetColorU32(theme.on_accent);
    draw->AddCircleFilled(center, size * 0.5f, ImGui::GetColorU32(background));

    if(playback == audio::State::Loading) {
        draw_spinner(state, center, 18.0f, color);
    } else if(playback == audio::State::Playing) {
        draw->AddRectFilled(ImVec2(center.x - 6.0f, center.y - 7.0f), ImVec2(center.x - 2.0f, center.y + 7.0f), color,
                            1.0f);
        draw->AddRectFilled(ImVec2(center.x + 2.0f, center.y - 7.0f), ImVec2(center.x + 6.0f, center.y + 7.0f), color,
                            1.0f);
    } else {
        draw_play_symbol(center, color);
    }
}

/**
 * @brief Requests a frame for the next visible change of the timeline: its slider moves by whole pixels, and the elapsed
 * time by whole seconds.
 * @param position Playback position in seconds.
 * @param duration Length of the track in seconds.
 * @param width Width of the slider.
 */
void request_timeline_frame(float position, float duration, float width) {
    if(duration <= 0.0f || width <= 0.0f) return;
    const float seconds_per_pixel = duration / width;
    const float next_pixel = (std::floor(position / seconds_per_pixel + 0.5f) + 0.5f) * seconds_per_pixel;
    const float next_second = std::floor(position) + 1.0f;
    // The slider of a short track may lag slightly, to limit the number of frames.
    const float delay = std::min(std::max(next_pixel - position, 0.25f), next_second - position);
    // The position advances in steps, one for each period of the audio device. Without a margin, the frame could be
    // prepared just before the step that changes it, and another one would be needed.
    redraw::request_frame(delay + 0.03f);
}

/**
 * @brief Draws the seek slider with elapsed and total time.
 * @param state Application state.
 * @param pos Top left corner.
 * @param width Total width.
 */
void render_timeline(core::AppState &state, ImVec2 pos, float width) {
    const float duration = state.music_player.duration();
    const float time_width = 52.0f;
    const ImU32 color = ImGui::GetColorU32(state.active_theme.text_muted);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImFont *font = ImGui::GetFont();

    if(duration <= 0.0f) state.seeking = false;

    float progress = 0.0f;
    if(state.seeking) {
        progress = state.seek_target;
    } else if(duration > 0.0f) {
        const float position = state.music_player.position();
        progress = position / duration;
        if(state.music_player.state() == audio::State::Playing) {
            request_timeline_frame(position, duration, width - time_width * 2.0f);
        }
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x + time_width, pos.y));
    ImGui::BeginDisabled(duration <= 0.0f);
    if(slim_slider(state, "##Seek", progress, width - time_width * 2.0f)) {
        state.seeking = true;
        state.seek_target = progress;
    }
    // Seek only when the slider is released, not continuously while dragging.
    if(ImGui::IsItemDeactivated() && state.seeking) {
        state.music_player.seek(state.seek_target * duration);
        state.seeking = false;
    }
    ImGui::EndDisabled();

    const float text_y = pos.y + (16.0f - theme::text_small_size) * 0.5f - 1.0f;
    const TimeText elapsed = format_time(progress * duration);
    const TimeText total = format_time(duration);
    const float elapsed_width = font->CalcTextSizeA(theme::text_small_size, FLT_MAX, 0.0f, elapsed.text).x;
    draw->AddText(font, theme::text_small_size, ImVec2(pos.x + time_width - 10.0f - elapsed_width, text_y), color,
                  elapsed.text);
    draw->AddText(font, theme::text_small_size, ImVec2(pos.x + width - time_width + 10.0f, text_y), color, total.text);
}

/**
 * @brief Draws an icon button that is highlighted while the option it controls is on.
 * @param state Application state.
 * @param id ImGui identifier.
 * @param icon Icon glyph.
 * @param pos Top left corner on screen.
 * @param size Side length.
 * @param enabled Whether the option is on.
 * @return true when clicked.
 */
bool toggle_button(const core::AppState &state, const char *id, const char *icon, ImVec2 pos, float size,
                   bool enabled) {
    if(enabled) {
        const ImVec4 &accent = state.active_theme.accent;
        ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + size, pos.y + size),
                                                  ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.16f)),
                                                  8.0f);
    }
    ImGui::SetCursorScreenPos(pos);
    return icon_button(state, id, icon, size, 18.0f);
}

/**
 * @brief Draws the button selecting the next repeat mode, and saves changes.
 * @param state Application state.
 * @param pos Top left corner on screen.
 * @param size Side length.
 */
void render_repeat_button(core::AppState &state, ImVec2 pos, float size) {
    const audio::RepeatMode mode = state.music_player.repeat();
    const char *icon = mode == audio::RepeatMode::Track ? icons::RepeatOne : icons::Repeat;
    if(toggle_button(state, "##CycleRepeat", icon, pos, size, mode != audio::RepeatMode::Off)) {
        state.music_player.cycle_repeat();
        core::save_settings(state, core::default_settings_path());
    }
    // Like the other tooltips, describes the effect of a click.
    item_tooltip(mode == audio::RepeatMode::Off     ? "Repeat the track"
                 : mode == audio::RepeatMode::Track ? "Repeat the queue"
                                                    : "Turn repeat off");
}

/**
 * @brief Draws the buttons showing or hiding the lyrics and the queue, left of the volume controls.
 * @param state Application state.
 * @param bar Top left corner of the bar.
 * @param bar_width Bar width.
 * @param height Bar height.
 */
void render_panel_buttons(core::AppState &state, ImVec2 bar, float bar_width, float height) {
    const float slider_width = 110.0f, button = 32.0f, gap = 6.0f;
    const ImVec2 queue_pos(bar.x + bar_width - padding - slider_width - (gap + button) * 2.0f,
                           bar.y + (height - button) * 0.5f);
    const ImVec2 lyrics_pos(queue_pos.x - gap - button, queue_pos.y);

    if(toggle_button(state, "##ToggleLyrics", icons::Microphone, lyrics_pos, button,
                     state.side_panel == core::SidePanel::Lyrics)) {
        state.toggle_side_panel(core::SidePanel::Lyrics);
    }
    item_tooltip("Lyrics");
    if(toggle_button(state, "##ToggleQueue", icons::ListVideo, queue_pos, button,
                     state.side_panel == core::SidePanel::Queue)) {
        state.toggle_side_panel(core::SidePanel::Queue);
    }
    item_tooltip("Queue");
}

/**
 * @brief Draws the mute button and volume slider, and saves changes.
 * @param state Application state.
 * @param bar Top left corner of the bar.
 * @param bar_width Bar width.
 * @param height Bar height.
 */
void render_volume(core::AppState &state, ImVec2 bar, float bar_width, float height) {
    const float slider_width = 110.0f, button = 32.0f;
    const float x = bar.x + bar_width - padding - slider_width - 6.0f - button;
    const float center_y = bar.y + height * 0.5f;
    float volume = state.music_player.volume();

    const char *icon = volume <= 0.0f ? icons::VolumeMuted : volume < 0.5f ? icons::VolumeLow : icons::VolumeHigh;
    ImGui::SetCursorScreenPos(ImVec2(x, center_y - button * 0.5f));
    if(icon_button(state, "##Mute", icon, button, 18.0f)) {
        state.toggle_mute();
        volume = state.music_player.volume();
        core::save_settings(state, core::default_settings_path());
    }

    ImGui::SetCursorScreenPos(ImVec2(x + button + 6.0f, center_y - 8.0f));
    const bool changed = slim_slider(state, "##Volume", volume, slider_width);
    if(ImGui::IsItemActivated()) state.remember_volume(); // Before the first change of a drag
    if(changed) state.music_player.set_volume(volume);
    // Save only when the slider is released, not continuously while dragging.
    if(ImGui::IsItemDeactivated()) {
        core::save_settings(state, core::default_settings_path());
    }
}
}

void render_player(core::AppState &state, float width, float height) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, panel_background(state));
    // Excluded from keyboard navigation, as all its controls have a shortcut.
    ImGui::BeginChild("##PlayerBar", ImVec2(width, height), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav);

    const ImVec2 bar = ImGui::GetWindowPos();
    draw_panel_glass(state);
    ImGui::GetWindowDrawList()->AddLine(bar, ImVec2(bar.x + width, bar.y),
                                        ImGui::GetColorU32(state.active_theme.delimiter));

    // Both sides have the same width, which keeps the controls centered in the window.
    const float side_width = std::clamp(width * 0.28f, 200.0f, 360.0f);
    const std::optional<audio::Track> track = state.music_player.current_track();

    render_track_info(state, track, bar, side_width, height);

    const float play_size = 38.0f, skip_size = 32.0f, gap = 14.0f;
    const float controls_y = bar.y + 12.0f;
    const float center_x = bar.x + width * 0.5f;
    const float skip_y = controls_y + (play_size - skip_size) * 0.5f;

    const bool shuffle = state.music_player.shuffle();
    const ImVec2 shuffle_pos(center_x - play_size * 0.5f - (gap + skip_size) * 2.0f, skip_y);
    if(toggle_button(state, "##ToggleShuffle", icons::Shuffle, shuffle_pos, skip_size, shuffle)) {
        state.music_player.set_shuffle(!shuffle);
        core::save_settings(state, core::default_settings_path());
    }
    item_tooltip(shuffle ? "Turn shuffle off" : "Turn shuffle on");

    ImGui::BeginDisabled(!track);
    ImGui::SetCursorScreenPos(ImVec2(center_x - play_size * 0.5f - gap - skip_size, skip_y));
    if(icon_button(state, "##Previous", icons::SkipBack, skip_size, 18.0f)) {
        state.music_player.previous();
    }
    ImGui::SetCursorScreenPos(ImVec2(center_x - play_size * 0.5f, controls_y));
    render_play_button(state, play_size);
    ImGui::SetCursorScreenPos(ImVec2(center_x + play_size * 0.5f + gap, skip_y));
    if(icon_button(state, "##Next", icons::SkipForward, skip_size, 18.0f)) {
        state.music_player.next();
    }
    ImGui::EndDisabled();

    render_repeat_button(state, ImVec2(center_x + play_size * 0.5f + gap * 2.0f + skip_size, skip_y), skip_size);

    const float timeline_width = std::min(width - side_width * 2.0f - padding * 2.0f, 640.0f);
    render_timeline(state, ImVec2(center_x - timeline_width * 0.5f, controls_y + play_size + 8.0f), timeline_width);

    render_panel_buttons(state, bar, width, height);
    render_volume(state, bar, width, height);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

}
