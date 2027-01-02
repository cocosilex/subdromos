/**
 * @file
 * @brief Shortcuts section of the settings page.
 */

#include "ui/views/settings/settings_sections.hpp"
#include "ui/views/settings/settings_widgets.hpp"
#include "ui/components/widgets.hpp"
#include "ui/shortcuts.hpp"

#include <algorithm>
#include <cfloat>
#include <iterator>
#include <string_view>

namespace subdromos::ui::views::settings {
namespace {
constexpr float shortcut_height = 46.0f; ///< Height of a shortcut.
constexpr float stacked_shortcut_height = 76.0f; ///< Height of a shortcut with its keys below the description.
constexpr float stacked_width = 440.0f; ///< Card width below which the keys are placed below the description.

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
}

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
}
