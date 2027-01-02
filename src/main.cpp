/**
 * @file
 * @brief Entry point of the application.
 */

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keycode.h>
#include <curl/curl.h>
#include <iostream>
#include <backends/imgui_impl_sdl3.h>
#include <optional>

#include "core/storage/credentials.hpp"
#include "net/requests.hpp"
#include "ui/rendering/redraw.hpp"
#include "ui/shortcuts.hpp"
#include "ui/window.hpp"
#include "core/storage/settings.hpp"
#include "core/state.hpp"

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace {
/**
 * @brief Makes large buffers, such as downloaded tracks and decoded covers, return to the system once freed.
 *
 * By default, glibc raises its threshold as large buffers are freed, then keeps the next ones in a separate pool
 * for each thread, so that memory usage grows as tracks are skipped. Setting the threshold keeps it fixed.
 * Must be called before starting any thread. Does nothing with other C libraries.
 */
void release_large_buffers() {
#ifdef __GLIBC__
    mallopt(M_MMAP_THRESHOLD, 256 * 1024);
#endif
}
}

/**
 * @brief Loads settings and credentials, then runs the main loop until the window is closed.
 * @return 0 on success, 1 on a fatal error.
 */
int main() {
    release_large_buffers();
    std::cout << "[START] Starting...\n";
    curl_global_init(CURL_GLOBAL_DEFAULT);

    try {
        // Scoped to the try block so that the workers release their curl handles before curl_global_cleanup.
        subdromos::core::AppState state;
        subdromos::core::load_settings(state, subdromos::core::default_settings_path());
        state.threadpool.enqueue([&state](subdromos::net::SubsonicClient &) {
            state.cover_store.scan();
            subdromos::ui::redraw::wake(); // The size is shown on the settings page
        });

        std::optional<subdromos::core::Credentials> creds =
            subdromos::core::load_credentials(subdromos::core::default_credentials_path());

        if(creds.has_value()) {
            state.creds.password = creds.value().password;
            state.creds.server_url = creds.value().server_url;
            state.creds.username = creds.value().username;
            state.creds.force_https = creds.value().force_https;
            creds.value().wipe();
            subdromos::net::login(state);
        }

        subdromos::ui::Window window("subdromos", 1920, 1080, state);

        bool running = true;
        while(running) {
            // Sleeps until something changes or an animation needs a frame.
            SDL_Event event;
            bool received = SDL_WaitEventTimeout(&event, subdromos::ui::redraw::time_to_next_frame(window.is_hidden()));
            for(; received; received = SDL_PollEvent(&event)) {
                if(subdromos::ui::redraw::handle_event(event)) continue;
                if(event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST) window.invalidate();
                if(subdromos::ui::handle_shortcut(state, window, event)) continue;

                ImGui_ImplSDL3_ProcessEvent(&event);
                if(event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                    running = false;
                }
            }

            // After the SDL events, as one of them may announce new results.
            subdromos::core::process_appstate_events(state);
            if(subdromos::ui::redraw::time_to_next_frame(window.is_hidden()) > 0) continue;

            subdromos::ui::redraw::begin_frame();
            window.prepare_frame();
            window.render_ui(state);
            window.render_frame();
        }
    } catch(const std::exception &e) {
        std::cerr << "[FATAL] " << e.what() << "\n";
        curl_global_cleanup();
        return 1;
    }

    std::cout << "[SHUTDOWN] Terminating service...\n";
    curl_global_cleanup();

    return 0;
}
