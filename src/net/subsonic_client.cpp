/**
 * @file
 * @brief Implementation of SubsonicClient.
 */

#include "subsonic_client.hpp"

#include <utility>
#include <nlohmann/json.hpp>
#include <curl/curl.h>
#include <curl/easy.h>

namespace subdromos::net {
namespace {
// In seconds. The total duration is not limited, as it depends on the size of the response.
constexpr long connect_timeout = 10; ///< In seconds.
constexpr long stall_timeout = 30; ///< In seconds. Also applies while the server prepares its response.
}

SubsonicClient::SubsonicClient(const std::atomic<bool> *cancel) : cancel_(cancel) { curl_ = curl_easy_init(); }

SubsonicClient::~SubsonicClient() {
    if(curl_) {
        curl_easy_cleanup(curl_);
        curl_ = nullptr;
    }
}

std::optional<nlohmann::json> SubsonicClient::request(const std::string &url, std::string &error) {
    std::string body;
    if(!get(url, body)) {
        error = "The server could not be reached";
        return std::nullopt;
    }

    nlohmann::json document = nlohmann::json::parse(body, nullptr, false);
    if(!document.is_object() || !document.contains("subsonic-response") || !document["subsonic-response"].is_object()) {
        error = "The server sent an invalid response";
        return std::nullopt;
    }

    nlohmann::json response = std::move(document["subsonic-response"]);
    if(!response.contains("status") || response["status"] != "ok") {
        error = "The server refused the request";
        if(response.contains("error") && response["error"].is_object()) {
            const nlohmann::json &details = response["error"];
            if(details.contains("message") && details["message"].is_string()) {
                error = details["message"].get<std::string>();
            }
        }
        if(error.empty()) error = "The server refused the request";
        return std::nullopt;
    }

    return response;
}

bool SubsonicClient::ping(const std::string &url, std::string &error) { return request(url, error).has_value(); }

size_t SubsonicClient::write_cb(void *contents, size_t size, size_t nbelts, void *userp) {
    size_t total_size = nbelts * size;

    std::string *buffer = static_cast<std::string *>(userp);
    const char *raw_data = static_cast<char *>(contents);

    buffer->append(raw_data, total_size);
    return total_size;
}

void SubsonicClient::prepare(const std::string &url, const std::atomic<bool> *cancel) {
    // Options persist on the handle. Open connections are kept.
    curl_easy_reset(curl_);

    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L); // Signals are unsafe in multithreaded programs
    curl_easy_setopt(curl_, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl_, CURLOPT_MAXREDIRS, 5L);
    // A redirection must not expose the token of an encrypted request.
    if(url.starts_with("https://")) curl_easy_setopt(curl_, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());

    curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT, connect_timeout);
    curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_TIME, stall_timeout);

    if(cancel) {
        curl_easy_setopt(curl_, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl_, CURLOPT_XFERINFOFUNCTION, SubsonicClient::progress_cb);
        curl_easy_setopt(curl_, CURLOPT_XFERINFODATA, const_cast<std::atomic<bool> *>(cancel));
    }
}

bool SubsonicClient::get(const std::string &url, std::string &out) {
    out.clear();
    if(!curl_ || (cancel_ && *cancel_)) return false;

    prepare(url, cancel_);
    // Accepts all formats supported by curl, which decompresses the response. Not used for media: it is already
    // compressed, and the announced size must be the one of the file.
    curl_easy_setopt(curl_, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, SubsonicClient::write_cb);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &out);

    return curl_easy_perform(curl_) == CURLE_OK;
}

int SubsonicClient::progress_cb(void *userp, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return static_cast<const std::atomic<bool> *>(userp)->load() ? 1 : 0; // A non-zero value aborts the transfer
}

namespace {
/** @brief State of a media download. */
struct Transfer {
    CURL *curl; ///< Handle performing the transfer.
    const SubsonicClient::DataCallback &on_data; ///< Receiver of the data.
    bool started = false; ///< The first block has been checked.
    std::size_t total_size = 0; ///< Announced size, 0 if unknown.
};

/**
 * @brief Tells whether a response is media. Subsonic reports errors as a JSON or XML document with
 * HTTP status 200.
 * @param curl Handle that has received the headers.
 * @return false for JSON, XML and text content.
 */
bool is_media(CURL *curl) {
    const char *content_type = nullptr;
    curl_easy_getinfo(curl, CURLINFO_CONTENT_TYPE, &content_type);
    if(!content_type) return true;

    const std::string type = content_type;
    return !type.starts_with("application/json") && !type.starts_with("application/xml") && !type.starts_with("text/");
}

/**
 * @brief curl write callback for media downloads.
 * @param contents Received bytes.
 * @param size Size of an element.
 * @param nbelts Number of elements.
 * @param userp The Transfer.
 * @return Number of bytes consumed, or CURL_WRITEFUNC_ERROR if the response is not media.
 */
size_t transfer_cb(char *contents, size_t size, size_t nbelts, void *userp) {
    Transfer &transfer = *static_cast<Transfer *>(userp);

    if(!transfer.started) {
        if(!is_media(transfer.curl)) return CURL_WRITEFUNC_ERROR;

        curl_off_t length = -1;
        curl_easy_getinfo(transfer.curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &length);
        transfer.total_size = length > 0 ? static_cast<std::size_t>(length) : 0;
        transfer.started = true;
    }

    transfer.on_data(contents, size * nbelts, transfer.total_size);
    return size * nbelts;
}
}

bool SubsonicClient::download(const std::string &url, std::string &out, const std::atomic<bool> &cancel) {
    out.clear();
    return download(url, [&out](const char *data, std::size_t size, std::size_t) { out.append(data, size); }, cancel);
}

bool SubsonicClient::download(const std::string &url, const DataCallback &on_data, const std::atomic<bool> &cancel) {
    if(!curl_ || cancel) return false;
    Transfer transfer{curl_, on_data};

    prepare(url, &cancel);
    curl_easy_setopt(curl_, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, transfer_cb);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &transfer);

    return curl_easy_perform(curl_) == CURLE_OK;
}

}
