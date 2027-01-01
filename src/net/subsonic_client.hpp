/**
 * @file
 * @brief HTTP client for the Subsonic API.
 */
#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <curl/curl.h>
#include <nlohmann/json.hpp>

namespace subdromos::net {
/**
 * @brief Performs requests with its own curl handle. Knows nothing about the session.
 *
 * An instance must not be used by several threads at once. Requests time out when they stall, not
 * after a total duration.
 */
class SubsonicClient {
public:
    /**
     * @brief Creates the curl handle.
     * @param cancel Setting it aborts the current request and makes the next ones fail immediately. May be
     * null, and must outlive the client otherwise.
     */
    explicit SubsonicClient(const std::atomic<bool> *cancel = nullptr);
    /** @brief Releases the curl handle. */
    ~SubsonicClient();

    /** @brief Not copyable, as the handle has a single owner. */
    SubsonicClient(const SubsonicClient &) = delete;
    /** @brief Not copy assignable. */
    SubsonicClient &operator=(const SubsonicClient &) = delete;
    /**
     * @brief Move constructor. Declared but not defined.
     * @param other Source.
     */
    SubsonicClient(SubsonicClient &&other) noexcept;
    /**
     * @brief Move assignment. Declared but not defined.
     * @param other Source.
     * @return This client.
     */
    SubsonicClient &operator=(SubsonicClient &&other) noexcept;

    /**
     * @brief Performs an API request.
     * @param url Authenticated URL.
     * @param[out] error Set on failure.
     * @return Content of "subsonic-response", or std::nullopt on failure.
     */
    std::optional<nlohmann::json> request(const std::string &url, std::string &error);

    /**
     * @brief Sends a request and discards the response.
     * @param url Authenticated ping URL.
     * @param[out] error Set on failure, see request().
     * @return true if the server accepted it.
     */
    bool ping(const std::string &url, std::string &error);
    /**
     * @brief Not implemented, artists are loaded by core::update_artists().
     * @param response Unused.
     * @return Always false.
     */
    bool get_artists(std::string &response);

    /**
     * @brief Downloads a media file into memory. The flag given to the constructor is not used.
     * @param url Authenticated URL.
     * @param[out] out Downloaded data.
     * @param cancel Setting it aborts the transfer.
     * @return true on success.
     */
    bool download(const std::string &url, std::string &out, const std::atomic<bool> &cancel);

    /** @brief Receives downloaded data. total_size is 0 if the server did not provide it. */
    using DataCallback = std::function<void(const char *data, std::size_t size, std::size_t total_size)>;
    /**
     * @brief Downloads a media file, passing the data on as it arrives.
     * @param url Authenticated URL.
     * @param on_data Called on the calling thread for each block.
     * @param cancel Setting it aborts the transfer.
     * @return true on success.
     */
    bool download(const std::string &url, const DataCallback &on_data, const std::atomic<bool> &cancel);

private:
    /**
     * @brief curl write callback appending to a std::string.
     * @param contents Received bytes.
     * @param size Size of an element.
     * @param nbelts Number of elements.
     * @param userp Destination std::string.
     * @return Number of bytes consumed.
     */
    static size_t write_cb(void *contents, size_t size, size_t nbelts, void *userp);
    /**
     * @brief curl progress callback that aborts the transfer on cancellation.
     * @param userp Cancellation flag, a std::atomic<bool>.
     * @param dltotal Unused.
     * @param dlnow Unused.
     * @param ultotal Unused.
     * @param ulnow Unused.
     * @return Non-zero to abort.
     */
    static int progress_cb(void *userp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow);

    /**
     * @brief Resets the handle and sets the options shared by all requests.
     * @param url Request URL.
     * @param cancel Cancellation flag, may be null.
     */
    void prepare(const std::string &url, const std::atomic<bool> *cancel);
    /**
     * @brief Performs a GET request using the constructor's cancellation flag.
     * @param url Request URL.
     * @param[out] out Response body.
     * @return true if the transfer succeeded.
     */
    bool get(const std::string &url, std::string &out);

    CURL *curl_ = nullptr; ///< Owned handle.
    const std::atomic<bool> *cancel_ = nullptr; ///< Cancellation flag of API requests, not owned.
};

}
