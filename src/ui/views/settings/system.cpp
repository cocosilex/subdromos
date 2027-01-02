/**
 * @file
 * @brief System section of the settings page: account and stored covers.
 */

#include "ui/views/settings/settings_sections.hpp"
#include "ui/views/settings/settings_widgets.hpp"
#include "core/storage/settings.hpp"
#include "ui/components/widgets.hpp"
#include "ui/rendering/redraw.hpp"
#include "ui/style/icons.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>

namespace subdromos::ui::views::settings {
namespace {
/**
 * @brief Draws a button at the right end of a row. Moves the cursor.
 * @param state Application state.
 * @param label Text, also used as identifier.
 * @param pos Top left corner of the row.
 * @param width Width of the row.
 * @param[out] left Left edge of the button.
 * @param danger Draws it in red, for an action that deletes data.
 * @return true when clicked.
 */
bool row_button(core::AppState &state, const char *label, ImVec2 pos, float width, float &left, bool danger = false) {
    theme::Options options = state.theme_options;
    if(danger) options.accent = danger_color;
    const theme::Palette colors = danger ? theme::make_palette(options) : state.active_theme;
    const ImVec2 size(92.0f, 38.0f);
    left = pos.x + width - row_padding - size.x;
    ImGui::SetCursorScreenPos(ImVec2(left, pos.y + (row_height - size.y) * 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Text, colors.on_accent);
    ImGui::PushStyleColor(ImGuiCol_Button, colors.accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colors.accent_hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, colors.accent_active);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(4);
    components::reveal_focused_item(state);
    return clicked;
}

/**
 * @brief Applies and saves the typed limit of the stored covers, reduced to the highest one if needed. Restores the
 * current limit if the number is negative. 0 removes the limit.
 * @param state Application state.
 */
void apply_cover_limit(core::AppState &state) {
    using core::CoverStore;
    core::CoverLimitInput &input = state.cover_limit_input;
    if(input.value < 0) {
        input = {};
        return;
    }
    const std::int64_t unit = input.gigabytes ? 1024 : 1;
    input.value = std::min(input.value, static_cast<std::int64_t>(CoverStore::max_limit_mb) / unit);
    input.edited = false;

    const std::uintmax_t bytes = static_cast<std::uintmax_t>(input.value * unit) * CoverStore::megabyte;
    if(state.cover_store.limit() == bytes) return;
    state.cover_store.set_limit(bytes);
    core::save_settings(state, core::default_settings_path());
    state.threadpool.enqueue([&state](net::SubsonicClient &) {
        state.cover_store.scan();
        redraw::wake();
    });
}

/**
 * @brief Draws a row where the space used by the stored covers can be limited, with a number and its unit.
 *
 * The limit is applied once the input is complete, as a partial number would delete covers.
 * @param state Application state.
 */
void cover_limit_row(core::AppState &state) {
    core::CoverLimitInput &input = state.cover_limit_input;
    if(input.value < 0 && !input.edited) {
        input.value = static_cast<std::int64_t>(state.cover_store.limit() / core::CoverStore::megabyte);
        input.gigabytes = input.value > 0 && input.value % 1024 == 0;
        if(input.gigabytes) input.value /= 1024;
    }

    const theme::Palette &theme = state.active_theme;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width(), height = 38.0f, value_width = 92.0f, unit_width = 88.0f, gap = 8.0f;
    const ImVec2 start(pos.x + width - row_padding - value_width - gap - unit_width,
                       pos.y + (row_height - height) * 0.5f);

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, (height - ImGui::GetFontSize()) * 0.5f));
    ImGui::SetCursorScreenPos(start);
    ImGui::SetNextItemWidth(value_width);
    if(ImGui::InputScalar("##CoverLimit", ImGuiDataType_S64, &input.value)) input.edited = true;
    const bool typing = ImGui::IsItemActive();
    components::reveal_focused_item(state);

    ImGui::PushStyleColor(ImGuiCol_Button, theme.input_bg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme.input_bg);
    ImGui::SetCursorScreenPos(ImVec2(start.x + value_width + gap, start.y));
    ImGui::SetNextItemWidth(unit_width);
    bool unit_chosen = false;
    // The list takes its padding from both variables. The selected unit is drawn below, as it needs a larger one.
    const float list_padding = 4.0f, unit_height = 32.0f, text_offset = 12.0f;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(list_padding, ImGui::GetStyle().FramePadding.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(list_padding, list_padding));
    const bool unit_open = ImGui::BeginCombo("##CoverLimitUnit", "");
    ImGui::PopStyleVar(2);
    if(unit_open) {
        // The highlight is drawn with rounded corners instead.
        for(const ImGuiCol color : {ImGuiCol_Header, ImGuiCol_HeaderHovered, ImGuiCol_HeaderActive}) {
            ImGui::PushStyleColor(color, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        }
        for(const bool gigabytes : {false, true}) {
            const bool selected = input.gigabytes == gigabytes;
            const char *label = gigabytes ? "GB" : "MB";
            const ImVec2 item = ImGui::GetCursorScreenPos();
            const ImVec2 item_size(ImGui::GetContentRegionAvail().x, unit_height);
            ImGui::PushID(label);
            const bool clicked = ImGui::Selectable("##Unit", false, ImGuiSelectableFlags_None, item_size);
            ImGui::PopID();
            const bool hovered = ImGui::IsItemHovered();
            if(hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImDrawList *draw = ImGui::GetWindowDrawList();
            if(hovered || ImGui::IsItemFocused()) {
                draw->AddRectFilled(item, ImVec2(item.x + item_size.x, item.y + item_size.y),
                                    ImGui::GetColorU32(theme.card_hover_bg), 6.0f);
            }
            draw->AddText(
                ImVec2(item.x + text_offset - list_padding, item.y + (unit_height - ImGui::GetFontSize()) * 0.5f),
                ImGui::GetColorU32(selected ? theme.accent : theme.text_normal), label);
            if(clicked) {
                // A number that was just typed is meant in the new unit. Otherwise, the limit is converted, rounded up.
                if(!selected && !input.edited) {
                    input.value = gigabytes ? (input.value + 1023) / 1024 : input.value * 1024;
                }
                input.gigabytes = gigabytes;
                unit_chosen = true;
            }
            if(selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::PopStyleColor(3);
        ImGui::EndCombo();
    }
    ImGui::GetWindowDrawList()->AddText(
        ImVec2(start.x + value_width + gap + text_offset, start.y + (height - ImGui::GetFontSize()) * 0.5f),
        ImGui::GetColorU32(theme.text_normal), input.gigabytes ? "GB" : "MB");
    if(ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    // Waits while the unit may still be changed, unless the list was closed without choosing. A click elsewhere only
    // hides the keyboard focus.
    const bool choosing_unit =
        unit_open || ImGui::IsItemActive() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible && !input.unit_open);
    input.unit_open = unit_open;
    components::reveal_focused_item(state);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();

    if(unit_chosen || (input.edited && !typing && !choosing_unit)) apply_cover_limit(state);

    draw_row_text(state, ImVec2(pos.x + row_padding, pos.y), start.x - pos.x - row_padding * 2.0f, "Space limit",
                  state.cover_store.limit() == 0 ? "No limit" : "Unused covers are deleted first, 0 for no limit");
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(width, row_height));
}

/**
 * @brief Draws the setting that stores covers on the disk, with its limit, the space used and a button to delete them.
 * @param state Application state.
 */
void render_storage(core::AppState &state) {
    render_heading(state, "Storage");
    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    draw_card(state, 3, row_height);
    if(switch_row(state, "Keep covers on disk", "Load covers faster and download them less often",
                  state.store_covers)) {
        state.store_covers = !state.store_covers;
        core::save_settings(state, core::default_settings_path());
    }

    cover_limit_row(state);

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width(), text_x = pos.x + row_padding;
    const std::uintmax_t used = state.cover_store.used_bytes();
    float button_x = 0.0f;
    ImGui::BeginDisabled(used == 0);
    if(row_button(state, "Clear", pos, width, button_x, true)) {
        state.threadpool.enqueue([&state](net::SubsonicClient &) {
            state.cover_store.clear();
            redraw::wake();
        });
    }
    ImGui::EndDisabled();

    char description[64];
    std::snprintf(description, sizeof(description), "%.1f MB used",
                  static_cast<double>(used) / static_cast<double>(core::CoverStore::megabyte));
    draw_row_text(state, ImVec2(text_x, pos.y), button_x - text_x - 14.0f, "Stored covers", description);
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(width, row_height));
}
}

void render_system(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    std::string user, server;
    {
        std::lock_guard lock(state.session_mut);
        user = state.session.user_name();
        server = state.session.server();
    }

    render_heading(state, "Account");
    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    draw_card(state, 1, row_height);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width(), radius = 19.0f;
    const ImVec2 avatar(pos.x + row_padding + radius, pos.y + row_height * 0.5f);
    ImGui::GetWindowDrawList()->AddCircleFilled(
        avatar, radius, ImGui::GetColorU32(ImVec4(theme.accent.x, theme.accent.y, theme.accent.z, 0.16f)));
    components::draw_icon(state, icons::User, avatar, 19.0f, ImGui::GetColorU32(theme.accent));

    const float text_x = avatar.x + radius + 14.0f;
    float button_x = 0.0f;
    const bool log_out = row_button(state, "Log out", pos, width, button_x);
    draw_row_text(state, ImVec2(text_x, pos.y), button_x - text_x - 14.0f, user.c_str(), server.c_str());

    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(width, row_height + 10.0f));
    ImGui::PushFont(nullptr, theme::text_small_size);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
    ImGui::TextColored(theme.text_muted, "Logging out deletes the credentials saved on this computer.");
    ImGui::PopTextWrapPos();
    ImGui::PopFont();

    ImGui::Dummy(ImVec2(0.0f, 20.0f));
    render_storage(state);

    // Delayed until this frame is drawn, as it refers to the textures that are deleted.
    if(log_out) core::push_event(state, [](core::AppState &app) { app.logout(); });
}
}
