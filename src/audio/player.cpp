/**
 * @file
 * @brief Implementation of the audio player and its worker thread.
 */

#include "player.hpp"
#include "net/subsonic_session.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <random>
#include <utility>

namespace subdromos::audio {
namespace {
constexpr float buffer_seconds = 2.0f; ///< Capacity of the decoded buffer.
constexpr float start_seconds = 0.5f; ///< Amount buffered before starting or resuming playback.
constexpr auto update_interval = std::chrono::milliseconds(20); ///< Period of the worker while it is active.
/** @brief Period of the worker while playing with at least half of the buffer filled. Must be well below that half. */
constexpr auto relaxed_interval = std::chrono::milliseconds(250);
constexpr ma_uint32 device_period = 25; ///< Period of the audio callback, in milliseconds.

/**
 * @brief Minimum amount of encoded data required before decoding, which keeps the worker from blocking
 * on the network.
 */
constexpr std::size_t min_bytes_ahead = 64 * 1024;
constexpr ma_uint32 frames_per_read = 4096; ///< Frames decoded per iteration.
constexpr int max_failed_skips = 3; ///< Tracks skipped in a row because they failed, before playback stops.
}

Player::Player(net::SubsonicSession &session, std::mutex &session_mut, std::function<void()> on_change)
    : session(session), session_mut(session_mut), on_change(std::move(on_change)) {
    worker = std::thread([this] { run(); });
}

Player::~Player() {
    {
        std::lock_guard lock(mut);
        quit = true;
        stream.cancel();
    }
    wake.release();
    worker.join();
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void Player::play_track_now(Track track) {
    {
        std::lock_guard lock(mut);
        const std::size_t index = queue.empty() ? 0 : queue_index + 1;
        queue.insert(queue.begin() + static_cast<std::ptrdiff_t>(index), std::move(track));
        request_track(index);
    }
    wake.release();
}

void Player::enqueue(Track track) {
    std::lock_guard lock(mut);
    queue.push_back(std::move(track));
}

void Player::set_queue(std::vector<Track> tracks, std::optional<std::size_t> start_index) {
    {
        std::lock_guard lock(mut);
        queue = std::move(tracks);
        if(queue.empty()) {
            queue_index = 0;
            request_stop();
        } else {
            std::size_t index = std::min(start_index.value_or(0), queue.size() - 1);
            if(shuffle_enabled) {
                if(start_index) std::swap(queue.front(), queue[index]);
                shuffle_from(start_index ? 1 : 0);
                index = 0;
            }
            request_track(index);
        }
    }
    wake.release();
}

void Player::set_shuffle(bool enabled) {
    std::lock_guard lock(mut);
    if(enabled && !shuffle_enabled) shuffle_from(queue_index + 1);
    shuffle_enabled = enabled;
}

void Player::cycle_repeat() {
    switch(repeat_mode) {
        case RepeatMode::Off: repeat_mode = RepeatMode::Track; break;
        case RepeatMode::Track: repeat_mode = RepeatMode::Queue; break;
        case RepeatMode::Queue: repeat_mode = RepeatMode::Off; break;
    }
}

void Player::play_queued(std::size_t index) {
    {
        std::lock_guard lock(mut);
        if(index >= queue.size()) return;
        request_track(index);
    }
    wake.release();
}

void Player::clear_queue() { set_queue({}); }

void Player::play() {
    {
        std::lock_guard lock(mut);
        if(queue.empty()) return;

        if(wanted_state == State::Stopped) {
            request_track(queue_index);
        } else {
            wanted_state = State::Playing;
        }
    }
    wake.release();
}

void Player::pause() {
    {
        std::lock_guard lock(mut);
        if(wanted_state != State::Playing) return;
        wanted_state = State::Paused;
    }
    wake.release();
}

void Player::toggle_play_pause() {
    bool playing;
    {
        std::lock_guard lock(mut);
        playing = wanted_state == State::Playing;
    }

    if(playing) {
        pause();
    } else {
        play();
    }
}

void Player::next() {
    {
        std::lock_guard lock(mut);
        request_next();
    }
    wake.release();
}

void Player::previous() {
    {
        std::lock_guard lock(mut);
        if(queue.empty()) return;
        request_track(queue_index > 0 ? queue_index - 1 : 0);
    }
    wake.release();
}

void Player::stop() {
    {
        std::lock_guard lock(mut);
        request_stop();
    }
    wake.release();
}

void Player::seek(float seconds) {
    {
        std::lock_guard lock(mut);
        if(wanted_state == State::Stopped) return;
        seek_requested = std::max(seconds, 0.0f);
    }
    wake.release();
}

void Player::set_volume(float volume) { wanted_volume = std::clamp(volume, 0.0f, 1.0f); }

float Player::position() const {
    const ma_uint32 rate = sample_rate;
    if(rate == 0) return 0.0f;

    {
        // Report the target of a pending seek, so that the slider does not briefly return to the
        // previous position.
        std::lock_guard lock(mut);
        if(seek_requested) return *seek_requested;
    }

    // The length may come from the server, which rounds it to the second.
    ma_uint64 frames = position_frames;
    if(length_frames > 0) frames = std::min(frames, length_frames.load());
    return static_cast<float>(static_cast<double>(frames) / rate);
}

float Player::duration() const {
    const ma_uint32 rate = sample_rate;
    return rate == 0 ? 0.0f : static_cast<float>(static_cast<double>(length_frames) / rate);
}

std::optional<Track> Player::current_track() const {
    std::lock_guard lock(mut);
    if(queue.empty()) return std::nullopt;
    return queue[queue_index];
}

std::size_t Player::queue_size() const {
    std::lock_guard lock(mut);
    return queue.size();
}

std::size_t Player::queue_position() const {
    std::lock_guard lock(mut);
    return queue_index;
}

std::vector<Track> Player::queue_slice(std::size_t first, std::size_t count) const {
    std::lock_guard lock(mut);
    const std::size_t begin = std::min(first, queue.size());
    const std::size_t end = begin + std::min(count, queue.size() - begin);
    return {queue.begin() + static_cast<std::ptrdiff_t>(begin), queue.begin() + static_cast<std::ptrdiff_t>(end)};
}

std::string Player::error() const {
    std::lock_guard lock(mut);
    return last_error;
}

// ---------------------------------------------------------------------------
// Requests (mut must be held)
// ---------------------------------------------------------------------------

void Player::request_track(std::size_t index) {
    queue_index = index;
    wanted_state = State::Playing;
    load_requested = true;
    seek_requested.reset();
    stream.cancel(); // The current download is obsolete
    last_error.clear();
    failed_skips = 0;
}

void Player::shuffle_from(std::size_t first) {
    if(first >= queue.size()) return;
    std::mt19937 generator(std::random_device{}());
    std::shuffle(queue.begin() + static_cast<std::ptrdiff_t>(first), queue.end(), generator);
}

void Player::request_stop() {
    wanted_state = State::Stopped;
    load_requested = false;
    seek_requested.reset();
    stream.cancel();
}

void Player::request_next() {
    if(queue_index + 1 < queue.size()) {
        request_track(queue_index + 1);
    } else if(!queue.empty() && repeat_mode != RepeatMode::Off) {
        request_track(0);
    } else {
        // End of the queue: the next call to play() restarts from the first track.
        queue_index = 0;
        request_stop();
    }
}

bool Player::skip_failed_track() {
    const bool has_next = queue_index + 1 < queue.size() || (queue.size() > 1 && repeat_mode != RepeatMode::Off);
    if(!has_next || failed_skips >= max_failed_skips) return false;

    // Requesting a track resets both: only a request from the user may resume playback or allow more skips.
    const State wanted = wanted_state;
    const int skips = failed_skips + 1;
    request_next();
    wanted_state = wanted;
    failed_skips = skips;
    return true;
}

// ---------------------------------------------------------------------------
// Worker thread
// ---------------------------------------------------------------------------

void Player::run() {
    bool active = false;

    while(true) {
        if(active) {
            static_cast<void>(wake.try_acquire_for(has_comfortable_buffer() ? relaxed_interval : update_interval));
        } else {
            wake.acquire();
        }
        while(wake.try_acquire()) {
        } // A single update handles all pending requests

        if(end_of_stream.exchange(false)) {
            handle_end_of_stream();
        }

        bool load = false;
        {
            std::lock_guard lock(mut);
            if(quit) break;
            load = load_requested;
        }

        if(load) {
            load_requested_track();
        }
        active = update();
    }

    stop_playback();
    set_state(State::Stopped);
}

void Player::set_state(State state) {
    if(current_state.exchange(state) != state) on_change();
}

void Player::load_requested_track() {
    set_state(State::Loading);
    stop_playback();

    Track track;
    {
        // Both flags are updated under the same lock, otherwise a cancellation could be lost.
        std::lock_guard lock(mut);
        if(quit || !load_requested) return;
        load_requested = false;
        stream.allow();
        track = queue[queue_index];
    }

    std::string error = start_playback(track);

    std::lock_guard lock(mut);
    // A failure caused by a cancellation is expected: a newer request is pending.
    if(!error.empty() && !stream.cancelled()) {
        // Once the decoder is ready, the audio device or the memory is at fault: other tracks would fail too.
        if(decoder_ready || !skip_failed_track()) {
            last_error = std::move(error);
            wanted_state = State::Stopped;
        }
    }
    on_change(); // The length or the error
}

std::string Player::start_playback(const Track &track) {
    // miniaudio only decodes these formats. The server transcodes all others.
    const bool supported = track.suffix == "mp3" || track.suffix == "flac" || track.suffix == "wav";

    std::string url;
    {
        std::lock_guard lock(session_mut);
        url = session.build_url("stream.view", {
                                                   {"id", track.id},
                                                   {"format", supported ? "raw" : "mp3"},
                                               });
    }

    stream.open(std::move(url));

    // Initialization only reads the beginning of the file. Zero values preserve the channel count
    // and sample rate of the source.
    ma_decoder_config decoder_config = ma_decoder_config_init(ma_format_f32, 0, 0);
    if(ma_decoder_init(read_callback, seek_callback, &stream, &decoder_config, &decoder) != MA_SUCCESS) {
        return stream.failed() ? "Could not download the track" : "Could not decode the track";
    }
    decoder_ready = true;

    const ma_uint32 rate = decoder.outputSampleRate;
    const ma_uint32 buffer_frames = static_cast<ma_uint32>(static_cast<float>(rate) * buffer_seconds);
    if(ma_pcm_rb_init(ma_format_f32, decoder.outputChannels, buffer_frames, nullptr, nullptr, &buffer) != MA_SUCCESS) {
        return "Not enough memory to play the track";
    }
    buffer_ready = true;

    ma_device_config device_config = ma_device_config_init(ma_device_type_playback);
    device_config.playback.format = ma_format_f32;
    device_config.playback.channels = decoder.outputChannels;
    device_config.sampleRate = rate;
    device_config.dataCallback = data_callback;
    device_config.pUserData = this;
    device_config.periodSizeInMilliseconds = device_period;

    if(ma_device_init(nullptr, &device_config, &device) != MA_SUCCESS) {
        return "Could not open the audio device";
    }
    device_ready = true;

    length_frames = track_length(track);
    sample_rate = rate;

    return {};
}

ma_uint64 Player::track_length(const Track &track) {
    // FLAC and WAV store the length in their header. For MP3, miniaudio may have to scan the
    // entire file, which would block until the download completes.
    ma_uint64 length = 0;
    if(track.suffix == "flac" || track.suffix == "wav") {
        ma_decoder_get_length_in_pcm_frames(&decoder, &length);
    }
    if(length == 0) {
        length = static_cast<ma_uint64>(static_cast<double>(std::max(track.duration, 0.0f)) * decoder.outputSampleRate);
    }
    return length;
}

bool Player::update() {
    State wanted;
    {
        std::lock_guard lock(mut);
        if(load_requested) return true; // The next iteration replaces the track
        wanted = wanted_state;
    }

    if(wanted == State::Stopped) {
        stop_playback();
        set_state(State::Stopped);
        return false;
    }
    if(!device_ready) return true; // The load was cancelled by a request that is still to be handled

    take_seek_request();
    if(pending_seek) {
        if(!can_seek_to(*pending_seek)) {
            set_state(State::Loading);
            return true;
        }
        apply_pending_seek();
    }

    decode_ahead();

    const ma_uint32 enough = static_cast<ma_uint32>(static_cast<float>(sample_rate) * start_seconds);
    if(starved && (decoding_finished || ma_pcm_rb_available_read(&buffer) >= enough)) {
        starved = false;
    }

    if(wanted == State::Paused) {
        if(ma_device_is_started(&device)) {
            ma_device_stop(&device);
        }
        set_state(State::Paused);
        // Continue filling the buffer, then sleep until the next request.
        return !decoding_finished && ma_pcm_rb_available_write(&buffer) > 0;
    }

    if(!starved && !ma_device_is_started(&device) && ma_device_start(&device) != MA_SUCCESS) {
        stop_playback();
        std::lock_guard lock(mut);
        if(!load_requested) {
            last_error = "Could not start the audio device";
            wanted_state = State::Stopped;
        }
        set_state(State::Stopped);
        return load_requested;
    }

    set_state(starved ? State::Loading : State::Playing);
    return starved || !decoding_finished; // Otherwise, the audio callback wakes the worker at the end of the track
}

bool Player::has_comfortable_buffer() {
    if(!buffer_ready || current_state != State::Playing) return false;
    return ma_pcm_rb_available_read(&buffer) >= ma_pcm_rb_get_subbuffer_size(&buffer) / 2;
}

void Player::take_seek_request() {
    std::lock_guard lock(mut);
    if(!seek_requested) return;

    ma_uint64 frame = static_cast<ma_uint64>(static_cast<double>(*seek_requested) * sample_rate);
    if(length_frames > 0) frame = std::min(frame, length_frames.load());
    seek_requested.reset();

    // The buffer must not be reset while the callback is reading from it.
    if(ma_device_is_started(&device)) {
        ma_device_stop(&device);
    }
    end_of_stream = false;
    pending_seek = frame;
    position_frames = frame; // Displayed while waiting for the data
}

// Prevents the worker from blocking in the decoder, where only a track change or a stop request could
// interrupt it.
bool Player::can_seek_to(ma_uint64 frame) const {
    if(frame <= decoded_frames || stream.finished()) return true;

    const std::size_t total = stream.total_size();
    if(total == 0 || length_frames == 0) return false; // The byte position cannot be estimated

    const double progress = static_cast<double>(frame) / static_cast<double>(length_frames);
    const double needed = static_cast<double>(total) * progress + static_cast<double>(min_bytes_ahead) * 4.0;
    return static_cast<double>(stream.downloaded()) >= std::min(needed, static_cast<double>(total));
}

void Player::apply_pending_seek() {
    const ma_uint64 frame = *pending_seek;
    pending_seek.reset();

    if(ma_decoder_seek_to_pcm_frame(&decoder, frame) != MA_SUCCESS) {
        // The buffer is unchanged: playback continues from the previous position.
        ma_uint64 cursor = 0;
        ma_decoder_get_cursor_in_pcm_frames(&decoder, &cursor);
        const ma_uint64 buffered = ma_pcm_rb_available_read(&buffer);
        position_frames = cursor > buffered ? cursor - buffered : 0;
        on_change();
        return;
    }

    ma_pcm_rb_reset(&buffer);
    decoding_finished = false;
    starved = true;
}

void Player::decode_ahead() {
    while(!decoding_finished && !stream.cancelled()) {
        if(!stream.finished() && stream.ahead() < min_bytes_ahead) return;

        ma_uint32 frames = frames_per_read;
        void *output = nullptr;
        if(ma_pcm_rb_acquire_write(&buffer, &frames, &output) != MA_SUCCESS || frames == 0)
            return; // The buffer is full

        ma_uint64 frames_read = 0;
        ma_decoder_read_pcm_frames(&decoder, output, frames, &frames_read);
        ma_pcm_rb_commit_write(&buffer, static_cast<ma_uint32>(frames_read));

        ma_uint64 cursor = 0;
        ma_decoder_get_cursor_in_pcm_frames(&decoder, &cursor);
        decoded_frames = std::max(decoded_frames, cursor);

        if(frames_read < frames) decoding_finished = true;
    }
}

void Player::stop_playback() {
    // Order matters: the device callback reads from the buffer, and the decoder from the stream.
    if(device_ready) {
        ma_device_uninit(&device);
        device_ready = false;
    }

    if(buffer_ready) {
        ma_pcm_rb_uninit(&buffer);
        buffer_ready = false;
    }

    if(decoder_ready) {
        ma_decoder_uninit(&decoder);
        decoder_ready = false;
    }

    stream.close();

    pending_seek.reset();
    decoded_frames = 0;
    decoding_finished = false;
    starved = true;

    sample_rate = 0;
    position_frames = 0;
    length_frames = 0;

    // The callback no longer runs, so a pending signal can only belong to the released track.
    end_of_stream = false;
}

void Player::handle_end_of_stream() {
    std::lock_guard lock(mut);
    // A skip or stop issued as the track ends must not advance the queue a second time.
    // Neither must a pause: the audio callback signals the end again once playback resumes.
    if(load_requested || seek_requested || wanted_state != State::Playing) return;

    if(stream.failed()) {
        if(!skip_failed_track()) {
            last_error = "The connection was lost";
            request_stop();
        }
    } else if(repeat_mode == RepeatMode::Track) {
        failed_skips = 0;
        seek_requested = 0.0f; // The stream keeps its data, so the track is not downloaded again
    } else {
        request_next();
    }
    on_change();
}

ma_result Player::read_callback(ma_decoder *decoder, void *output, size_t size, size_t *bytes_read) {
    *bytes_read = static_cast<TrackStream *>(decoder->pUserData)->read(output, size);
    return *bytes_read > 0 || size == 0 ? MA_SUCCESS : MA_AT_END;
}

ma_result Player::seek_callback(ma_decoder *decoder, ma_int64 offset, ma_seek_origin origin) {
    // Decoders look for optional tags at the end of the file and tolerate their absence.
    // Supporting this origin would block until the download completes.
    if(origin == ma_seek_origin_end) return MA_NOT_IMPLEMENTED;

    TrackStream &stream = *static_cast<TrackStream *>(decoder->pUserData);
    const ma_int64 target = origin == ma_seek_origin_current ? stream.position() + offset : offset;
    return stream.seek(target) ? MA_SUCCESS : MA_BAD_SEEK;
}

// Runs on the audio thread. Must not lock, allocate or decode.
void Player::data_callback(ma_device *device, void *output, const void *, ma_uint32 frame_count) {
    auto *player = static_cast<Player *>(device->pUserData);
    if(player->starved) return; // The output is already silenced by miniaudio

    const ma_uint32 channels = device->playback.channels;
    float *out = static_cast<float *>(output);

    // Must be read before the buffer: if set, an empty buffer reliably indicates the end of the track.
    const bool finished = player->decoding_finished;

    // The available frames may wrap around the end of the buffer.
    ma_uint32 done = 0;
    while(done < frame_count) {
        ma_uint32 frames = frame_count - done;
        void *input = nullptr;
        if(ma_pcm_rb_acquire_read(&player->buffer, &frames, &input) != MA_SUCCESS || frames == 0) break;

        std::memcpy(out + static_cast<std::size_t>(done) * channels, input,
                    static_cast<std::size_t>(frames) * channels * sizeof(float));
        ma_pcm_rb_commit_read(&player->buffer, frames);
        done += frames;
    }

    // The volume is squared because loudness is not perceived linearly.
    const float volume = player->wanted_volume;
    ma_apply_volume_factor_f32(out, static_cast<ma_uint64>(done) * channels, volume * volume);
    player->position_frames += done;

    if(done == frame_count) return;

    if(!finished) {
        // The worker must be woken up, as it sleeps once decoding is finished.
        if(!player->starved.exchange(true)) player->wake.release();
    } else if(done == 0 && !player->end_of_stream.exchange(true)) {
        // Signalling only after an empty read leaves time for the last frames to be played.
        player->wake.release();
    }
}

}
