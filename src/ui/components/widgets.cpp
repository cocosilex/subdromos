/**
 * @file
 * @brief Implementation of the shared drawing functions.
 */

#include "core/storage/settings.hpp"
#include "ui/components/widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/rendering/redraw.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace subdromos::ui::components {

TimeText format_time(float seconds) {
    const int total = std::max(0, static_cast<int>(seconds));
    TimeText out;
    if(total >= 3600) {
        std::snprintf(out.text, sizeof(out.text), "%d:%02d:%02d", total / 3600, total / 60 % 60, total % 60);
    } else {
        std::snprintf(out.text, sizeof(out.text), "%d:%02d", total / 60, total % 60);
    }
    return out;
}

void draw_icon(const core::AppState &state, const char *icon, ImVec2 center, float size, ImU32 color) {
    const ImVec2 extent = state.fonts.icons->CalcTextSizeA(size, FLT_MAX, 0.0f, icon);
    const ImVec2 pos(std::round(center.x - extent.x * 0.5f), std::round(center.y - extent.y * 0.5f));
    ImGui::GetWindowDrawList()->AddText(state.fonts.icons, size, pos, color, icon);
}

void draw_play_symbol(ImVec2 center, ImU32 color) {
    // Offset to the right so that the triangle appears visually centered.
    ImGui::GetWindowDrawList()->AddTriangleFilled(ImVec2(center.x - 4.5f, center.y - 7.5f),
                                                  ImVec2(center.x + 8.0f, center.y),
                                                  ImVec2(center.x - 4.5f, center.y + 7.5f), color);
}

void draw_playing_bars(ImVec2 center, ImU32 color, bool animated) {
    constexpr int count = 3;
    constexpr float bar_width = 3.0f, gap = 2.0f, max_height = 14.0f, rest_height = 4.0f;
    // Unrelated speeds, so that the bars do not visibly repeat a pattern.
    constexpr double speeds[count] = {7.3, 9.7, 8.3};
    constexpr double phases[count] = {0.0, 2.1, 4.2};

    if(animated) redraw::request_frame(redraw::slow_animation);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const float left = center.x - (bar_width * count + gap * (count - 1)) * 0.5f;
    const float bottom = center.y + max_height * 0.5f;
    for(int i = 0; i < count; ++i) {
        float height = rest_height;
        if(animated) {
            const double wave = 0.5 + 0.5 * std::sin(ImGui::GetTime() * speeds[i] + phases[i]);
            height += (max_height - rest_height) * static_cast<float>(wave);
        }
        const float x = left + (bar_width + gap) * static_cast<float>(i);
        draw->AddRectFilled(ImVec2(x, bottom - height), ImVec2(x + bar_width, bottom), color, 1.0f);
    }
}

void draw_cover(core::AppState &state, const std::string &cover_art, const char *fallback_icon, ImVec2 pos, float size,
                float rounding) {
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 end(pos.x + size, pos.y + size);

    const Image *image = state.images.get(state, cover_art, size * ImGui::GetIO().DisplayFramebufferScale.x);
    if(!image) {
        draw->AddRectFilled(pos, end, ImGui::GetColorU32(state.active_theme.card_hover_bg), rounding);
        draw_icon(state, fallback_icon, ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f), size * 0.4f,
                  ImGui::GetColorU32(state.active_theme.text_muted));
        return;
    }

    // Crops the longest side to obtain a square.
    const float width = static_cast<float>(image->width), height = static_cast<float>(image->height);
    const float side = std::min(width, height);
    const ImVec2 margin((1.0f - side / width) * 0.5f, (1.0f - side / height) * 0.5f);
    draw->AddImageRounded(image->texture, pos, end, margin, ImVec2(1.0f - margin.x, 1.0f - margin.y),
                          ImGui::GetColorU32(IM_COL32_WHITE), rounding);
}

bool draw_blurred_cover(core::AppState &state, const std::string &cover_art, ImVec2 min, ImVec2 max, float opacity) {
    const Image *image = state.images.get(state, cover_art, max.x - min.x, true);
    if(!image || max.x <= min.x || max.y <= min.y) return false;

    const float width = static_cast<float>(image->width), height = static_cast<float>(image->height);
    const float scale = std::max((max.x - min.x) / width, (max.y - min.y) / height);
    const ImVec2 margin((1.0f - (max.x - min.x) / (width * scale)) * 0.5f,
                        (1.0f - (max.y - min.y) / (height * scale)) * 0.5f);
    ImGui::GetWindowDrawList()->AddImage(image->texture, min, max, margin, ImVec2(1.0f - margin.x, 1.0f - margin.y),
                                         ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, opacity)));
    return true;
}

void draw_empty_message(const core::AppState &state, const char *icon, const char *message) {
    const ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
    const ImVec2 center(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f);
    const ImU32 color = ImGui::GetColorU32(state.active_theme.text_muted);
    draw_icon(state, icon, ImVec2(center.x, center.y - 24.0f), 48.0f, color);
    ImGui::GetWindowDrawList()->AddText(ImVec2(center.x - ImGui::CalcTextSize(message).x * 0.5f, center.y + 16.0f),
                                        color, message);
}

void draw_spinner(const core::AppState &state, ImVec2 center, float size, ImU32 color) {
    redraw::request_frame();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const int first_vertex = draw->VtxBuffer.Size;
    draw_icon(state, icons::Loader, center, size, color);

    const float angle = static_cast<float>(std::fmod(ImGui::GetTime() * 5.0, 2.0 * 3.14159265358979));
    const float c = std::cos(angle), s = std::sin(angle);
    for(int i = first_vertex; i < draw->VtxBuffer.Size; ++i) {
        ImVec2 &p = draw->VtxBuffer[i].pos;
        const float x = p.x - center.x, y = p.y - center.y;
        p = ImVec2(center.x + x * c - y * s, center.y + x * s + y * c);
    }
}

void draw_text_ellipsis(ImVec2 pos, float max_width, float size, ImU32 color, const char *text) {
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImFont *font = ImGui::GetFont();

    if(font->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x <= max_width) {
        draw->AddText(font, size, pos, color, text);
        return;
    }

    const char *ellipsis = "...";
    const float room = max_width - font->CalcTextSizeA(size, FLT_MAX, 0.0f, ellipsis).x;
    if(room <= 0.0f) return;

    const char *end = text;
    const float used = font->CalcTextSizeA(size, room, 0.0f, text, nullptr, &end).x;
    draw->AddText(font, size, pos, color, text, end);
    draw->AddText(font, size, ImVec2(pos.x + used, pos.y), color, ellipsis);
}

bool icon_button(const core::AppState &state, const char *id, const char *icon, float size, float icon_size) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(size, size), ImGuiButtonFlags_EnableNav);
    const bool hovered = ImGui::IsItemHovered();

    const ImVec4 &color = hovered ? state.active_theme.text_important : state.active_theme.text_normal;
    draw_icon(state, icon, ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f),
              ImGui::IsItemActive() ? icon_size - 1.0f : icon_size, ImGui::GetColorU32(color));
    return clicked;
}

void update_theme(core::AppState &state) {
    theme::Options options = state.theme_options;
    options.glass = state.uses_glass();
    state.active_theme = theme::make_palette(options);
    theme::apply(state.active_theme);
}

ImVec4 panel_background(const core::AppState &state) {
    return state.uses_glass() ? ImVec4(0.0f, 0.0f, 0.0f, 0.0f) : state.active_theme.sidebar_bg;
}

void draw_panel_glass(core::AppState &state) {
    if(!state.uses_glass()) return;
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 max(min.x + ImGui::GetWindowWidth(), min.y + ImGui::GetWindowHeight());
    // Opaque enough for the text to remain readable over a cover.
    state.glass.draw(ImGui::GetWindowDrawList(), min, max, state.active_theme.sidebar_bg, 0.55f, 0.8f);
}

void reveal_focused_item(core::AppState &state) {
    if(state.covered_height <= 0.0f || !ImGui::IsItemFocused() || !ImGui::GetIO().NavVisible) return;
    // Only once per item, so that the page can still be scrolled with the mouse.
    if(state.revealed_item == ImGui::GetItemID()) return;
    state.revealed_item = ImGui::GetItemID();

    const float visible_bottom = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - state.covered_height;
    const float hidden = ImGui::GetItemRectMax().y - visible_bottom;
    if(hidden > 0.0f) ImGui::SetScrollY(ImGui::GetScrollY() + hidden);
}

void select_theme(core::AppState &state, bool dark) {
    if(state.theme_options.dark == dark) return;
    state.theme_options.dark = dark;
    update_theme(state);
    core::save_settings(state, core::default_settings_path());
}

void item_tooltip(const char *text) {
    // Set explicitly, as the windows of the main page change the padding and rounding.
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::SetItemTooltip("%s", text);
    ImGui::PopStyleVar(2);
}

bool slim_slider(const core::AppState &state, const char *id, float &value, float width) {
    const float height = 16.0f; // Larger than the visible track, to make it easier to grab
    const float thickness = 4.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    width = std::max(width, 1.0f);
    ImGui::InvisibleButton(id, ImVec2(width, height));
    const bool active = ImGui::IsItemActive();
    const bool highlighted = active || ImGui::IsItemHovered();

    if(active) {
        value = (ImGui::GetIO().MousePos.x - pos.x) / width;
    }
    value = std::clamp(value, 0.0f, 1.0f);

    ImDrawList *draw = ImGui::GetWindowDrawList();
    const theme::Palette &theme = state.active_theme;
    const float center_y = pos.y + height * 0.5f;
    const float top = center_y - thickness * 0.5f, bottom = center_y + thickness * 0.5f;
    const float filled_x = pos.x + std::round(width * value); // Avoids drawing changes that are not visible

    draw->AddRectFilled(ImVec2(pos.x, top), ImVec2(pos.x + width, bottom), ImGui::GetColorU32(theme.slider_track),
                        thickness * 0.5f);
    if(filled_x > pos.x) {
        draw->AddRectFilled(ImVec2(pos.x, top), ImVec2(filled_x, bottom),
                            ImGui::GetColorU32(highlighted ? theme.accent_hover : theme.accent), thickness * 0.5f);
    }
    if(highlighted) {
        draw->AddCircleFilled(ImVec2(filled_x, center_y), 6.0f, ImGui::GetColorU32(theme.text_important));
    }

    return active;
}

}
