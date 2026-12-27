/**
 * @file
 * @brief Implementation of preference persistence.
 */

#include "settings.hpp"
#include "credentials.hpp"
#include "state.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <exception>
#include <fstream>
#include <iostream>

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
}

std::filesystem::path default_settings_path() { return default_credentials_path().parent_path() / "settings.json"; }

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
        state.dark_theme = *theme != "light";
        state.active_theme = state.dark_theme ? ui::theme::DarkTheme : ui::theme::LightTheme;
    }

    const auto collapsed = data.find("sidebar_collapsed");
    if(collapsed != data.end() && collapsed->is_boolean()) state.sidebar_collapsed = collapsed->get<bool>();

    const auto shuffle = data.find("shuffle");
    if(shuffle != data.end() && shuffle->is_boolean()) state.music_player.set_shuffle(shuffle->get<bool>());

    state.music_player.set_volume(read_volume(data, "volume", state.music_player.volume()));
    state.volume_before_mute = read_volume(data, "volume_before_mute", state.volume_before_mute);
}

bool save_settings(const AppState &state, const std::filesystem::path &path) {
    const nlohmann::json data = {
        {"theme", state.dark_theme ? "dark" : "light"},   {"sidebar_collapsed", state.sidebar_collapsed},
        {"shuffle", state.music_player.shuffle()},        {"volume", state.music_player.volume()},
        {"volume_before_mute", state.volume_before_mute},
    };

    return write_private_file(path, data.dump(4) + '\n');
}
}
