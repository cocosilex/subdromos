/**
 * @file
 * @brief Animated values. They request frames until they reach their target. Main thread only.
 */
#pragma once

namespace subdromos::ui {
/**
 * @brief Returns the time by which animations advance in this frame. It is limited, as a frame that is slow or that
 * follows a pause must not cause a jump.
 * @return Seconds.
 */
float animation_seconds();

/**
 * @brief Moves a value towards a target, fast at first. The result does not depend on the frame rate.
 * @param value Current value.
 * @param target Final value, reached exactly.
 * @param speed Higher is faster.
 * @return The new value.
 */
float approach(float value, float target, float speed);

/** @brief Value that moves towards a target like a damped spring: it starts and stops gently, without overshoot. */
struct Spring {
    float value = 0.0f; ///< Current value.
    float velocity = 0.0f; ///< Change per second.

    /**
     * @brief Advances the animation. The result does not depend on the frame rate.
     * @param target Final value, may change at any time.
     * @param speed Higher is faster. The movement takes about 5 / speed seconds.
     * @param seconds Time since the last frame.
     * @param precision Distance from the target below which the movement ends.
     */
    void update(float target, float speed, float seconds, float precision);
};
}
