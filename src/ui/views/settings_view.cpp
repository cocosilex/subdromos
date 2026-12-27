/**
 * @file
 * @brief Settings page.
 */

#include "core/settings.hpp"
#include "core/state.hpp"
#include "ui/components/library_widgets.hpp"
#include "ui/components/widgets.hpp"
#include "ui/icons.hpp"
#include "ui/shortcuts.hpp"
#include "ui/theme.hpp"
#include "ui/views/views.hpp"

#include "imgui.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_misc.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <mutex>
#include <string>
#include <string_view>

namespace subdromos::ui::views {
namespace {
constexpr float max_width = 720.0f; ///< Width limit, so that both ends of a row stay close enough to read.
constexpr float row_height = 64.0f; ///< Height of a setting or link.
constexpr float shortcut_height = 46.0f; ///< Height of a shortcut.
constexpr float stacked_shortcut_height = 76.0f; ///< Height of a shortcut with its keys below the description.
constexpr float stacked_width = 440.0f; ///< Card width below which the keys are placed below the description.
constexpr float row_padding = 18.0f; ///< Space between the border of a card and its content.

/** @brief Tab of the settings page. */
struct Tab {
    const char *icon; ///< Icon.
    const char *label; ///< Name of the section.
};

/** @brief Tabs, in the order of core::SettingsSection. */
constexpr Tab tabs[] = {
    {icons::Palette, "Appearance"},
    {icons::User, "Account"},
    {icons::Keyboard, "Shortcuts"},
    {icons::Info, "About"},
};

/** @brief URL of the project repository. The corresponding row is hidden while this is empty. */
constexpr const char *repository_url = "https://github.com/cocosilex/subdromos";

/** @brief A project listed on the settings page. */
struct Credit {
    const char *name; ///< Project name.
    const char *purpose; ///< What it is used for.
    const char *license; ///< License name.
    const char *url; ///< Project page.
};

/** @brief Listed projects, limited to what users see and hear: graphics, fonts and audio. */
constexpr Credit credits[] = {
    {"Dear ImGui", "User interface", "MIT", "https://github.com/ocornut/imgui"},
    {"SDL", "Window and input", "Zlib", "https://github.com/libsdl-org/SDL"},
    {"Plus Jakarta Sans", "Font", "OFL 1.1", "https://github.com/tokotype/PlusJakartaSans"},
    {"Lucide", "Icon font", "ISC", "https://github.com/lucide-icons/lucide"},
    {"miniaudio", "Audio decoding and playback", "Public domain / MIT-0", "https://github.com/mackron/miniaudio"},
};

/**
 * @brief Draws right-aligned text.
 * @param right Right edge.
 * @param y Top.
 * @param max_width Available width.
 * @param size Font size.
 * @param color Color.
 * @param text Null-terminated string.
 */
void draw_text_right(float right, float y, float max_width, float size, ImU32 color, const char *text) {
    const float width = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
    components::draw_text_ellipsis(ImVec2(right - std::min(width, max_width), y), max_width, size, color, text);
}

/**
 * @brief Returns the width of the cards.
 * @return Width in pixels.
 */
float card_width() { return std::clamp(ImGui::GetContentRegionAvail().x, 1.0f, max_width); }

/**
 * @brief Draws the heading of a group of rows.
 * @param state Application state.
 * @param text Heading.
 */
void render_heading(const core::AppState &state, const char *text) {
    ImGui::PushFont(nullptr, theme::text_small_size);
    ImGui::TextColored(state.active_theme.text_muted, "%s", text);
    ImGui::PopFont();
}

/**
 * @brief Draws the background of a card with separators. The rows are drawn over it, without spacing.
 * @param state Application state.
 * @param rows Number of rows.
 * @param height Height of a row.
 */
void draw_card(const core::AppState &state, std::size_t rows, float height) {
    const theme::Palette &theme = state.active_theme;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 end(pos.x + card_width(), pos.y + height * static_cast<float>(rows));
    draw->AddRectFilled(pos, end, ImGui::GetColorU32(theme.card_bg), 12.0f);
    draw->AddRect(pos, end, ImGui::GetColorU32(theme.delimiter), 12.0f);
    for(std::size_t i = 1; i < rows; ++i) {
        const float y = pos.y + height * static_cast<float>(i);
        draw->AddLine(ImVec2(pos.x + row_padding, y), ImVec2(end.x - row_padding, y),
                      ImGui::GetColorU32(theme.delimiter));
    }
}

/**
 * @brief Highlights a hovered row inside its card.
 * @param state Application state.
 * @param pos Top left corner of the row.
 * @param width Width of the row.
 */
void draw_row_highlight(const core::AppState &state, ImVec2 pos, float width) {
    const float inset = 4.0f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(pos.x + inset, pos.y + inset),
                                              ImVec2(pos.x + width - inset, pos.y + row_height - inset),
                                              ImGui::GetColorU32(state.active_theme.card_hover_bg), 9.0f);
}

/**
 * @brief Draws the title and description of a row.
 * @param state Application state.
 * @param pos Top left corner of the text area.
 * @param width Available width.
 * @param title First line.
 * @param description Second line.
 */
void draw_row_text(const core::AppState &state, ImVec2 pos, float width, const char *title, const char *description) {
    const theme::Palette &theme = state.active_theme;
    const float center = pos.y + row_height * 0.5f;
    width = std::max(width, 1.0f);
    components::draw_text_ellipsis(ImVec2(pos.x, center - 19.0f), width, theme::text_normal_size,
                                   ImGui::GetColorU32(theme.text_important), title);
    components::draw_text_ellipsis(ImVec2(pos.x, center + 4.0f), width, theme::text_small_size,
                                   ImGui::GetColorU32(theme.text_muted), description);
}

/**
 * @brief Draws the tabs, with a highlight that slides to the selected one. The labels are replaced by tooltips
 * if there is not enough room.
 * @param state Application state.
 */
void render_tabs(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    constexpr std::size_t count = std::size(tabs);
    const float height = 40.0f, inset = 4.0f, icon_width = 48.0f;
    ImFont *font = ImGui::GetFont();
    ImDrawList *draw = ImGui::GetWindowDrawList();

    float widths[count], total = inset * 2.0f;
    for(std::size_t i = 0; i < count; ++i) {
        widths[i] = icon_width + font->CalcTextSizeA(theme::text_normal_size, FLT_MAX, 0.0f, tabs[i].label).x + 10.0f;
        total += widths[i];
    }
    const bool labels = total <= ImGui::GetContentRegionAvail().x;
    if(!labels) {
        std::fill(std::begin(widths), std::end(widths), icon_width);
        total = inset * 2.0f + icon_width * static_cast<float>(count);
    }

    const ImVec2 start = ImGui::GetCursorScreenPos();
    draw->AddRectFilled(start, ImVec2(start.x + total, start.y + height + inset * 2.0f),
                        ImGui::GetColorU32(theme.card_bg), 12.0f);

    // The highlight moves between the edges of the two nearest tabs.
    const float target = static_cast<float>(state.settings_section);
    if(ImGui::IsWindowAppearing()) {
        state.settings_tab = {target, 0.0f};
    } else {
        state.settings_tab.update(target, 22.0f, std::min(ImGui::GetIO().DeltaTime, 0.05f), 0.002f);
    }
    const float position = std::clamp(state.settings_tab.value, 0.0f, static_cast<float>(count - 1));
    const std::size_t first = static_cast<std::size_t>(position), second = std::min(first + 1, count - 1);
    const float progress = position - static_cast<float>(first);
    float left = start.x + inset;
    for(std::size_t i = 0; i < first; ++i) left += widths[i];
    left += widths[first] * progress;
    const float width = widths[first] + (widths[second] - widths[first]) * progress;
    draw->AddRectFilled(ImVec2(left, start.y + inset), ImVec2(left + width, start.y + inset + height),
                        ImGui::GetColorU32(ImVec4(theme.accent.x, theme.accent.y, theme.accent.z, 0.16f)), 9.0f);

    float x = start.x + inset;
    for(std::size_t i = 0; i < count; ++i) {
        const core::SettingsSection section = static_cast<core::SettingsSection>(i);
        const ImVec2 pos(x, start.y + inset);
        x += widths[i];

        ImGui::SetCursorScreenPos(pos);
        if(ImGui::InvisibleButton(tabs[i].label, ImVec2(widths[i], height), ImGuiButtonFlags_EnableNav) &&
           state.settings_section != section) {
            state.settings_section = section;
            ImGui::SetScrollY(0.0f);
        }
        const bool selected = state.settings_section == section, hovered = ImGui::IsItemHovered();
        if(hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if(!labels) components::item_tooltip(tabs[i].label);

        const ImVec4 &text = selected || hovered ? theme.text_important : theme.text_normal;
        components::draw_icon(state, tabs[i].icon, ImVec2(pos.x + icon_width * 0.5f, pos.y + height * 0.5f), 18.0f,
                              ImGui::GetColorU32(selected ? theme.accent : text));
        if(labels) {
            draw->AddText(font, theme::text_normal_size,
                          ImVec2(pos.x + icon_width - 8.0f, pos.y + (height - theme::text_normal_size) * 0.5f),
                          ImGui::GetColorU32(text), tabs[i].label);
        }
    }
    ImGui::SetCursorScreenPos(start);
    ImGui::Dummy(ImVec2(total, height + inset * 2.0f));
}

/**
 * @brief Draws a row that turns a setting on or off. The entire row can be clicked.
 * @param state Application state.
 * @param title Name of the setting, also used as identifier.
 * @param description Effect of the setting.
 * @param enabled Current value.
 * @return true when clicked.
 */
bool switch_row(const core::AppState &state, const char *title, const char *description, bool enabled) {
    const theme::Palette &theme = state.active_theme;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width();
    const bool clicked = ImGui::InvisibleButton(title, ImVec2(width, row_height), ImGuiButtonFlags_EnableNav);
    if(ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        draw_row_highlight(state, pos, width);
    }

    const float target = enabled ? 1.0f : 0.0f;
    float &value = *ImGui::GetStateStorage()->GetFloatRef(ImGui::GetItemID(), target);
    value += (target - value) * (1.0f - std::exp(-18.0f * ImGui::GetIO().DeltaTime));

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

/**
 * @brief Draws the theme and layout settings.
 * @param state Application state.
 */
void render_appearance(core::AppState &state) {
    draw_card(state, 2, row_height);
    if(switch_row(state, "Dark theme", "Use light text on a dark background", state.dark_theme)) {
        components::select_theme(state, !state.dark_theme);
    }
    if(switch_row(state, "Compact sidebar", "Only show the icons, as when clicking the logo",
                  state.sidebar_collapsed)) {
        state.sidebar_collapsed = !state.sidebar_collapsed;
        core::save_settings(state, core::default_settings_path());
    }
}

/**
 * @brief Draws the connected user and server, with the log out button.
 * @param state Application state.
 */
void render_account(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    std::string user, server;
    {
        std::lock_guard lock(state.session_mut);
        user = state.session.user_name();
        server = state.session.server();
    }

    draw_card(state, 1, row_height);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width(), radius = 19.0f;
    const ImVec2 avatar(pos.x + row_padding + radius, pos.y + row_height * 0.5f);
    ImGui::GetWindowDrawList()->AddCircleFilled(
        avatar, radius, ImGui::GetColorU32(ImVec4(theme.accent.x, theme.accent.y, theme.accent.z, 0.16f)));
    components::draw_icon(state, icons::User, avatar, 19.0f, ImGui::GetColorU32(theme.accent));

    const ImVec2 button(92.0f, 38.0f);
    const float button_x = pos.x + width - row_padding - button.x, text_x = avatar.x + radius + 14.0f;
    draw_row_text(state, ImVec2(text_x, pos.y), button_x - text_x - 14.0f, user.c_str(), server.c_str());

    ImGui::SetCursorScreenPos(ImVec2(button_x, pos.y + (row_height - button.y) * 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Text, theme.on_accent);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    const bool log_out = ImGui::Button("Log out", button);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(width, row_height + 10.0f));
    ImGui::PushFont(nullptr, theme::text_small_size);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
    ImGui::TextColored(theme.text_muted, "Logging out deletes the credentials saved on this computer.");
    ImGui::PopTextWrapPos();
    ImGui::PopFont();

    if(log_out) state.logout();
}

/**
 * @brief Draws the keys of a shortcut as keycaps, or only measures them.
 * @param state Application state.
 * @param keys Keys, in the format of ShortcutHelp::keys.
 * @param pos Left end, vertically centered.
 * @param visible Whether to draw.
 * @return Total width.
 */
float draw_keys(const core::AppState &state, std::string_view keys, ImVec2 pos, bool visible) {
    const theme::Palette &theme = state.active_theme;
    const float size = theme::text_small_size, height = 26.0f, padding = 9.0f, gap = 6.0f;
    ImFont *font = ImGui::GetFont();
    ImDrawList *draw = ImGui::GetWindowDrawList();

    float x = pos.x;
    while(!keys.empty()) {
        const std::string_view word = keys.substr(0, keys.find(' '));
        keys.remove_prefix(std::min(word.size() + 1, keys.size()));
        const char *begin = word.data(), *end = begin + word.size();
        const bool key = word != "+" && word != "/";
        const float margin = key ? padding : 0.0f;
        const float text_width = font->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, end).x;
        const float width = std::max(text_width + margin * 2.0f, key ? height : 0.0f);

        if(visible) {
            if(key) {
                const ImVec2 corner(x, pos.y - height * 0.5f), opposite(x + width, pos.y + height * 0.5f);
                draw->AddRectFilled(corner, opposite, ImGui::GetColorU32(theme.card_hover_bg), 6.0f);
                draw->AddRect(corner, opposite, ImGui::GetColorU32(theme.slider_track), 6.0f);
            }
            draw->AddText(font, size, ImVec2(x + (width - text_width) * 0.5f, pos.y - size * 0.5f),
                          ImGui::GetColorU32(key ? theme.text_important : theme.text_muted), begin, end);
        }
        x += width + (keys.empty() ? 0.0f : gap);
    }
    return x - pos.x;
}

/**
 * @brief Draws the keyboard shortcuts, with one card per group.
 * @param state Application state.
 */
void render_shortcuts(const core::AppState &state) {
    const std::size_t count = std::size(shortcut_help);
    const bool stacked = card_width() < stacked_width;
    const float height = stacked ? stacked_shortcut_height : shortcut_height;
    for(std::size_t first = 0; first < count;) {
        const std::string_view group = shortcut_help[first].group;
        std::size_t last = first;
        while(last < count && group == shortcut_help[last].group) ++last;

        if(first > 0) ImGui::Dummy(ImVec2(0.0f, 20.0f));
        render_heading(state, shortcut_help[first].group);
        ImGui::Dummy(ImVec2(0.0f, 8.0f));
        draw_card(state, last - first, height);
        for(; first < last; ++first) {
            const ShortcutHelp &shortcut = shortcut_help[first];
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const float width = card_width(), left = pos.x + row_padding, right = pos.x + width - row_padding;
            const float text_y = pos.y + (stacked ? 23.0f : height * 0.5f);
            const float keys_y = stacked ? pos.y + 52.0f : text_y;
            const float keys_x = stacked ? left : right - draw_keys(state, shortcut.keys, pos, false);
            const float text_end = stacked ? right : keys_x - row_padding;

            draw_keys(state, shortcut.keys, ImVec2(keys_x, keys_y), true);
            components::draw_text_ellipsis(ImVec2(left, text_y - theme::text_normal_size * 0.5f),
                                           std::max(text_end - left, 1.0f), theme::text_normal_size,
                                           ImGui::GetColorU32(state.active_theme.text_normal), shortcut.action);
            ImGui::Dummy(ImVec2(width, height));
        }
    }
}

/**
 * @brief Draws a row that opens a project page in the browser when clicked.
 * @param state Application state.
 * @param credit Project.
 */
void render_link(const core::AppState &state, const Credit &credit) {
    const theme::Palette &theme = state.active_theme;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = card_width();

    if(ImGui::InvisibleButton(credit.name, ImVec2(width, row_height), ImGuiButtonFlags_EnableNav) &&
       !SDL_OpenURL(credit.url)) {
        std::cerr << "[DEBUG] SDL_OpenURL failed: " << SDL_GetError() << "\n";
    }
    const bool hovered = ImGui::IsItemHovered();
    if(hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        draw_row_highlight(state, pos, width);
    }

    const float column = std::max((width - row_padding * 3.0f) * 0.5f, 1.0f);
    const float right = pos.x + width - row_padding, center = pos.y + row_height * 0.5f;
    const std::string url = credit.url;
    const std::string address = url.substr(url.find("://") + 3);
    draw_row_text(state, ImVec2(pos.x + row_padding, pos.y), column, credit.name, credit.purpose);
    draw_text_right(right, center - 17.0f, column, theme::text_small_size,
                    ImGui::GetColorU32(hovered ? theme.accent_hover : theme.accent), address.c_str());
    draw_text_right(right, center + 4.0f, column, theme::text_small_size, ImGui::GetColorU32(theme.text_muted),
                    credit.license);
}

/**
 * @brief Draws the project links and credits.
 * @param state Application state.
 */
void render_about(const core::AppState &state) {
    const bool has_repository = *repository_url != '\0';
    if(has_repository) {
        draw_card(state, 1, row_height);
        render_link(state, {"subdromos", "OpenSubsonic music client", "GPL-3", repository_url});
        ImGui::Dummy(ImVec2(0.0f, 20.0f));
    }
    render_heading(state, "Built with");
    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    draw_card(state, std::size(credits), row_height);
    for(const Credit &credit : credits) {
        render_link(state, credit);
    }
}
}

void render_settings(core::AppState &state) {
    components::page_title(state, "Settings");
    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f)); // The rows of a card touch each other
    render_tabs(state);
    ImGui::Dummy(ImVec2(0.0f, 24.0f));
    switch(state.settings_section) {
        case core::SettingsSection::Appearance: render_appearance(state); break;
        case core::SettingsSection::Account: render_account(state); break;
        case core::SettingsSection::Shortcuts: render_shortcuts(state); break;
        case core::SettingsSection::About: render_about(state); break;
    }
    ImGui::PopStyleVar();
}

}
