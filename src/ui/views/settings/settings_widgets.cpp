/**
 * @file
 * @brief Implementation of the cards and rows of the settings page.
 */

#include "ui/views/settings/settings_widgets.hpp"
#include "ui/components/widgets.hpp"
#include "ui/rendering/animation.hpp"

#include <algorithm>
#include <numeric>

namespace subdromos::ui::views::settings {
namespace {
constexpr float max_width = 720.0f; ///< Width limit, so that both ends of a row stay close enough to read.
}

float card_width() { return std::clamp(ImGui::GetContentRegionAvail().x, 1.0f, max_width); }

void render_heading(const core::AppState &state, const char *text) {
    ImGui::PushFont(nullptr, theme::text_small_size);
    ImGui::TextColored(state.active_theme.text_muted, "%s", text);
    ImGui::PopFont();
}

void draw_card(const core::AppState &state, const std::vector<float> &heights) {
    const theme::Palette &theme = state.active_theme;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 end(pos.x + card_width(), std::accumulate(heights.begin(), heights.end(), pos.y));
    draw->AddRectFilled(pos, end, ImGui::GetColorU32(theme.card_bg), 12.0f);
    draw->AddRect(pos, end, ImGui::GetColorU32(theme.delimiter), 12.0f);
    float y = pos.y;
    for(std::size_t i = 0; i + 1 < heights.size(); ++i) {
        y += heights[i];
        draw->AddLine(ImVec2(pos.x + row_padding, y), ImVec2(end.x - row_padding, y),
                      ImGui::GetColorU32(theme.delimiter));
    }
}

void draw_card(const core::AppState &state, std::size_t rows, float height) {
    draw_card(state, std::vector<float>(rows, height));
}

void draw_row_highlight(const core::AppState &state, ImVec2 pos, float width) {
    const float inset = 4.0f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(pos.x + inset, pos.y + inset),
                                              ImVec2(pos.x + width - inset, pos.y + row_height - inset),
                                              ImGui::GetColorU32(state.active_theme.card_hover_bg), 9.0f);
}

void draw_row_text(const core::AppState &state, ImVec2 pos, float width, const char *title, const char *description) {
    const theme::Palette &theme = state.active_theme;
    const float center = pos.y + row_height * 0.5f;
    width = std::max(width, 1.0f);
    components::draw_text_ellipsis(ImVec2(pos.x, center - 19.0f), width, theme::text_normal_size,
                                   ImGui::GetColorU32(theme.text_important), title);
    components::draw_text_ellipsis(ImVec2(pos.x, center + 4.0f), width, theme::text_small_size,
                                   ImGui::GetColorU32(theme.text_muted), description);
}

bool switch_row(core::AppState &state, const char *title, const char *description, bool enabled) {
    const theme::Palette &theme = state.active_theme;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width();
    const bool clicked = ImGui::InvisibleButton(title, ImVec2(width, row_height), ImGuiButtonFlags_EnableNav);
    if(ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        draw_row_highlight(state, pos, width);
    }

    components::reveal_focused_item(state);

    const float target = enabled ? 1.0f : 0.0f;
    float &value = *ImGui::GetStateStorage()->GetFloatRef(ImGui::GetItemID(), target);
    value = approach(value, target, 18.0f);

    const ImVec2 size(42.0f, 24.0f);
    const ImVec2 track(pos.x + width - row_padding - size.x, pos.y + (row_height - size.y) * 0.5f);
    const ImVec2 track_end(track.x + size.x, track.y + size.y);
    const float radius = size.y * 0.5f;
    ImVec4 filled = theme.accent;
    filled.w *= value;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(track, track_end, ImGui::GetColorU32(theme.slider_track), radius);
    draw->AddRectFilled(track, track_end, ImGui::GetColorU32(filled), radius);
    draw->AddCircleFilled(ImVec2(track.x + radius + (size.x - size.y) * value, track.y + radius), radius - 4.0f,
                          ImGui::GetColorU32(enabled ? theme.on_accent : theme.text_important));

    draw_row_text(state, ImVec2(pos.x + row_padding, pos.y), track.x - pos.x - row_padding * 2.0f, title, description);
    return clicked;
}
}
