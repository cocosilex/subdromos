/**
 * @file
 * @brief Decides when the window must be drawn, so that the application sleeps while nothing changes.
 *
 * Except for request_frame() and wake(), these functions are called by the main loop and ui::Window.
 */
#pragma once

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_stdinc.h>

namespace subdromos::ui::redraw {
/** @brief Delay between two frames of small decorative animations, in seconds. */
inline constexpr double slow_animation = 0.05;

/**
 * @brief Allows wake() to be used. Must be called after SDL_Init().
 * @throws std::runtime_error if SDL cannot register the event.
 */
void start();
/** @brief Makes wake() do nothing. Must be called before SDL_Quit(). */
void stop();

/**
 * @brief Makes the main loop process the events of the workers and draw. Thread-safe, never blocks for long. Must not
 * be called by the audio callback, as it locks. Does nothing before start() and after stop().
 */
void wake();

/**
 * @brief Requests another frame. Must be called in every frame of an animation, otherwise it freezes. The earliest
 * request is used. Main thread only.
 * @param seconds Delay, 0 for the next possible frame.
 */
void request_frame(double seconds = 0.0);

/**
 * @brief Requests the frames needed to respond to an event. Must be called for each event. Main thread only.
 * @param event Event received from SDL.
 * @return true if the event was sent by wake() and needs no further handling.
 */
bool handle_event(const SDL_Event &event);

/**
 * @brief Returns how long the main loop can sleep. Main thread only.
 * @param hidden The window is not visible, so animations are ignored.
 * @return Milliseconds before the next frame, 0 if it is due.
 */
Sint32 time_to_next_frame(bool hidden);

/**
 * @brief Counts a processed frame. If the environment variable SUBDROMOS_FRAME_STATS is set, the number of frames and
 * the types of the events received are logged every few seconds. Main thread only.
 * @param area Part of the window that was drawn, from 0 to 1. The frame was skipped if 0, as nothing changed.
 */
void record_frame(double area);

/** @brief Forgets the requests that led to this frame. Must be called before drawing it. Main thread only. */
void begin_frame();
}
