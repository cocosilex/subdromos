/**
 * @file
 * @brief Implementation of the frame scheduling.
 */

#include "ui/rendering/redraw.hpp"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <map>
#include <mutex>
#include <stdexcept>

namespace subdromos::ui::redraw {
namespace {
/** @brief Longest time without a frame, in seconds. Also limits the delay of refreshes and retries of downloads. */
constexpr double max_delay = 1.0;
/** @brief Frames drawn after a change, as ImGui applies some sizes and scroll positions in the following frames. */
constexpr int settling_frames = 3;
constexpr double input_full_rate = 0.15; ///< Seconds after an input during which all frames are drawn.
constexpr double input_slow_rate =
    0.6; ///< Seconds after an input during which delayed effects, as tooltips, may start.

std::mutex wake_mutex; ///< Guards wake_event, and keeps SDL alive while an event is being sent.
Uint32 wake_event = 0; ///< Type of the events sent by wake(), 0 if SDL is not running.
std::atomic<bool> wake_pending{false}; ///< An event was sent but not received yet, so another one is not needed.

// Main thread only. Times are in nanoseconds since SDL was initialized.
Uint64 last_frame = 0; ///< Time at which the last frame began.
Uint64 next_frame = 0; ///< Time at which the next frame is due.
Uint64 last_input = 0; ///< Time of the last event sent by the user.
int settling = settling_frames; ///< Number of frames to draw without delay.

/** @brief Activity since the last report, see record_frame(). */
struct Stats {
    Uint64 since = 0; ///< Time of the last report.
    int drawn = 0; ///< Frames sent to the display.
    double area = 0.0; ///< Sum of the drawn parts of the window, from 0 to 1 for each frame.
    int skipped = 0; ///< Frames without any change.
    std::map<Uint32, int> events; ///< Number of events of each type.
};
const bool stats_enabled = std::getenv("SUBDROMOS_FRAME_STATS") != nullptr; ///< Whether to log the activity.
Stats stats; ///< Main thread only.

/**
 * @brief Tells whether an event comes from the user.
 * @param type Type of the event.
 * @return true for keyboard, mouse, touch and drop events.
 */
bool is_input(Uint32 type) {
    return (type >= SDL_EVENT_KEY_DOWN && type < SDL_EVENT_JOYSTICK_AXIS_MOTION) ||
           (type >= SDL_EVENT_FINGER_DOWN && type < SDL_EVENT_CLIPBOARD_UPDATE) ||
           (type >= SDL_EVENT_DROP_FILE && type < SDL_EVENT_AUDIO_DEVICE_ADDED);
}

/**
 * @brief Converts a duration.
 * @param seconds Duration in seconds, negative values are treated as 0.
 * @return Duration in nanoseconds.
 */
Uint64 nanoseconds(double seconds) {
    return static_cast<Uint64>(std::max(seconds, 0.0) * static_cast<double>(SDL_NS_PER_SECOND));
}
}

void start() {
    std::lock_guard lock(wake_mutex);
    wake_event = SDL_RegisterEvents(1);
    if(wake_event == 0) throw std::runtime_error("SDL_RegisterEvents error: no event type available");
}

void stop() {
    std::lock_guard lock(wake_mutex);
    wake_event = 0;
}

void wake() {
    std::lock_guard lock(wake_mutex);
    if(wake_event == 0 || wake_pending.exchange(true)) return;

    SDL_Event event{};
    event.type = wake_event;
    if(!SDL_PushEvent(&event)) wake_pending = false;
}

void request_frame(double seconds) {
    // Longer delays need no request, and could overflow.
    if(seconds < max_delay) next_frame = std::min(next_frame, SDL_GetTicksNS() + nanoseconds(seconds));
}

bool handle_event(const SDL_Event &event) {
    if(stats_enabled) ++stats.events[event.type];
    settling = settling_frames;
    // Only the main thread writes wake_event, so it can read it without locking.
    if(event.type == wake_event) {
        // Reset before the results are processed, so that those added from now on send another event.
        wake_pending = false;
        return true;
    }
    if(is_input(event.type)) last_input = SDL_GetTicksNS();
    return false;
}

Sint32 time_to_next_frame(bool hidden) {
    if(settling > 0) return 0;
    const Uint64 due = hidden ? last_frame + nanoseconds(max_delay) : next_frame;
    const Uint64 now = SDL_GetTicksNS();
    // Rounded up, otherwise the loop would run without sleeping during the last millisecond.
    return now >= due ? 0 : static_cast<Sint32>((due - now + SDL_NS_PER_MS - 1) / SDL_NS_PER_MS);
}

void record_frame(double area) {
    if(!stats_enabled) return;
    ++(area > 0.0 ? stats.drawn : stats.skipped);
    stats.area += area;

    const Uint64 now = SDL_GetTicksNS();
    const double seconds = static_cast<double>(now - stats.since) / static_cast<double>(SDL_NS_PER_SECOND);
    if(seconds < 5.0) return;
    std::cerr << "[STATS] per second: " << stats.drawn / seconds << " frames drawn ("
              << 100.0 * stats.area / std::max(stats.drawn, 1) << "% of the window), " << stats.skipped / seconds
              << " skipped, events:";
    for(const auto &[type, count] : stats.events) {
        std::cerr << " 0x" << std::hex << type << std::dec << "=" << count / seconds;
    }
    std::cerr << "\n";
    stats = Stats{};
    stats.since = now;
}

void begin_frame() {
    last_frame = SDL_GetTicksNS();
    next_frame = last_frame + nanoseconds(max_delay);
    if(settling > 0) --settling;

    const Uint64 since_input = last_frame - last_input;
    if(since_input < nanoseconds(input_full_rate)) {
        request_frame();
    } else if(since_input < nanoseconds(input_slow_rate)) {
        request_frame(slow_animation);
    }
}
}
