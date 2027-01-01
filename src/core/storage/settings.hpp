/**
 * @file
 * @brief Persistence of user preferences.
 */
#pragma once

#include <filesystem>

namespace subdromos::core {
struct AppState;

/**
 * @brief Returns the path of the preferences file (such as theme and volume), stored separately from the
 * credentials.
 * @return The path.
 */
std::filesystem::path default_settings_path();

/**
 * @brief Applies the stored preferences. Missing or invalid values keep their defaults. Must be called
 * before the window is created.
 * @param state Application state.
 * @param path Preferences file.
 */
void load_settings(AppState &state, const std::filesystem::path &path);
/**
 * @brief Writes the preferences.
 * @param state Application state.
 * @param path Destination file.
 * @return true on success.
 */
bool save_settings(const AppState &state, const std::filesystem::path &path);
}
