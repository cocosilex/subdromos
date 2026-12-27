/**
 * @file
 * @brief Implementation of the animated values.
 */

#include "animation.hpp"

#include <cmath>

namespace subdromos::ui {
void Spring::update(float target, float speed, float seconds, float precision) {
    // Exact solution of a critically damped spring.
    const float offset = value - target;
    const float change = (velocity + speed * offset) * seconds;
    const float decay = std::exp(-speed * seconds);
    value = target + (offset + change) * decay;
    velocity = (velocity - speed * change) * decay;

    if(std::abs(value - target) < precision && std::abs(velocity) < precision * speed) {
        value = target;
        velocity = 0.0f;
    }
}
}
