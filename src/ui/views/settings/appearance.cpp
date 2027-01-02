/**
 * @file
 * @brief Appearance section of the settings page.
 */

#include "ui/views/settings/settings_sections.hpp"
#include "ui/views/settings/settings_widgets.hpp"
#include "core/storage/settings.hpp"
#include "ui/components/widgets.hpp"

#include <cmath>
#include <optional>
#include <span>

namespace subdromos::ui::views::settings {
namespace {
constexpr float stacked_color_width = 600.0f; ///< Card width below which the choices are placed below the description.
constexpr float stacked_color_height = 104.0f; ///< Height of a color setting with its choices below the description.

/** @brief A suggested color. */
struct Preset {
    const char *name; ///< Name shown in the tooltip.
    ImVec4 color; ///< Color.
};

/** @brief Suggested accent colors, in addition to the original one. */
constexpr Preset accents[] = {
    {"Blue", theme::color_from_hex(0x3b82f6)},   {"Violet", theme::color_from_hex(0x8b5cf6)},
    {"Pink", theme::color_from_hex(0xec4899)},   {"Red", danger_color},
    {"Orange", theme::color_from_hex(0xf97316)}, {"Yellow", theme::color_from_hex(0xeab308)},
    {"Green", theme::color_from_hex(0x22c55e)},
};

/** @brief Suggested background tints, in addition to the original one. */
constexpr Preset tints[] = {
    {"Gray", theme::color_from_hex(0x6b6b6b)},   {"Blue", theme::color_from_hex(0x2f5fb3)},
    {"Violet", theme::color_from_hex(0x6a4bb0)}, {"Pink", theme::color_from_hex(0xa8447a)},
    {"Red", theme::color_from_hex(0xa34545)},    {"Brown", theme::color_from_hex(0x96673a)},
    {"Green", theme::color_from_hex(0x3c8a55)},
};

/**
 * @brief Draws a round button showing a color.
 * @param state Application state.
 * @param name Tooltip, also used as identifier.
 * @param pos Top left corner on screen.
 * @param color Color, or nullptr for a color wheel.
 * @param selected Whether to surround it with a ring.
 * @return true when clicked.
 */
bool swatch(core::AppState &state, const char *name, ImVec2 pos, const ImVec4 *color, bool selected) {
    const float size = 30.0f, radius = 10.0f;
    ImGui::SetCursorScreenPos(pos);
    const bool clicked = ImGui::InvisibleButton(name, ImVec2(size, size), ImGuiButtonFlags_EnableNav);
    components::reveal_focused_item(state);
    const bool hovered = ImGui::IsItemHovered();
    if(hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    components::item_tooltip(name);

    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 center(pos.x + size * 0.5f, pos.y + size * 0.5f);
    if(color) {
        draw->AddCircleFilled(center, radius, ImGui::GetColorU32(*color));
    } else {
        const int parts = 24;
        for(int i = 0; i < parts; ++i) {
            const float step = 2.0f * 3.14159265f / static_cast<float>(parts), angle = step * static_cast<float>(i);
            draw->PathLineTo(center);
            draw->PathArcTo(center, radius, angle, angle + step * 1.2f, 2); // Overlaps the next one to hide the seam
            draw->PathFillConvex(ImColor::HSV(static_cast<float>(i) / static_cast<float>(parts), 0.75f, 0.95f));
        }
    }
    if(selected || hovered) {
        const theme::Palette &theme = state.active_theme;
        draw->AddCircle(center, radius + 3.5f, ImGui::GetColorU32(selected ? theme.text_important : theme.text_muted),
                        0, 2.0f);
    }
    return clicked;
}

/**
 * @brief Draws a row where a color can be chosen among suggestions or freely. Changes are applied and saved.
 * @param state Application state.
 * @param title Name of the setting, also used as identifier.
 * @param description Effect of the setting.
 * @param original Color used if none is chosen.
 * @param presets Suggestions.
 * @param[in,out] choice Chosen color, not set for the original one.
 */
void color_row(core::AppState &state, const char *title, const char *description, const ImVec4 &original,
               std::span<const Preset> presets, std::optional<ImVec4> &choice) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width(), step = 32.0f;
    const bool stacked = width < stacked_color_width;
    const float height = stacked ? stacked_color_height : row_height;
    const float choices_width = step * static_cast<float>(presets.size() + 2);
    const float left = pos.x + row_padding, right = pos.x + width - row_padding;
    ImVec2 next(stacked ? left - 5.0f : right - choices_width + 7.0f, pos.y + (stacked ? 62.0f : 17.0f));
    draw_row_text(state, ImVec2(left, pos.y), (stacked ? right : next.x - row_padding) - left, title, description);

    ImGui::PushID(title);
    bool changed = false, custom = choice.has_value();
    if(swatch(state, "Original", next, &original, !choice)) {
        choice.reset();
        changed = true;
    }
    for(const Preset &preset : presets) {
        next.x += step;
        const auto same = [](float a, float b) { return std::abs(a - b) < 0.002f; };
        const bool selected = choice && same(choice->x, preset.color.x) && same(choice->y, preset.color.y) &&
                              same(choice->z, preset.color.z);
        if(selected) custom = false;
        if(swatch(state, preset.name, next, &preset.color, selected)) {
            choice = preset.color;
            changed = true;
        }
    }
    next.x += step;
    if(swatch(state, "Other color", next, nullptr, custom)) ImGui::OpenPopup("##Picker");

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 14.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 8.0f));
    ImGui::SetNextWindowPos(ImVec2(next.x + step, next.y + step + 4.0f), ImGuiCond_Appearing, ImVec2(1.0f, 0.0f));
    if(ImGui::BeginPopup("##Picker")) {
        const ImVec4 current = choice.value_or(original);
        float color[3] = {current.x, current.y, current.z};
        ImGui::SetNextItemWidth(220.0f);
        if(ImGui::ColorPicker3("##Color", color,
                               ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoSmallPreview |
                                   ImGuiColorEditFlags_DisplayHex)) {
            choice = ImVec4(color[0], color[1], color[2], 1.0f);
            components::update_theme(state);
        }
        // Saved at the end of a drag, not on every frame.
        if(ImGui::IsItemDeactivatedAfterEdit()) changed = true;
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    ImGui::PopID();

    if(changed) {
        components::update_theme(state);
        core::save_settings(state, core::default_settings_path());
    }
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(width, height));
}
}

void render_appearance(core::AppState &state) {
    theme::Options &options = state.theme_options;
    const theme::Palette original = theme::make_palette({.dark = options.dark});
    const float color_height = card_width() < stacked_color_width ? stacked_color_height : row_height;

    render_heading(state, "Colors");
    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    draw_card(state, {row_height, color_height, color_height});
    if(switch_row(state, "Dark theme", "Use light text on a dark background", options.dark)) {
        components::select_theme(state, !options.dark);
    }
    color_row(state, "Accent color", "Buttons, sliders and selection", original.accent, accents, options.accent);
    color_row(state, "Background tint", "Hue of the backgrounds", theme::color_from_hex(0x3f6272), tints, options.tint);

    ImGui::Dummy(ImVec2(0.0f, 20.0f));
    render_heading(state, "Interface");
    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    draw_card(state, 3, row_height);
    ImGui::BeginDisabled(!state.glass.available());
    if(switch_row(state, "Liquid glass",
                  state.glass.available() ? "Translucent bars that blur what is behind them"
                                          : "Not supported by the graphics driver",
                  state.uses_glass())) {
        options.glass = !options.glass;
        components::update_theme(state);
        core::save_settings(state, core::default_settings_path());
    }
    ImGui::EndDisabled();
    if(switch_row(state, "Compact sidebar", "Only show the icons, as when clicking the logo",
                  state.sidebar_collapsed)) {
        state.sidebar_collapsed = !state.sidebar_collapsed;
        core::save_settings(state, core::default_settings_path());
    }
    if(switch_row(state, "Back and forward buttons", "Show them at the top of each page", state.history_buttons)) {
        state.history_buttons = !state.history_buttons;
        core::save_settings(state, core::default_settings_path());
    }
}
}
