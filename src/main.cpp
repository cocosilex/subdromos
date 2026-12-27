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

#include "core/credentials.hpp"
#include "net/subsonic_auth.hpp"
#include "ui/shortcuts.hpp"
#include "ui/window.hpp"
#include "core/settings.hpp"
#include "core/state.hpp"

/**
 * @brief Loads settings and credentials, then runs the main loop until the window is closed.
 * @return 0 on success, 1 on a fatal error.
 */
int main() {
    std::cout << "[START] Starting...\n";
    curl_global_init(CURL_GLOBAL_DEFAULT);

    try {
        // Scoped to the try block so that the workers release their curl handles before curl_global_cleanup.
        subdromos::core::AppState state;
        subdromos::core::load_settings(state, subdromos::core::default_settings_path());

        std::optional<subdromos::core::Credentials> creds =
            subdromos::core::load_credentials(subdromos::core::default_credentials_path());

        if(creds.has_value()) {
            state.creds.password = creds.value().password;
            state.creds.server_url = creds.value().server_url;
            state.creds.username = creds.value().username;
            creds.value().wipe();
            subdromos::net::auth::login(state);
        }

        subdromos::ui::Window window("subdromos", 1920, 1080, state);

        bool running = true;
        while(running) {
            subdromos::core::process_appstate_events(state);

            SDL_Event event;
            while(SDL_PollEvent(&event)) {
                if(subdromos::ui::handle_shortcut(state, event)) continue;
                ImGui_ImplSDL3_ProcessEvent(&event);
                if(event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                    running = false;
                }

                if(event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F11 && !event.key.repeat) {
                    window.toggle_fullscreen();
                }
            }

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
