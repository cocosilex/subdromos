/**
 * @file
 * @brief Animation state of the lyrics panel.
 */
#pragma once

#include "ui/animation.hpp"

#include <string>
#include <vector>

namespace subdromos::ui {
/** @brief Animation state of the lyrics panel, which starts over with each song. Main thread only. */
struct LyricsView {
    /** @brief Animation of one line. */
    struct Line {
        Spring emphasis; ///< From 0 to 1, for the line being sung.
        Spring distance; ///< Smoothed number of lines from the one being sung, controls blur and opacity.
    };

    std::string song_id; ///< Song being displayed.
    bool started = false; ///< The lines were drawn at least once. Until then, there is nothing to animate from.
    std::vector<Line> lines; ///< One entry per line of lyrics.
    Spring intro; ///< Visibility of the notes shown before the first line, from 0 to 1.
    float background = 0.0f; ///< Opacity of the blurred cover, from 0 to 1.
    float focus = 1.0f; ///< Strength of the blur, 0 while the user is reading other lines.
    Spring scroll; ///< Scroll position requested in the last frame, with a fraction of a pixel.
    bool following = false; ///< The scroll position was set in the last frame.
    double resume_time = 0.0; ///< ImGui time at which the lyrics follow playback again.
};
}
