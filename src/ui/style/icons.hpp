/**
 * @file
 * @brief Code points of the embedded icon font.
 */
#pragma once

/**
 * @brief Subset of the Lucide 1.96.0 icon font (assets/icons), drawn with state.fonts.icons.
 *
 * To add an icon, look up its code point in font/info.json from the lucide-static npm package,
 * declare it here and run assets/icons/subset.py.
 */
namespace subdromos::ui::icons {
inline constexpr const char *SkipBack = "\uE15F"; ///< Previous track.
inline constexpr const char *SkipForward = "\uE160"; ///< Next track.
inline constexpr const char *Shuffle = "\uE15E"; ///< Shuffle.
inline constexpr const char *Repeat = "\uE146"; ///< Repeat the queue.
inline constexpr const char *RepeatOne = "\uE1FD"; ///< Repeat the track.
inline constexpr const char *VolumeLow = "\uE1AA"; ///< Low volume.
inline constexpr const char *VolumeHigh = "\uE1AB"; ///< High volume.
inline constexpr const char *VolumeMuted = "\uE1AC"; ///< Muted.
inline constexpr const char *Disc = "\uE494"; ///< Album.
inline constexpr const char *User = "\uE19F"; ///< Artist.
inline constexpr const char *Music = "\uE122"; ///< Song.
inline constexpr const char *ListMusic = "\uE2E0"; ///< Playlist.
inline constexpr const char *ListVideo = "\uE2E2"; ///< Queue.
inline constexpr const char *Microphone = "\uE349"; ///< Lyrics.
inline constexpr const char *Settings = "\uE154"; ///< Settings page.
inline constexpr const char *Sun = "\uE178"; ///< Light theme.
inline constexpr const char *Moon = "\uE11E"; ///< Dark theme.
inline constexpr const char *Loader = "\uE10A"; ///< Loading spinner.
inline constexpr const char *Palette = "\uE1DD"; ///< Appearance settings.
inline constexpr const char *Keyboard = "\uE284"; ///< Keyboard shortcuts.
inline constexpr const char *Info = "\uE0F9"; ///< About the application.
inline constexpr const char *Alert = "\uE077"; ///< Error.
}
