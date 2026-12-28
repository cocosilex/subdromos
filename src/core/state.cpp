/**
 * @file
 * @brief Dispatch of events queued for the main thread.
 */

#include "state.hpp"

#include <utility>

namespace subdromos::core {
void push_event(AppState &state, std::function<void(AppState &)> event) {
    {
        std::lock_guard lock(state.event_mutex);
        state.appstate_events.push_back(std::move(event));
    }
    ui::redraw::wake();
}

void process_appstate_events(AppState &state) {
    std::vector<std::function<void(AppState &)>> appstate_events;
    {
        std::lock_guard lock(state.event_mutex);
        appstate_events.swap(state.appstate_events);
    }

    for(auto &appstate_event : appstate_events) {
        appstate_event(state);
    }
}

}
