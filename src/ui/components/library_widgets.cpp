/**
 * @file
 * @brief Card grids, song lists and collection pages.
 */

#include "ui/components/library_widgets.hpp"
#include "ui/components/widgets.hpp"
#include "ui/style/icons.hpp"
#include "ui/style/theme.hpp"

#include "imgui.h"

#include <algorithm>
#include <optional>

namespace subdromos::ui::components {
namespace {
constexpr float min_card_width = 170.0f; ///< Minimum width of a card.
constexpr float card_gap = 12.0f; ///< Space between cards.
constexpr float card_padding = 10.0f; ///< Inner margin of a card.
constexpr float card_text_height = 56.0f; ///< Height reserved below the cover.

constexpr float row_padding = 12.0f; ///< Horizontal margin of a row.
constexpr float number_width = 36.0f; ///< Width of the number column.
constexpr float duration_width = 64.0f; ///< Width of the duration column.
constexpr float plain_row_height = 48.0f; ///< Height of a row without cover.
constexpr float cover_row_height = 56.0f; ///< Height of a row with cover.
constexpr float row_cover = 40.0f; ///< Cover size in a row.

/**
 * @brief Returns the placeholder icon of a collection.
 * @param collection Collection.
 * @return Icon glyph.
 */
const char *icon_of(const core::Collection &collection) {
    switch(collection.ref.kind) {
        case core::CollectionKind::Album: return icons::Disc;
        case core::CollectionKind::Playlist: return icons::ListMusic;
        case core::CollectionKind::Artist: return icons::User;
    }
    return icons::Disc;
}

/**
 * @brief Tells whether a collection is an artist.
 * @param collection Collection.
 * @return true for an artist.
 */
bool is_artist(const core::Collection &collection) { return collection.ref.kind == core::CollectionKind::Artist; }

/**
 * @brief Formats a count, appending "s" to the noun unless the count is 1.
 * @param count Number of items.
 * @param singular Noun.
 * @return For example "3 songs".
 */
std::string count_text(int count, const char *singular) {
    return std::to_string(count) + " " + singular + (count == 1 ? "" : "s");
}

/**
 * @brief Draws one card of a grid.
 * @param state Application state.
 * @param collection Item.
 * @param pos Top left corner on screen.
 * @param width Card width.
 * @param height Card height.
 */
void render_card(core::AppState &state, const core::Collection &collection, ImVec2 pos, float width, float height) {
    const theme::Palette &theme = state.active_theme;
    ImDrawList *draw = ImGui::GetWindowDrawList();

    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(collection.ref.id.c_str());
    ImGui::SetNextItemAllowOverlap(); // Required by the play button
    if(ImGui::InvisibleButton("##Collection", ImVec2(width, height), ImGuiButtonFlags_EnableNav)) {
        core::open_collection(state, collection);
    }
    reveal_focused_item(state);
    // The card remains hovered while the play button is held, otherwise the button would disappear before
    // the click completes.
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenOverlappedByItem |
                                              ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    const bool opening = state.library.starting == collection.ref;

    if(hovered) {
        draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(theme.card_hover_bg), 12.0f);
    }

    const float cover = width - card_padding * 2.0f;
    const ImVec2 cover_pos(pos.x + card_padding, pos.y + card_padding);
    draw_cover(state, collection.cover_art, icon_of(collection), cover_pos, cover,
               is_artist(collection) ? cover * 0.5f : 8.0f);

    if((hovered || opening) && !is_artist(collection)) {
        const ImVec2 center(cover_pos.x + cover - 30.0f, cover_pos.y + cover - 30.0f);
        const float radius = 20.0f;
        ImGui::SetCursorScreenPos(ImVec2(center.x - radius, center.y - radius));
        if(ImGui::InvisibleButton("##Play", ImVec2(radius * 2.0f, radius * 2.0f)) && !opening) {
            core::play_collection(state, collection.ref);
        }
        const ImVec4 &background = ImGui::IsItemActive()    ? theme.accent_active
                                   : ImGui::IsItemHovered() ? theme.accent_hover
                                                            : theme.accent;
        const ImU32 color = ImGui::GetColorU32(theme.on_accent);
        draw->AddCircleFilled(center, radius, ImGui::GetColorU32(background));
        if(opening) {
            draw_spinner(state, center, 18.0f, color);
        } else {
            draw_play_symbol(center, color);
        }
    }
    ImGui::PopID();

    const std::string subtitle = collection.ref.kind == core::CollectionKind::Album
                                     ? collection.author
                                     : count_text(collection.count, is_artist(collection) ? "album" : "song");
    const float text_y = cover_pos.y + cover + 10.0f;
    draw_text_ellipsis(ImVec2(cover_pos.x, text_y), cover, theme::text_normal_size,
                       ImGui::GetColorU32(theme.text_important), collection.name.c_str());
    draw_text_ellipsis(ImVec2(cover_pos.x, text_y + 22.0f), cover, theme::text_small_size,
                       ImGui::GetColorU32(theme.text_muted), subtitle.c_str());
}

/**
 * @brief Draws the button returning to the previous page, with its name. Draws nothing if there is none.
 * @param state Application state.
 */
void render_back_button(core::AppState &state) {
    const core::Page *previous = state.pages.previous();
    if(!previous) return;
    const std::string title = previous->title(); // Copied, as a click changes the library
    const char *label = title.c_str();
    const theme::Palette &theme = state.active_theme;
    const float height = 28.0f, text_x = 16.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    // Long names must not reach the history buttons.
    const float max_width = std::max(ImGui::GetContentRegionAvail().x - text_x - 100.0f, 1.0f);
    const float text_width = std::min(ImGui::CalcTextSize(label).x, max_width);

    if(ImGui::InvisibleButton("##Back", ImVec2(text_x + text_width, height), ImGuiButtonFlags_EnableNav)) {
        core::go_back(state);
    }
    const ImU32 color = ImGui::GetColorU32(ImGui::IsItemHovered() ? theme.text_important : theme.text_normal);
    const float center_y = pos.y + height * 0.5f;

    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 chevron[] = {ImVec2(pos.x + 7.0f, center_y - 5.0f), ImVec2(pos.x + 2.0f, center_y),
                              ImVec2(pos.x + 7.0f, center_y + 5.0f)};
    draw->AddPolyline(chevron, 3, color, 2.0f);
    draw_text_ellipsis(ImVec2(pos.x + text_x, center_y - ImGui::GetFontSize() * 0.5f), max_width,
                       theme::text_normal_size, color, label);
}

/**
 * @brief Draws the round play button of a page header.
 * @param state Application state.
 * @param pos Top left corner on screen.
 * @param size Diameter.
 * @param loading Displays a spinner.
 * @return true when clicked.
 */
bool play_button(core::AppState &state, ImVec2 pos, float size, bool loading) {
    const theme::Palette &theme = state.active_theme;
    ImGui::SetCursorScreenPos(pos);
    const bool clicked = ImGui::InvisibleButton("##PlayCollection", ImVec2(size, size), ImGuiButtonFlags_EnableNav);
    const ImVec4 &background = ImGui::IsItemActive()    ? theme.accent_active
                               : ImGui::IsItemHovered() ? theme.accent_hover
                                                        : theme.accent;
    const ImVec2 center(pos.x + size * 0.5f, pos.y + size * 0.5f);
    const ImU32 color = ImGui::GetColorU32(theme.on_accent);
    ImGui::GetWindowDrawList()->AddCircleFilled(center, size * 0.5f, ImGui::GetColorU32(background));
    if(loading) {
        draw_spinner(state, center, 18.0f, color);
    } else {
        draw_play_symbol(center, color);
    }
    return clicked;
}

/**
 * @brief Draws the round shuffle button of a page header.
 * @param state Application state.
 * @param pos Top left corner on screen.
 * @param size Diameter.
 * @param loading Displays a spinner.
 * @return true when clicked.
 */
bool shuffle_button(core::AppState &state, ImVec2 pos, float size, bool loading) {
    const theme::Palette &theme = state.active_theme;
    ImGui::SetCursorScreenPos(pos);
    const bool clicked = ImGui::InvisibleButton("##Shuffle", ImVec2(size, size), ImGuiButtonFlags_EnableNav);
    const bool hovered = ImGui::IsItemHovered();
    item_tooltip("Shuffle");

    const ImVec2 center(pos.x + size * 0.5f, pos.y + size * 0.5f);
    const ImU32 color = ImGui::GetColorU32(hovered ? theme.accent_hover : theme.accent);
    ImGui::GetWindowDrawList()->AddCircleFilled(center, size * 0.5f, ImGui::GetColorU32(theme.card_hover_bg));
    if(loading) {
        draw_spinner(state, center, 18.0f, color);
    } else {
        draw_icon(state, icons::Shuffle, center, 18.0f, color);
    }
    return clicked;
}

/**
 * @brief Draws the header of a collection page. The play and shuffle buttons are omitted when there is
 * nothing to play: no @p songs or, for an artist, no albums.
 * @param state Application state.
 * @param info Collection.
 * @param summary Line below the name and author.
 * @param songs Songs started by the buttons. Unused for an artist, whose songs are fetched when needed.
 */
void render_header(core::AppState &state, const core::Collection &info, const std::string &summary,
                   const std::vector<core::Song> &songs) {
    const theme::Palette &theme = state.active_theme;
    const float cover = 160.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float text_x = pos.x + cover + 24.0f;
    const float text_width = std::max(0.0f, pos.x + ImGui::GetContentRegionAvail().x - text_x);

    draw_cover(state, info.cover_art, icon_of(info), pos, cover, is_artist(info) ? cover * 0.5f : 10.0f);
    draw_text_ellipsis(ImVec2(text_x, pos.y + 4.0f), text_width, theme::text_title_size,
                       ImGui::GetColorU32(theme.text_important), info.name.c_str());
    draw_text_ellipsis(ImVec2(text_x, pos.y + 42.0f), text_width, theme::text_normal_size,
                       ImGui::GetColorU32(theme.text_normal), info.author.c_str());

    draw_text_ellipsis(ImVec2(text_x, pos.y + (info.author.empty() ? 44.0f : 68.0f)), text_width,
                       theme::text_small_size, ImGui::GetColorU32(theme.text_muted), summary.c_str());

    const bool artist = is_artist(info);
    if(artist ? !state.library.opened_artist.albums.empty() : !songs.empty()) {
        const float size = 44.0f;
        const ImVec2 play_pos(text_x, pos.y + cover - size);
        const bool loading = artist && state.library.starting == info.ref;
        const bool shuffling = loading && state.library.starting_shuffled;

        const bool play = play_button(state, play_pos, size, loading && !shuffling);
        const bool shuffle = shuffle_button(state, ImVec2(play_pos.x + size + 12.0f, play_pos.y), size, shuffling);
        if((play || shuffle) && !loading) {
            if(artist) {
                core::play_opened_artist(state, shuffle);
            } else if(shuffle) {
                core::shuffle_songs(state, songs);
            } else {
                core::play_songs(state, songs);
            }
        }
    }

    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(cover, cover + 12.0f));
}

/** @brief Appearance of a song row. */
struct RowStyle {
    int number = 0; ///< Hidden if 0, replaced by the playing bars for the current song.
    bool numbered = false; ///< Reserves space for the number, even if unknown.
    bool cover = false; ///< Also displays the album name if space permits. Holds the playing bars if not numbered.
    bool artist = true; ///< Displays the artist.
    bool current = false; ///< The song is loaded in the player, which displays the playing bars unless stopped.
};

/**
 * @brief Draws one song.
 * @param state Application state.
 * @param song Song.
 * @param style Appearance.
 * @return true when clicked.
 */
bool song_row(core::AppState &state, const core::Song &song, const RowStyle &style) {
    const theme::Palette &theme = state.active_theme;
    const audio::Track &track = song.track;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
    const float height = style.cover ? cover_row_height : plain_row_height;

    const bool clicked = ImGui::InvisibleButton("##Song", ImVec2(width, height), ImGuiButtonFlags_EnableNav);
    reveal_focused_item(state);
    if(!ImGui::IsItemVisible()) return clicked;

    const bool hovered = ImGui::IsItemHovered();
    if(hovered) {
        draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(theme.card_hover_bg), 8.0f);
    }

    const float center_y = pos.y + height * 0.5f;
    const float normal_y = center_y - theme::text_normal_size * 0.5f;
    const float small_y = center_y - theme::text_small_size * 0.5f;
    const ImU32 muted = ImGui::GetColorU32(theme.text_muted);
    const ImU32 accent = ImGui::GetColorU32(theme.accent);
    const audio::State playback = state.music_player.state();
    const bool show_bars = style.current && playback != audio::State::Stopped;
    const bool animate_bars = playback == audio::State::Playing;
    float x = pos.x + row_padding;

    if(style.numbered) {
        if(hovered) {
            draw_play_symbol(ImVec2(x + 6.0f, center_y), accent);
        } else if(show_bars) {
            draw_playing_bars(ImVec2(x + 6.5f, center_y), accent, animate_bars);
        } else if(style.number > 0) {
            draw_text_ellipsis(ImVec2(x, small_y), number_width, theme::text_small_size, style.current ? accent : muted,
                               std::to_string(style.number).c_str());
        }
        x += number_width;
    }

    if(style.cover) {
        const ImVec2 cover_pos(x, center_y - row_cover * 0.5f);
        draw_cover(state, track.cover_art, icons::Music, cover_pos, row_cover, 6.0f);
        if(!style.numbered && (hovered || show_bars)) {
            draw->AddRectFilled(cover_pos, ImVec2(x + row_cover, cover_pos.y + row_cover), IM_COL32(0, 0, 0, 150),
                                6.0f);
            const ImVec2 center(x + row_cover * 0.5f, center_y);
            if(hovered) {
                draw_play_symbol(center, IM_COL32_WHITE);
            } else {
                draw_playing_bars(center, IM_COL32_WHITE, animate_bars);
            }
        }
        x += row_cover + 12.0f;
    }

    const float right = pos.x + width - duration_width - row_padding;
    float title_width = right - x;
    if(style.cover && title_width > 420.0f) {
        const float album_x = x + title_width * 0.58f;
        draw_text_ellipsis(ImVec2(album_x, small_y), right - album_x, theme::text_small_size, muted,
                           song.album.c_str());
        title_width = album_x - x - 16.0f;
    }

    const bool show_artist = style.artist && !track.artist.empty();
    draw_text_ellipsis(ImVec2(x, show_artist ? center_y - 18.0f : normal_y), title_width, theme::text_normal_size,
                       style.current ? accent : ImGui::GetColorU32(theme.text_important), track.title.c_str());
    if(show_artist) {
        draw_text_ellipsis(ImVec2(x, center_y + 3.0f), title_width, theme::text_small_size, muted,
                           track.artist.c_str());
    }

    if(track.duration > 0.0f) {
        const TimeText time = format_time(track.duration);
        ImFont *font = ImGui::GetFont();
        const float time_width = font->CalcTextSizeA(theme::text_small_size, FLT_MAX, 0.0f, time.text).x;
        draw->AddText(font, theme::text_small_size, ImVec2(pos.x + width - row_padding - time_width, small_y), muted,
                      time.text);
    }
    return clicked;
}

/**
 * @brief Draws the songs of an album, grouped by disc.
 * @param state Application state.
 * @param opened Album.
 */
void album_songs(core::AppState &state, const core::OpenedCollection &opened) {
    const std::vector<core::Song> &songs = opened.songs;
    const std::optional<audio::Track> playing = state.music_player.current_track();
    const bool several_discs = std::any_of(songs.begin(), songs.end(),
                                           [&](const core::Song &song) { return song.disc != songs.front().disc; });

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    for(std::size_t i = 0; i < songs.size(); ++i) {
        const core::Song &song = songs[i];
        if(several_discs && song.disc > 0 && (i == 0 || songs[i - 1].disc != song.disc)) {
            ImGui::Dummy(ImVec2(0.0f, 10.0f));
            ImGui::TextColored(state.active_theme.text_muted, "Disc %d", song.disc);
            ImGui::Dummy(ImVec2(0.0f, 4.0f));
        }

        RowStyle style;
        style.number = song.number;
        style.numbered = true;
        // The artist is only displayed when it differs from the album artist.
        style.artist = song.track.artist != opened.info.author;
        style.current = playing && playing->id == song.track.id;

        ImGui::PushID(static_cast<int>(i));
        if(song_row(state, song, style)) {
            core::play_songs(state, songs, i);
        }
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
}
}

void page_title(const core::AppState &state, const char *title) {
    ImGui::PushFont(nullptr, theme::text_title_size);
    ImGui::TextColored(state.active_theme.text_important, "%s", title);
    ImGui::PopFont();
}

void loading_progress(const core::AppState &state, std::size_t count) {
    if(count == 0) return;
    ImGui::SameLine(0.0f, 14.0f);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (theme::text_title_size - theme::text_normal_size) * 0.7f);
    ImGui::TextColored(state.active_theme.text_muted, "Loading... %zu", count);
}

void play_error(const core::AppState &state) {
    if(state.library.play_error.empty()) return;
    ImGui::PushStyleColor(ImGuiCol_Text, state.active_theme.error);
    ImGui::TextWrapped("Could not start playing: %s", state.library.play_error.c_str());
    ImGui::PopStyleColor();
}

void collection_grid(core::AppState &state, const std::vector<core::Collection> &collections) {
    const ImGuiStyle &style = ImGui::GetStyle();

    // Space is always reserved for the scrollbar, so that its appearance does not alter the layout.
    // Cards are offset by their inner padding to align the covers with the title.
    const float width =
        ImGui::GetWindowWidth() - style.WindowPadding.x * 2.0f - style.ScrollbarSize + card_padding * 2.0f;
    const int columns = std::max(1, static_cast<int>((width + card_gap) / (min_card_width + card_gap)));
    const float card_width = (width - card_gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    const float card_height = card_width + card_text_height;
    const float row_height = card_height + card_gap;

    const int count = static_cast<int>(collections.size());
    const int rows = (count + columns - 1) / columns;
    const ImVec2 cursor = ImGui::GetCursorScreenPos();
    const ImVec2 start(cursor.x - card_padding, cursor.y);

    ImGuiListClipper clipper;
    clipper.Begin(rows, row_height);
    while(clipper.Step()) {
        for(int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            for(int column = 0; column < columns && row * columns + column < count; ++column) {
                const ImVec2 pos(start.x + (card_width + card_gap) * static_cast<float>(column),
                                 start.y + row_height * static_cast<float>(row));
                render_card(state, collections[static_cast<std::size_t>(row * columns + column)], pos, card_width,
                            card_height);
            }
        }
    }
}

void song_list(core::AppState &state, const std::vector<core::Song> &songs, bool numbered) {
    const std::optional<audio::Track> playing = state.music_player.current_track();
    const int count = static_cast<int>(songs.size());

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGuiListClipper clipper;
    clipper.Begin(count, cover_row_height);
    while(clipper.Step()) {
        for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const core::Song &song = songs[static_cast<std::size_t>(i)];
            RowStyle style;
            style.number = i + 1;
            style.numbered = numbered;
            style.cover = true;
            style.current = playing && playing->id == song.track.id;

            // The song is part of the identifier, so that a click has no effect if a refresh moves
            // another song under the cursor before the button is released.
            ImGui::PushID(i);
            ImGui::PushID(song.track.id.c_str());
            if(song_row(state, song, style)) {
                core::play_songs(state, songs, static_cast<std::size_t>(i));
            }
            ImGui::PopID();
            ImGui::PopID();
        }
    }
    ImGui::PopStyleVar();
}

bool list_status(core::AppState &state, bool empty, bool loading, const std::string &error, const char *icon,
                 const char *empty_message) {
    const theme::Palette &theme = state.active_theme;

    if(!error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme.error);
        ImGui::TextWrapped("Could not load the list: %s", error.c_str());
        ImGui::PopStyleColor();

        ImGui::PushStyleColor(ImGuiCol_Text, theme.on_accent);
        const bool retry = ImGui::Button("Retry");
        ImGui::PopStyleColor();
        return retry;
    }
    if(!empty) return false;

    // Centered in the remaining space of the window.
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 size = ImGui::GetContentRegionAvail();
    const ImVec2 center(pos.x + size.x * 0.5f, pos.y + std::max(size.y * 0.5f, 60.0f));
    const ImU32 color = ImGui::GetColorU32(theme.text_muted);
    if(loading) {
        draw_spinner(state, center, 32.0f, color);
    } else {
        draw_icon(state, icon, ImVec2(center.x, center.y - 24.0f), 48.0f, color);
        ImGui::GetWindowDrawList()->AddText(
            ImVec2(center.x - ImGui::CalcTextSize(empty_message).x * 0.5f, center.y + 16.0f), color, empty_message);
    }
    return false;
}

void collection_page(core::AppState &state, const core::OpenedCollection &opened) {
    // The window is shared by all albums or playlists, so the previous scroll position is discarded.
    if(ImGui::IsWindowAppearing()) ImGui::SetScrollY(0.0f);

    render_back_button(state);

    std::string summary;
    if(!opened.songs.empty()) {
        float duration = 0.0f;
        for(const core::Song &song : opened.songs) duration += song.track.duration;
        summary = count_text(static_cast<int>(opened.songs.size()), "song");
        if(duration > 0.0f) summary += std::string(", ") + format_time(duration).text;
    }
    render_header(state, opened.info, summary, opened.songs);

    const bool album = opened.info.ref.kind == core::CollectionKind::Album;
    if(list_status(state, opened.songs.empty(), opened.loading, opened.error, icons::Music,
                   album ? "This album is empty" : "This playlist is empty")) {
        core::load_collection(state, opened.info);
    }

    if(album) {
        album_songs(state, opened);
    } else {
        song_list(state, opened.songs, true);
    }
}

void artist_page(core::AppState &state, core::OpenedArtist &opened) {
    if(opened.scroll_to_top) {
        ImGui::SetScrollY(0.0f);
        opened.scroll_to_top = false;
    }

    render_back_button(state);
    render_header(state, opened.info,
                  opened.albums.empty() ? "" : count_text(static_cast<int>(opened.albums.size()), "album"), {});
    play_error(state);

    if(list_status(state, opened.albums.empty(), opened.loading, opened.error, icons::Disc,
                   "This artist has no albums")) {
        core::load_collection(state, opened.info);
    }
    collection_grid(state, opened.albums);
}

}
