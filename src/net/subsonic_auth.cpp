/**
 * @file
 * @brief Implementation of authentication.
 */

#include "subsonic_auth.hpp"
#include "core/credentials.hpp"
#include "core/state.hpp"

#include <iomanip>
#include <openssl/evp.h>
#include <cstddef>
#include <mutex>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace subdromos::net::auth {
std::string generate_salt(std::size_t length) {
    static constexpr char charset[] = "0123456789"
                                      "abcdefghijklmnopqrstuvwxyz"
                                      "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, sizeof(charset) - 2);

    std::string salt;
    salt.reserve(length);
    for(std::size_t i = 0; i < length; ++i) {
        salt += charset[dist(gen)];
    }

    return salt;
}

std::string md5_hash(const std::string &input) {
    unsigned char digest[16];
    size_t digest_len = 0;

    if(EVP_Q_digest(nullptr, "MD5", nullptr, input.data(), input.size(), digest, &digest_len) != 1) {
        throw std::runtime_error("EVP_Q_digest failed for MD5");
    }

    std::ostringstream ss;
    ss << std::hex << std::setfill('0');

    for(size_t i = 0; i < digest_len; ++i) {
        ss << std::setw(2) << static_cast<int>(digest[i]);
    }

    return ss.str();
}

void login(core::AppState &state) {
    if(state.creds.server_url.empty() || state.creds.username.empty() || state.creds.password.empty()) {
        state.error_message = "All fields are required.";
        return;
    }

    net::SubsonicSession candidate_session(state.creds.server_url, state.creds.username, state.creds.password);
    state.is_authenticating = true;

    state.threadpool.enqueue([&state, session = std::move(candidate_session)](net::SubsonicClient &client) {
        const bool ok = client.ping(session.build_url("ping.view"));

        std::lock_guard lock(state.event_mutex);
        state.appstate_events.push_back([ok, session](core::AppState &app) {
            app.is_authenticating = false;

            if(!ok) {
                app.error_message = "Auth failed";
                return;
            }

            {
                std::lock_guard s_lock(app.session_mut);
                app.session = session;
            }

            app.current_view = core::View::Albums;
            core::save_credentials(app.creds, core::default_credentials_path());
            app.creds.wipe();
        });
    });
}
}
