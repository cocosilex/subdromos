/**
 * @file
 * @brief Implementation of the animated values.
 */

#include "ui/rendering/animation.hpp"
#include "ui/rendering/redraw.hpp"

#include "imgui.h"

#include <algorithm>
#include <cmath>

namespace subdromos::ui {
float animation_seconds() { return std::min(ImGui::GetIO().DeltaTime, 0.05f); }

float approach(float value, float target, float speed) {
    // Without this limit, the value would keep requesting frames for changes that are not visible.
    if(std::abs(target - value) < 0.002f) return target;
    redraw::request_frame();
    return value + (target - value) * (1.0f - std::exp(-speed * animation_seconds()));
}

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
    } else {
        redraw::request_frame();
    }
}
}
