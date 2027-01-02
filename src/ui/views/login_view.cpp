/**
 * @file
 * @brief Login page.
 */

#include "core/state.hpp"
#include "net/requests.hpp"
#include "ui/components/widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/style/theme.hpp"
#include "ui/views/views.hpp"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

namespace subdromos::ui::views {
namespace {
/**
 * @brief Draws a labelled input field.
 * @param label Visible label.
 * @param id ImGui identifier.
 * @param hint Placeholder.
 * @param[in,out] value Edited text.
 * @param flags Additional input flags.
 * @return true when Enter is pressed.
 */
bool field(const char *label, const char *id, const char *hint, std::string &value, ImGuiInputTextFlags flags = 0) {
    ImGui::PushFont(nullptr, theme::text_small_size);
    ImGui::TextUnformatted(label);
    ImGui::PopFont();

    ImGui::SetNextItemWidth(-FLT_MIN);
    const bool submitted = ImGui::InputTextWithHint(id, hint, &value, flags | ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::Dummy(ImVec2(0.0f, 2.0f));
    return submitted;
}
}

void render_login(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    const ImVec2 display = ImGui::GetIO().DisplaySize;

    // The height adapts to the content, which varies with the error message.
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(400.0f, 0.0f), ImGuiCond_Always);

    // clang-format off
    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoSavedSettings;
    // clang-format on

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 16.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(36.0f, 36.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme.card_bg);

    if(ImGui::Begin("LoginCard", nullptr, flags)) {
        const float width = ImGui::GetContentRegionAvail().x;
        const float tile = 52.0f;
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const ImVec2 tile_min(pos.x + (width - tile) * 0.5f, pos.y);
        ImGui::GetWindowDrawList()->AddImage(state.logo.texture, tile_min,
                                             ImVec2(tile_min.x + tile, tile_min.y + tile));
        ImGui::Dummy(ImVec2(width, tile + 4.0f));

        const auto centered = [&](const char *text, float size, const ImVec4 &color) {
            ImGui::PushFont(nullptr, size);
            ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(text).x) * 0.5f);
            ImGui::TextColored(color, "%s", text);
            ImGui::PopFont();
        };
        centered("subdromos", theme::text_title_size, theme.text_important);
        centered("Connect to your OpenSubsonic server", theme::text_small_size, theme.text_muted);
        ImGui::Dummy(ImVec2(0.0f, 10.0f));

        ImGui::BeginDisabled(state.is_authenticating);

        bool submit = field("Server URL", "##server", "https://music.example.com", state.creds.server_url);

        ImGui::PushFont(nullptr, theme::text_small_size);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
        ImGui::PushStyleColor(ImGuiCol_CheckMark, theme.accent);
        ImGui::Checkbox("Force HTTPS", &state.creds.force_https);
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0.0f, 2.0f));
        submit |= field("Username", "##user", "Username", state.creds.username);
        submit |= field("Password", "##pass", "Password", state.creds.password, ImGuiInputTextFlags_Password);

        if(!state.error_message.empty()) {
            const ImVec2 error_pos = ImGui::GetCursorScreenPos();
            const float line = ImGui::GetTextLineHeight();
            components::draw_icon(state, icons::Alert, ImVec2(error_pos.x + 8.0f, error_pos.y + line * 0.5f), 16.0f,
                                  ImGui::GetColorU32(theme.error));
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 24.0f);
            ImGui::PushStyleColor(ImGuiCol_Text, theme.error);
            ImGui::TextWrapped("%s", state.error_message.c_str());
            ImGui::PopStyleColor();
        }

        ImGui::Dummy(ImVec2(0.0f, 2.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, theme.on_accent);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        submit |= ImGui::Button(state.is_authenticating ? "Connecting...###connect" : "Connect###connect",
                                ImVec2(-FLT_MIN, 44.0f));
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        ImGui::EndDisabled();

        if(submit && !state.is_authenticating) {
            state.error_message.clear();
            net::login(state);
        }
    }

    ImGui::End();

    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

}
