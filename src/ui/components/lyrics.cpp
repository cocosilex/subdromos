/**
 * @file
 * @brief Lyrics panel.
 */

#include "imgui.h"
#include "core/library/library.hpp"
#include "ui/components/components.hpp"
#include "ui/components/widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/rendering/redraw.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>

namespace subdromos::ui::components {
namespace {
constexpr std::size_t no_line = static_cast<std::size_t>(-1); ///< No line is being sung.
constexpr float line_size = 17.0f; ///< Font size of the lines.
constexpr float current_size = 26.0f; ///< Font size of the line being sung.
constexpr float line_gap = 14.0f; ///< Space between lines.
constexpr float anchor = 0.38f; ///< Height at which the line being sung is kept, relative to the panel.
constexpr float edge_fade = 60.0f; ///< Distance from the edges over which lines fade out.
constexpr float lead_time = 0.15f; ///< Seconds by which a line is highlighted early, to compensate for the animation.
constexpr double resume_delay = 3.0; ///< Seconds without scrolling before following playback again.

/**
 * @brief Finds the line being sung.
 * @param lyrics Lyrics, with lines sorted by start time if synchronized.
 * @param position Playback position in seconds.
 * @return Index of the line, or no_line before the first one and for lyrics without timing.
 */
std::size_t current_line(const core::Lyrics &lyrics, float position) {
    if(!lyrics.synced) return no_line;
    const auto next = std::upper_bound(lyrics.lines.begin(), lyrics.lines.end(), position,
                                       [](float time, const core::LyricsLine &line) { return time < line.start; });
    if(next == lyrics.lines.begin()) return no_line;
    return static_cast<std::size_t>(std::distance(lyrics.lines.begin(), next)) - 1;
}

/**
 * @brief Scales and moves what was just drawn. ImGui draws text at whole pixels, which makes slow
 * movements jerky. Moving the vertices has no such limit.
 * @param first_vertex Size of the vertex buffer before drawing.
 * @param from Reference point in the drawing.
 * @param to New position of the reference point.
 * @param scale Scale around the reference point.
 */
void transform_vertices(int first_vertex, ImVec2 from, ImVec2 to, float scale) {
    ImDrawList *draw = ImGui::GetWindowDrawList();
    for(int i = first_vertex; i < draw->VtxBuffer.Size; ++i) {
        ImVec2 &p = draw->VtxBuffer[i].pos;
        p = ImVec2(to.x + (p.x - from.x) * scale, to.y + (p.y - from.y) * scale);
    }
}

/**
 * @brief Draws wrapped text, blurred by superimposing faint copies around its position.
 * @param font Font.
 * @param pos Top left corner, not rounded to whole pixels.
 * @param size Font size, from line_size to current_size.
 * @param color Color, including the opacity of the result.
 * @param text Text.
 * @param full_width Width of the lines at current_size.
 * @param blur Standard deviation in pixels. The text is sharp below 0.3.
 */
void draw_soft_text(ImFont *font, ImVec2 pos, float size, ImVec4 color, const std::string &text, float full_width,
                    float blur) {
    ImDrawList *draw = ImGui::GetWindowDrawList();
    // Intermediate sizes are scaled from the largest one, as glyphs only exist at whole sizes.
    const float font_size = size <= line_size ? line_size : current_size;
    const float wrap_width = full_width * font_size / current_size;
    const ImVec2 base(std::floor(pos.x), std::floor(pos.y));
    const int first_vertex = draw->VtxBuffer.Size;

    const auto copy = [&](float x, float y, float opacity) {
        const ImU32 shade = ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, opacity));
        const int first = draw->VtxBuffer.Size;
        draw->AddText(font, font_size, base, shade, text.c_str(), nullptr, wrap_width);
        // Moved afterwards, as ImGui rounds the position of the text.
        transform_vertices(first, ImVec2(0.0f, 0.0f), ImVec2(x, y), 1.0f);
    };
    if(blur < 0.3f) {
        copy(0.0f, 0.0f, color.w);
    } else {
        // Between two pixels, the texture filter averages them. A copy placed there has the effect of two copies, at 1
        // and 2 pixels from the center, so that 9 copies are enough instead of 25.
        const float near = std::exp(-1.0f / (2.0f * blur * blur)), far = std::exp(-4.0f / (2.0f * blur * blur));
        const float offset = (near + 2.0f * far) / (near + far);
        const float total = 1.0f + 2.0f * (near + far);
        const float offsets[] = {-offset, 0.0f, offset};
        const float weights[] = {(near + far) / total, 1.0f / total, (near + far) / total};
        for(int y = 0; y < 3; ++y) {
            for(int x = 0; x < 3; ++x) {
                // Chosen so that all copies together have the requested opacity.
                const float opacity = 1.0f - std::pow(1.0f - std::min(color.w, 0.99f), weights[x] * weights[y]);
                if(opacity > 0.004f) copy(offsets[x], offsets[y], opacity);
            }
        }
    }
    transform_vertices(first_vertex, base, pos, size / font_size);
}

/**
 * @brief Draws three music notes, shown while nothing is sung. They do not move: a soft light passes from one to
 * the next. It stops while playback is paused.
 * @param state Application state.
 * @param pos Left end, vertically centered.
 * @param visibility From 0 to 1.
 */
void draw_notes(const core::AppState &state, ImVec2 pos, float visibility) {
    if(visibility <= 0.0f) return;
    const bool playing = state.music_player.state() == audio::State::Playing;
    const double period = 2.4; // In seconds
    const ImVec4 &color = state.active_theme.text_important;

    for(int i = 0; i < 3; ++i) {
        float light = 0.3f;
        if(playing) {
            redraw::request_frame(redraw::slow_animation);
            const double turns = ImGui::GetTime() / period - i * 0.18;
            light = 0.5f + 0.5f * static_cast<float>(std::sin(turns * 2.0 * 3.14159265358979));
        }
        const ImVec2 center(pos.x + 10.0f + static_cast<float>(i) * 26.0f, pos.y);
        const ImVec2 base(std::floor(center.x), std::floor(center.y));
        const int first_vertex = ImGui::GetWindowDrawList()->VtxBuffer.Size;
        draw_icon(state, icons::Music, base, 20.0f,
                  ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, visibility * (0.3f + 0.7f * light))));
        transform_vertices(first_vertex, base, center, 1.0f); // Follows the scrolling smoothly
    }
}

/**
 * @brief Tells whether the window was scrolled with the mouse or the keyboard since the last frame.
 * @param view Animation state.
 * @return true if its position differs from the one requested by follow_playback().
 */
bool scrolled_by_user(const LyricsView &view) {
    const float requested = std::clamp(view.scroll.value, 0.0f, ImGui::GetScrollMaxY());
    return std::abs(ImGui::GetScrollY() - requested) > (view.following ? 2.0f : 0.5f);
}

/**
 * @brief Keeps the line being sung at the anchor, unless the user has scrolled recently.
 * @param view Animation state.
 * @param target Desired scroll position.
 * @param seconds Time since the last frame.
 */
void follow_playback(LyricsView &view, float target, float seconds) {
    const double now = ImGui::GetTime();
    const bool paused = now < view.resume_time;

    // Scrolling again extends the delay.
    if((view.following || paused) && scrolled_by_user(view)) view.resume_time = now + resume_delay;
    if(now < view.resume_time) {
        redraw::request_frame(view.resume_time - now);
        view.following = false;
        view.scroll = {ImGui::GetScrollY(), 0.0f};
        return;
    }

    const bool first_frame = ImGui::IsWindowAppearing() || !view.started;
    if(first_frame) {
        view.scroll = {target, 0.0f};
    } else {
        view.scroll.update(target, 7.5f, seconds, 0.1f);
    }
    view.following = !first_frame; // The limit is unknown in the first frame
    ImGui::SetScrollY(view.scroll.value);
}

/**
 * @brief Draws the lines. If synchronized, the one being sung is larger and the others are blurred.
 * @param state Application state.
 * @param lyrics Lyrics to display.
 */
void render_lines(core::AppState &state, const core::Lyrics &lyrics) {
    LyricsView &view = state.lyrics_view;
    const float position = state.music_player.position() + lead_time;
    const std::size_t current = current_line(lyrics, position);
    const std::size_t next = current == no_line ? 0 : current + 1;
    if(lyrics.synced && next < lyrics.lines.size() && state.music_player.state() == audio::State::Playing) {
        redraw::request_frame(lyrics.lines[next].start - position);
    }
    const bool appearing = ImGui::IsWindowAppearing() || !view.started;
    const float seconds = animation_seconds();

    // The other lines become readable while the user looks for one.
    const bool browsing = ImGui::IsWindowHovered() || ImGui::GetTime() < view.resume_time;
    view.focus = approach(view.focus, browsing ? 0.0f : 1.0f, 8.0f);

    const float top = ImGui::GetWindowPos().y, visible = ImGui::GetWindowHeight();
    const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
    if(view.layout_width != width || view.lines.size() != lyrics.lines.size()) {
        view.lines.resize(lyrics.lines.size());
        view.layout_width = width;
        for(std::size_t i = 0; i < lyrics.lines.size(); ++i) {
            const char *text = lyrics.lines[i].text.c_str();
            view.lines[i].height =
                std::max(state.fonts.bold->CalcTextSizeA(current_size, FLT_MAX, width, text).y, current_size);
        }
    }
    ImVec2 origin = ImGui::GetCursorScreenPos();
    // ImGui scrolls by whole pixels. The remaining fraction is added here.
    if(view.following && !scrolled_by_user(view)) {
        origin.y += ImGui::GetScrollY() - std::clamp(view.scroll.value, 0.0f, ImGui::GetScrollMaxY());
    }

    // Leaves room for the first and last lines to reach the anchor.
    const float margin = lyrics.synced ? visible * anchor : 8.0f;
    float y = margin;
    float final_y = margin, target = 0.0f; // Layout at the end of the animations, so that the target does not move
    const float sung = current == no_line ? -1.0f : static_cast<float>(current);

    // The introduction has its own row, unless the lyrics already begin with an empty line.
    if(lyrics.synced && !lyrics.lines.front().text.empty() && lyrics.lines.front().start > lead_time) {
        const float visibility = current == no_line ? 1.0f : 0.0f;
        if(appearing) {
            view.intro = {visibility, 0.0f};
        } else {
            view.intro.update(visibility, 9.0f, seconds, 0.002f);
        }
        const float center = y + current_size * 0.5f;
        draw_notes(state, ImVec2(origin.x, origin.y + center), view.intro.value);
        if(current == no_line) target = std::round(center - visible * anchor);
        y += current_size + line_gap;
        final_y = y;
    }

    for(std::size_t i = 0; i < lyrics.lines.size(); ++i) {
        const std::string &text = lyrics.lines[i].text;
        LyricsView::Line &line = view.lines[i];
        const float distance = lyrics.synced ? std::min(std::abs(static_cast<float>(i) - sung), 5.0f) : 0.0f;
        const float emphasis = i == current ? 1.0f : 0.0f;
        if(appearing) {
            line.emphasis = {emphasis, 0.0f};
            line.distance = {distance, 0.0f};
        } else {
            line.emphasis.update(emphasis, 9.0f, seconds, 0.004f);
            line.distance.update(distance, 7.5f, seconds, 0.02f);
        }

        // The wrapping width is proportional to the font size, so that words do not jump to another row.
        const float size = line_size + (current_size - line_size) * line.emphasis.value;
        const float full_height = line.height;
        const float height = full_height * size / current_size;
        const float final_height = i == current ? full_height : full_height * line_size / current_size;
        if(i == current) target = std::round(final_y + final_height * 0.5f - visible * anchor);
        final_y += final_height + line_gap;

        const float screen_y = origin.y + y;
        y += height + line_gap;
        if(screen_y + height < top || screen_y > top + visible) continue;

        const float center = screen_y + height * 0.5f - top;
        const float edge = std::clamp(std::min(center, visible - center) / edge_fade, 0.0f, 1.0f);
        if(text.empty()) {
            draw_notes(state, ImVec2(origin.x, screen_y + height * 0.5f), line.emphasis.value * edge);
            continue;
        }

        const float faded = std::max(0.75f - 0.13f * line.distance.value, 0.2f); // Opacity while following playback
        const float rest = lyrics.synced ? 0.75f + (faded - 0.75f) * view.focus : 0.9f;
        ImVec4 color = state.active_theme.text_important;
        color.w = (rest + (1.0f - rest) * line.emphasis.value) * edge;
        const float blur = std::min(line.distance.value * 0.35f, 1.3f) * (1.0f - line.emphasis.value) * view.focus;
        draw_soft_text(state.fonts.bold, ImVec2(origin.x, screen_y), size, color, text, width, blur);
    }

    // The final height is used, as the scrolling range must not change during animations.
    ImGui::Dummy(ImVec2(width, final_y + (lyrics.synced ? visible * (1.0f - anchor) : margin)));
    if(lyrics.synced) follow_playback(view, target, seconds);
    view.started = true;
}

/**
 * @brief Draws the lyrics of the current track, or the reason why there are none.
 * @param state Application state.
 */
void render_content(core::AppState &state) {
    const theme::Palette &theme = state.active_theme;
    const std::optional<audio::Track> track = state.music_player.current_track();
    if(!track) {
        draw_empty_message(state, icons::Microphone, "Nothing playing");
        return;
    }

    core::update_lyrics(state, track->id);
    core::Lyrics &lyrics = state.library.lyrics;

    if(lyrics.loading) {
        const ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
        draw_spinner(state, ImVec2(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f), 32.0f,
                     ImGui::GetColorU32(theme.text_muted));
    } else if(!lyrics.error.empty()) {
        ImGui::Dummy(ImVec2(0.0f, 20.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, theme.error);
        ImGui::TextWrapped("Could not load the lyrics: %s", lyrics.error.c_str());
        ImGui::PopStyleColor();

        ImGui::PushStyleColor(ImGuiCol_Text, theme.on_accent);
        if(ImGui::Button("Retry")) lyrics = {}; // Requested again on the next frame
        ImGui::PopStyleColor();
    } else if(lyrics.lines.empty()) {
        draw_empty_message(state, icons::Microphone, "No lyrics for this song");
    } else {
        render_lines(state, lyrics);
    }
}
}

void render_lyrics(core::AppState &state, float width, float height) {
    const theme::Palette &theme = state.active_theme;
    const std::optional<audio::Track> track = state.music_player.current_track();
    LyricsView &view = state.lyrics_view;
    const std::string song_id = track ? track->id : "";
    const bool song_changed = view.song_id != song_id;
    if(song_changed) view = LyricsView{.song_id = song_id};

    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme.sidebar_bg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 16.0f));
    ImGui::BeginChild("##Lyrics", ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(); // The list is transparent, to show the background

    // The cover is mostly hidden by the panel color, which keeps the text readable in both themes.
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 max(min.x + ImGui::GetWindowWidth(), min.y + ImGui::GetWindowHeight());
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const bool ready = track && draw_blurred_cover(state, track->cover_art, min, max, view.background);
    view.background = approach(view.background, ready ? 1.0f : 0.0f, 4.0f);
    const auto shade = [&](float opacity) {
        return ImGui::GetColorU32(ImVec4(theme.sidebar_bg.x, theme.sidebar_bg.y, theme.sidebar_bg.z, opacity));
    };
    draw->AddRectFilledMultiColor(min, max, shade(0.55f), shade(0.55f), shade(0.8f), shade(0.8f));
    draw->AddLine(min, ImVec2(min.x, max.y), ImGui::GetColorU32(theme.delimiter));

    // Same position and height as the title of the queue.
    const float title_height = 28.0f;
    const ImVec2 title = ImGui::GetCursorScreenPos();
    draw->AddText(ImGui::GetFont(), theme::text_large_size,
                  ImVec2(title.x, title.y + (title_height - theme::text_large_size) * 0.5f),
                  ImGui::GetColorU32(theme.text_important), "Lyrics");
    ImGui::Dummy(ImVec2(0.0f, title_height + 8.0f));

    // The window is shared by all songs, as ImGui never frees windows. The arrows scroll it when focused.
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(4.0f, 0.0f)); // Room for the blur
    ImGui::BeginChild("##LyricsLines", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoScrollbar);
    if(song_changed) ImGui::SetScrollY(0.0f);
    update_panel_focus(state, Panel::Side, false);
    render_content(state);
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::EndChild();
}
}
