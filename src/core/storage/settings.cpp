/**
 * @file
 * @brief Implementation of preference persistence.
 */

#include "settings.hpp"
#include "core/state.hpp"
#include "files.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <system_error>

namespace subdromos::core {
namespace {
/**
 * @brief Reads a volume value.
 * @param data JSON object.
 * @param key Member name.
 * @param fallback Value used if missing or not a number.
 * @return The value clamped to the range 0 to 1, or @p fallback.
 */
float read_volume(const nlohmann::json &data, const char *key, float fallback) {
    const auto it = data.find(key);
    if(it == data.end() || !it->is_number()) return fallback;
    return std::clamp(it->get<float>(), 0.0f, 1.0f);
}

/**
 * @brief Reads an optional color.
 * @param data JSON object.
 * @param key Member name.
 * @return The color, or std::nullopt if missing or not in the format \#rrggbb.
 */
std::optional<ImVec4> read_color(const nlohmann::json &data, const char *key) {
    const auto it = data.find(key);
    if(it == data.end() || !it->is_string()) return std::nullopt;
    const std::string text = it->get<std::string>();
    if(text.size() != 7 || text[0] != '#') return std::nullopt;

    uint32_t value = 0;
    const auto [end, error] = std::from_chars(text.data() + 1, text.data() + text.size(), value, 16);
    if(error != std::errc() || end != text.data() + text.size()) return std::nullopt;
    return ui::theme::color_from_hex(value);
}

/**
 * @brief Converts an optional color to JSON.
 * @param color Color.
 * @return Text in the format \#rrggbb, or null if not set.
 */
nlohmann::json color_text(const std::optional<ImVec4> &color) {
    if(!color) return nullptr;
    const auto byte = [](float value) { return static_cast<unsigned>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); };
    char text[8];
    std::snprintf(text, sizeof(text), "#%02x%02x%02x", byte(color->x), byte(color->y), byte(color->z));
    return text;
}

/**
 * @brief Reads a repeat mode.
 * @param data JSON object.
 * @param key Member name.
 * @return The mode, or audio::RepeatMode::Off if missing or unknown.
 */
audio::RepeatMode read_repeat(const nlohmann::json &data, const char *key) {
    const auto it = data.find(key);
    if(it == data.end() || !it->is_string()) return audio::RepeatMode::Off;
    if(*it == "track") return audio::RepeatMode::Track;
    if(*it == "queue") return audio::RepeatMode::Queue;
    return audio::RepeatMode::Off;
}

/**
 * @brief Converts a repeat mode to text.
 * @param mode Mode.
 * @return Text accepted by read_repeat().
 */
const char *repeat_text(audio::RepeatMode mode) {
    switch(mode) {
        case audio::RepeatMode::Track: return "track";
        case audio::RepeatMode::Queue: return "queue";
        case audio::RepeatMode::Off: break;
    }
    return "off";
}
}

std::filesystem::path default_settings_path() { return config_directory() / "settings.json"; }

void load_settings(AppState &state, const std::filesystem::path &path) {
    std::ifstream file(path);
    if(!file.is_open()) return;

    nlohmann::json data;
    try {
        data = nlohmann::json::parse(file);
    } catch(const std::exception &e) { // Covers both invalid JSON and read errors
        std::cerr << "[DEBUG] ignoring " << path.filename() << ": " << e.what() << "\n";
        return;
    }
    if(!data.is_object()) return;

    const auto theme = data.find("theme");
    if(theme != data.end() && theme->is_string()) {
        state.theme_options.dark = *theme != "light";
    }
    state.theme_options.accent = read_color(data, "accent");
    state.theme_options.tint = read_color(data, "background_tint");
    const auto glass = data.find("liquid_glass");
    if(glass != data.end() && glass->is_boolean()) state.theme_options.glass = glass->get<bool>();
    state.active_theme = ui::theme::make_palette(state.theme_options);

    const auto collapsed = data.find("sidebar_collapsed");
    if(collapsed != data.end() && collapsed->is_boolean()) state.sidebar_collapsed = collapsed->get<bool>();

    const auto history_buttons = data.find("history_buttons");
    if(history_buttons != data.end() && history_buttons->is_boolean()) {
        state.history_buttons = history_buttons->get<bool>();
    }

    const auto store_covers = data.find("store_covers");
    if(store_covers != data.end() && store_covers->is_boolean()) state.store_covers = store_covers->get<bool>();
    const auto cover_limit = data.find("cover_limit_mb");
    if(cover_limit != data.end() && cover_limit->is_number_integer()) {
        const std::int64_t megabytes = cover_limit->get<std::int64_t>();
        if(megabytes >= 0 && megabytes <= static_cast<std::int64_t>(CoverStore::max_limit_mb)) {
            state.cover_store.set_limit(static_cast<std::uintmax_t>(megabytes) * CoverStore::megabyte);
        }
    }

    const auto shuffle = data.find("shuffle");
    if(shuffle != data.end() && shuffle->is_boolean()) state.music_player.set_shuffle(shuffle->get<bool>());
    state.music_player.set_repeat(read_repeat(data, "repeat"));

    state.music_player.set_volume(read_volume(data, "volume", state.music_player.volume()));
    state.volume_before_mute = read_volume(data, "volume_before_mute", state.volume_before_mute);
}

bool save_settings(const AppState &state, const std::filesystem::path &path) {
    const nlohmann::json data = {
        {"theme", state.theme_options.dark ? "dark" : "light"},
        {"accent", color_text(state.theme_options.accent)},
        {"background_tint", color_text(state.theme_options.tint)},
        {"liquid_glass", state.theme_options.glass},
        {"sidebar_collapsed", state.sidebar_collapsed},
        {"history_buttons", state.history_buttons},
        {"store_covers", state.store_covers},
        {"cover_limit_mb", state.cover_store.limit() / CoverStore::megabyte},
        {"shuffle", state.music_player.shuffle()},
        {"repeat", repeat_text(state.music_player.repeat())},
        {"volume", state.music_player.volume()},
        {"volume_before_mute", state.volume_before_mute},
    };

    return write_private_file(path, data.dump(4) + '\n');
}
}
