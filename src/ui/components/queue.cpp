/**
 * @file
 * @brief Play queue panel.
 */

#include "imgui.h"
#include "ui/components/components.hpp"
#include "ui/components/widgets.hpp"
#include "ui/style/icons.hpp"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <vector>

namespace subdromos::ui::components {
namespace {
constexpr float row_height = 52.0f; ///< Height of a track.
constexpr float cover_size = 40.0f; ///< Cover size in a row.

/**
 * @brief Draws one track of the queue.
 * @param state Application state.
 * @param track Track.
 * @param current The track is the current one of the queue.
 * @return true when clicked.
 */
bool queue_row(core::AppState &state, const audio::Track &track, bool current) {
    const theme::Palette &theme = state.active_theme;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);

    const bool clicked = ImGui::InvisibleButton("##Track", ImVec2(width, row_height), ImGuiButtonFlags_EnableNav);
    if(!ImGui::IsItemVisible()) return clicked;

    const bool hovered = ImGui::IsItemHovered();
    if(hovered) {
        draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + row_height), ImGui::GetColorU32(theme.card_hover_bg),
                            8.0f);
    } else if(current) {
        const ImVec4 background(theme.accent.x, theme.accent.y, theme.accent.z, 0.16f);
        draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + row_height), ImGui::GetColorU32(background), 8.0f);
    }

    const float center_y = pos.y + row_height * 0.5f;
    const ImVec2 cover_pos(pos.x + 6.0f, center_y - cover_size * 0.5f);
    draw_cover(state, track.cover_art, icons::Music, cover_pos, cover_size, 6.0f);

    const audio::State playback = state.music_player.state();
    if(hovered || (current && playback != audio::State::Stopped)) {
        draw->AddRectFilled(cover_pos, ImVec2(cover_pos.x + cover_size, cover_pos.y + cover_size),
                            IM_COL32(0, 0, 0, 150), 6.0f);
        const ImVec2 center(cover_pos.x + cover_size * 0.5f, center_y);
        if(hovered) {
            draw_play_symbol(center, IM_COL32_WHITE);
        } else {
            draw_playing_bars(center, ImGui::GetColorU32(theme.accent), playback == audio::State::Playing);
        }
    }

    const float text_x = cover_pos.x + cover_size + 10.0f;
    const float text_width = pos.x + width - 6.0f - text_x;
    draw_text_ellipsis(ImVec2(text_x, center_y - 18.0f), text_width, theme::text_normal_size,
                       ImGui::GetColorU32(current ? theme.accent : theme.text_important), track.title.c_str());
    draw_text_ellipsis(ImVec2(text_x, center_y + 3.0f), text_width, theme::text_small_size,
                       ImGui::GetColorU32(theme.text_muted), track.artist.c_str());
    return clicked;
}

/**
 * @brief Draws the panel title, with the clear button on its right unless the queue is empty.
 * @param state Application state.
 */
void render_title(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = 28.0f;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImFont *font = ImGui::GetFont();

    draw->AddText(font, theme::text_large_size, ImVec2(pos.x, pos.y + (height - theme::text_large_size) * 0.5f),
                  ImGui::GetColorU32(theme.text_important), "Queue");

    if(state.music_player.queue_size() > 0) {
        const char *label = "Clear";
        const float margin = 8.0f;
        const float text_width = font->CalcTextSizeA(theme::text_small_size, FLT_MAX, 0.0f, label).x;
        const ImVec2 button(pos.x + width - text_width - margin * 2.0f, pos.y);

        ImGui::SetCursorScreenPos(button);
        if(ImGui::InvisibleButton("##ClearQueue", ImVec2(text_width + margin * 2.0f, height),
                                  ImGuiButtonFlags_EnableNav)) {
            state.music_player.clear_queue();
        }
        const bool hovered = ImGui::IsItemHovered();
        if(hovered) {
            draw->AddRectFilled(button, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(theme.card_hover_bg),
                                8.0f);
        }
        draw->AddText(font, theme::text_small_size,
                      ImVec2(button.x + margin, pos.y + (height - theme::text_small_size) * 0.5f),
                      ImGui::GetColorU32(hovered ? theme.text_important : theme.text_muted), label);
    }

    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(width, height + 8.0f));
}
}

void render_queue(core::AppState &state, float width, float height) {
    const theme::Palette &theme = state.active_theme;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, panel_background(state));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 16.0f));
    ImGui::BeginChild("##Queue", ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding);

    const ImVec2 pos = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    draw_panel_glass(state);
    ImGui::GetWindowDrawList()->AddLine(pos, ImVec2(pos.x, pos.y + size.y), ImGui::GetColorU32(theme.delimiter));

    render_title(state);
    update_panel_focus(state, Panel::Side, true);

    // The list scrolls on its own, below the title.
    const bool appearing = ImGui::IsWindowAppearing();
    ImGui::BeginChild("##QueueTracks", ImVec2(0.0f, 0.0f), ImGuiChildFlags_NavFlattened);
    const std::size_t count = state.music_player.queue_size();
    const std::size_t current = state.music_player.queue_position();

    if(count == 0) {
        draw_empty_message(state, icons::ListVideo, "The queue is empty");
    }

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    // Opening the panel shows the current track first.
    if(appearing) ImGui::SetScrollY(row_height * static_cast<float>(current));

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(count), row_height);
    while(clipper.Step()) {
        const std::size_t first = static_cast<std::size_t>(clipper.DisplayStart);
        const std::vector<audio::Track> tracks =
            state.music_player.queue_slice(first, static_cast<std::size_t>(clipper.DisplayEnd) - first);
        for(std::size_t i = 0; i < tracks.size(); ++i) {
            const std::size_t index = first + i;
            // The track is part of the identifier, so that a click has no effect if the queue changes before
            // the button is released.
            ImGui::PushID(static_cast<int>(index));
            ImGui::PushID(tracks[i].id.c_str());
            if(queue_row(state, tracks[i], index == current)) {
                state.music_player.play_queued(index);
            }
            ImGui::PopID();
            ImGui::PopID();
        }
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}
}
