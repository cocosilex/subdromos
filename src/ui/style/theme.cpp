/**
 * @file
 * @brief Application of a palette to the ImGui style.
 */

#include "ui/style/theme.hpp"

#include <algorithm>
#include <cmath>

namespace subdromos::ui::theme {
namespace {
/**
 * @brief Mixes two colors. The opacity of the first one is kept.
 * @param a First color.
 * @param b Second color.
 * @param amount Proportion of the second color, from 0 to 1.
 * @return The mixed color.
 */
ImVec4 mix(const ImVec4 &a, const ImVec4 &b, float amount) {
    return ImVec4(a.x + (b.x - a.x) * amount, a.y + (b.y - a.y) * amount, a.z + (b.z - a.z) * amount, a.w);
}

/**
 * @brief Returns the perceived brightness of a color, as defined by WCAG.
 * @param color Color, whose opacity is ignored.
 * @return From 0 to 1.
 */
float luminance(const ImVec4 &color) {
    const auto linear = [](float value) {
        return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * linear(color.x) + 0.7152f * linear(color.y) + 0.0722f * linear(color.z);
}

/**
 * @brief Returns the contrast between two colors, as defined by WCAG. Small text requires 4.5.
 * @param a First color.
 * @param b Second color.
 * @return From 1 to 21.
 */
float contrast(const ImVec4 &a, const ImVec4 &b) {
    const float first = luminance(a) + 0.05f, second = luminance(b) + 0.05f;
    return std::max(first, second) / std::min(first, second);
}

/**
 * @brief Gives a color the hue and saturation of the tint, without changing its brightness.
 * @param[in,out] color Color to change.
 * @param tint Color chosen by the user.
 * @param strength Saturation for a fully saturated tint, from 0 to 1.
 */
void apply_tint(ImVec4 &color, const ImVec4 &tint, float strength) {
    float hue = 0.0f, saturation = 0.0f, value = 0.0f, ignored = 0.0f;
    ImGui::ColorConvertRGBtoHSV(color.x, color.y, color.z, ignored, ignored, value);
    ImGui::ColorConvertRGBtoHSV(tint.x, tint.y, tint.z, hue, saturation, ignored);
    ImGui::ColorConvertHSVtoRGB(hue, saturation * strength, value, color.x, color.y, color.z);
}
}

Palette make_palette(const Options &options) {
    const ImVec4 black(0.0f, 0.0f, 0.0f, 1.0f), white(1.0f, 1.0f, 1.0f, 1.0f);
    Palette palette = options.dark ? DarkTheme : LightTheme;

    if(options.tint) {
        for(ImVec4 *color : {&palette.root_bg, &palette.sidebar_bg, &palette.input_bg, &palette.card_bg}) {
            // Pure white surfaces remain white.
            if(luminance(*color) < 0.999f) apply_tint(*color, *options.tint, options.dark ? 0.7f : 0.07f);
        }
        for(ImVec4 *color : {&palette.text_important, &palette.text_normal, &palette.text_muted}) {
            apply_tint(*color, *options.tint, options.dark ? 0.12f : 0.35f);
        }
    }

    if(options.accent) {
        const ImVec4 &away = options.dark ? white : black;
        ImVec4 accent = *options.accent;
        accent.w = 1.0f;
        for(int i = 0;
            i < 40 && std::min(contrast(accent, palette.card_bg), contrast(accent, palette.sidebar_bg)) < 4.5f; ++i) {
            accent = mix(accent, away, 0.06f);
        }
        palette.accent = accent;
        palette.accent_hover = mix(accent, away, 0.25f);
        palette.accent_active = mix(accent, black, 0.2f);
        const ImVec4 dark_text = mix(accent, black, 0.86f);
        palette.on_accent = contrast(white, accent) > contrast(dark_text, accent) ? white : dark_text;
    }

    if(options.glass) {
        palette.card_bg.w = 0.6f; // Shows the colored background
        palette.text_muted = mix(palette.text_muted, palette.text_normal, 0.6f); // The background may be brighter
    }
    return palette;
}

void apply(const Palette &p) {
    ImGuiStyle &style = ImGui::GetStyle();
    ImVec4 *c = style.Colors;
    const ImVec4 transparent(0.0f, 0.0f, 0.0f, 0.0f);

    c[ImGuiCol_WindowBg] = p.root_bg;
    c[ImGuiCol_ChildBg] = transparent;
    c[ImGuiCol_PopupBg] = ImVec4(p.card_bg.x, p.card_bg.y, p.card_bg.z, 1.0f);

    c[ImGuiCol_Text] = p.text_normal;
    c[ImGuiCol_TextDisabled] = p.text_muted;
    c[ImGuiCol_TextSelectedBg] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.35f);
    c[ImGuiCol_InputTextCursor] = p.text_important;

    c[ImGuiCol_FrameBg] = p.input_bg;
    c[ImGuiCol_FrameBgHovered] = p.input_bg;
    c[ImGuiCol_FrameBgActive] = p.input_bg;

    c[ImGuiCol_Button] = p.accent;
    c[ImGuiCol_ButtonHovered] = p.accent_hover;
    c[ImGuiCol_ButtonActive] = p.accent_active;

    c[ImGuiCol_Header] = p.card_hover_bg;
    c[ImGuiCol_HeaderHovered] = p.card_hover_bg;
    c[ImGuiCol_HeaderActive] = p.card_hover_bg;

    c[ImGuiCol_Border] = p.delimiter;
    c[ImGuiCol_Separator] = p.delimiter;
    c[ImGuiCol_NavCursor] = p.accent;

    c[ImGuiCol_ScrollbarBg] = transparent;
    c[ImGuiCol_ScrollbarGrab] = p.delimiter;
    c[ImGuiCol_ScrollbarGrabHovered] = p.text_muted;
    c[ImGuiCol_ScrollbarGrabActive] = p.text_muted;

    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.PopupRounding = 8.0f;
    style.FrameRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;

    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 0.0f;
    style.FrameBorderSize = 1.0f;

    style.FramePadding = ImVec2(12.0f, 10.0f);
    style.ItemSpacing = ImVec2(8.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 6.0f);
}

}
