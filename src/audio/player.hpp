/**
 * @file
 * @brief Playback of a queue of tracks.
 */
#pragma once

#include "miniaudio.h"

#include "audio/track_stream.hpp"
#include "net/subsonic_session.hpp"

#include <atomic>
#include <cstddef>
#include <functional>
#include <mutex>
#include <optional>
#include <semaphore>
#include <string>
#include <thread>
#include <vector>

namespace subdromos::audio {
/** @brief Playback state of a Player. */
enum class State {
    Stopped, ///< Nothing is being played.
    Loading, ///< A track is loading, or playback is waiting for the network.
    Playing, ///< Audio is being played.
    Paused ///< Playback is suspended and can be resumed.
};

/** @brief What is played again once it ends. */
enum class RepeatMode {
    Off, ///< Nothing: playback stops at the end of the queue.
    Track, ///< The current track.
    Queue ///< The whole queue, in the same order.
};

/** @brief Description of a playable track. */
struct Track {
    std::string id; ///< Server identifier of the track.
    std::string title; ///< Title.
    std::string artist; ///< Artist name.
    std::string suffix; ///< File extension reported by the server, determines whether transcoding is required.
    std::string cover_art = {}; ///< Identifier for getCoverArt, may be empty.
    float duration = 0.0f; ///< In seconds, 0 if unknown.
};

/**
 * @brief Plays a queue of tracks.
 *
 * Public methods are thread-safe and never block on the network or the audio device: they record
 * the requested state, which the worker thread then applies.
 *
 * A track that cannot be downloaded or decoded is skipped. Playback stops after skipping 3 in a row.
 */
class Player {
public:
    /**
     * @brief Starts the worker thread.
     * @param session Session used to build stream URLs. Must outlive the player.
     * @param session_mut Mutex guarding @p session. Must outlive the player.
     * @param on_change Called on the worker thread when the state, current track, length or error changes without a
     * call to a public method. The position advancing is not reported. The player may be locked, so it must not be
     * used by the callback.
     */
    Player(net::SubsonicSession &session, std::mutex &session_mut, std::function<void()> on_change);
    /** @brief Cancels the download in progress and joins the worker thread. */
    ~Player();

    /**
     * @name Not copyable or movable, as the worker thread and audio device refer to the object.
     * @{
     */
    Player(const Player &) = delete;
    Player &operator=(const Player &) = delete;
    Player(Player &&) = delete;
    /** @brief Deleted move assignment. */
    Player &operator=(Player &&) = delete;
    /** @} */

    /**
     * @brief Inserts a track after the current one and starts playing it.
     * @param track Track to play.
     */
    void play_track_now(Track track);
    /**
     * @brief Appends a track without starting playback.
     * @param track Track to append.
     */
    void enqueue(Track track);
    /**
     * @brief Replaces the queue and starts playing. An empty queue stops playback.
     *
     * In shuffle mode, the queue is shuffled and the chosen track is moved to its start.
     * @param tracks New queue.
     * @param start_index Position of the first track to play, clamped to the queue. If not set, playback starts
     * with the first track, or a random one in shuffle mode.
     */
    void set_queue(std::vector<Track> tracks, std::optional<std::size_t> start_index = std::nullopt);
    /**
     * @brief Turns shuffle mode on or off, without interrupting playback.
     *
     * Turning it on shuffles the tracks after the current one, so that those already played do not return.
     * Turning it off keeps the order of the queue.
     * @param enabled Whether to shuffle.
     */
    void set_shuffle(bool enabled);
    /**
     * @brief Tells whether shuffle mode is on.
     * @return true if it is.
     */
    bool shuffle() const { return shuffle_enabled; }
    /**
     * @brief Selects what is played again once it ends, without interrupting playback.
     * @param mode New mode.
     */
    void set_repeat(RepeatMode mode) { repeat_mode = mode; }
    /** @brief Selects the next repeat mode: off, track, queue, then off again. */
    void cycle_repeat();
    /**
     * @brief Returns what is played again once it ends.
     * @return The mode.
     */
    RepeatMode repeat() const { return repeat_mode; }
    /**
     * @brief Plays a track that is already in the queue, which is otherwise unchanged.
     * @param index Position in the queue. Does nothing if out of range.
     */
    void play_queued(std::size_t index);
    /** @brief Stops playback and empties the queue. */
    void clear_queue();

    /** @brief Resumes playback, or starts the current track if stopped. Does nothing if the queue is empty. */
    void play();
    /** @brief Pauses playback. Does nothing unless playing. */
    void pause();
    /** @brief Pauses if playing, plays otherwise. */
    void toggle_play_pause();
    /**
     * @brief Plays the next track, even when repeating the current one. After the last one, returns to the start of the
     * queue, and stops if the repeat mode is off.
     */
    void next();
    /** @brief Plays the previous track, or restarts the first one. */
    void previous();
    /** @brief Stops playback and keeps the queue. */
    void stop();
    /**
     * @brief Moves within the current track. Does nothing when stopped.
     * @param seconds Target position, negative values are treated as 0.
     */
    void seek(float seconds);

    /**
     * @brief Sets the volume, which is preserved across tracks.
     * @param volume Value from 0 to 1, clamped to that range.
     */
    void set_volume(float volume);
    /**
     * @brief Returns the requested volume, from 0 to 1.
     * @return Volume.
     */
    float volume() const { return wanted_volume; }

    /**
     * @brief Returns the playback position, or the target of a pending seek.
     * @return Seconds, or 0 when no track is loaded.
     */
    float position() const;
    /**
     * @brief Returns the length of the loaded track.
     * @return Seconds, or 0 when no track is loaded.
     */
    float duration() const;

    /**
     * @brief Returns the current playback state.
     * @return The state.
     */
    State state() const { return current_state; }
    /**
     * @brief Returns a copy of the current track of the queue, or std::nullopt if the queue is empty.
     * @return The track, if any.
     */
    std::optional<Track> current_track() const;
    /**
     * @brief Returns the number of tracks in the queue.
     * @return Queue length.
     */
    std::size_t queue_size() const;
    /**
     * @brief Returns the position of the current track in the queue.
     * @return Index, 0 if the queue is empty.
     */
    std::size_t queue_position() const;
    /**
     * @brief Returns a copy of a part of the queue, so that long queues need not be copied entirely.
     * @param first Index of the first track.
     * @param count Maximum number of tracks.
     * @return The tracks in that range, shorter or empty if the queue ends before.
     */
    std::vector<Track> queue_slice(std::size_t first, std::size_t count) const;
    /**
     * @brief Returns why playback stopped on the current track, or an empty string if it did not fail. Skipped tracks are
     * not reported.
     * @return The error message.
     */
    std::string error() const;

private:
    net::SubsonicSession &session; ///< Used to build stream URLs, guarded by session_mut.
    std::mutex &session_mut; ///< Guards session.
    const std::function<void()> on_change; ///< Reports changes made by the worker thread.

    // State requested by the callers, guarded by mut.
    mutable std::mutex mut; ///< Guards the requested state below.
    std::vector<Track> queue; ///< Play queue.
    std::size_t queue_index{0}; ///< Position of the current track in queue.
    std::atomic<bool> shuffle_enabled{false}; ///< Shuffle mode, only written while holding mut.
    std::atomic<RepeatMode> repeat_mode{RepeatMode::Off}; ///< What is played again once it ends.
    State wanted_state{State::Stopped}; ///< Requested state, never State::Loading.
    bool load_requested{false}; ///< The current track must be (re)loaded.
    std::optional<float> seek_requested; ///< Requested position in seconds.
    bool quit{false}; ///< The worker thread must exit.
    std::string last_error; ///< Reason why the last track failed.
    int failed_skips{0}; ///< Failed tracks skipped since one was played to its end or requested by the user.

    std::atomic<State> current_state{State::Stopped}; ///< State reported to callers.
    std::atomic<bool> end_of_stream{false}; ///< Set by the audio callback when the track has been played.
    std::atomic<float> wanted_volume{1.0f}; ///< Requested volume, from 0 to 1.
    std::atomic<ma_uint64> position_frames{0}; ///< Playback position in frames.
    std::atomic<ma_uint64> length_frames{0}; ///< Track length in frames, 0 if unknown.
    std::atomic<ma_uint32> sample_rate{0}; ///< In Hz, 0 when no track is loaded.
    /** @brief Wakes the worker. A semaphore lets the audio callback signal it without locking. */
    std::counting_semaphore<> wake{0};

    /**
     * @brief Set by the audio callback on buffer underrun. Silence is played until the worker has buffered enough
     * frames and clears the flag.
     */
    std::atomic<bool> starved{true};
    std::atomic<bool> decoding_finished{false}; ///< All remaining frames are in the buffer.

    ma_pcm_rb buffer{}; ///< Ring buffer of decoded frames, written by the worker and read by the audio callback.

    // Accessed by the worker thread only, with the exception of stream.cancel().
    TrackStream stream; ///< Encoded data of the current track.
    ma_device device{}; ///< Playback device.
    ma_decoder decoder{}; ///< Decoder reading from stream.
    bool device_ready{false}; ///< device is initialized.
    bool decoder_ready{false}; ///< decoder is initialized.
    bool buffer_ready{false}; ///< buffer is initialized.
    std::optional<ma_uint64> pending_seek; ///< Target frame of a seek waiting for data.
    ma_uint64 decoded_frames{0}; ///< Furthest position reached by the decoder, in frames.

    std::thread worker; ///< Thread running run().

    /**
     * @brief Requests that a track be loaded and played. mut must be held.
     * @param index Position in the queue.
     */
    void request_track(std::size_t index);
    /**
     * @brief Shuffles the end of the queue. mut must be held.
     * @param first Index of the first track to shuffle.
     */
    void shuffle_from(std::size_t first);
    /** @brief Requests that playback stop. mut must be held. */
    void request_stop();
    /**
     * @brief Requests the next track. At the end of the queue, requests the first one, or stops if the repeat mode is
     * off. mut must be held.
     */
    void request_next();
    /**
     * @brief Requests the next track after the current one failed, without resuming playback if it is paused. mut must
     * be held.
     * @return false if nothing was requested, because there is no other track or too many failed in a row.
     */
    bool skip_failed_track();

    /** @brief Main loop of the worker thread. */
    void run();
    /**
     * @brief Sets the state reported to callers, and reports the change if there is one. Worker thread only.
     * @param state New state.
     */
    void set_state(State state);
    /** @brief Replaces the loaded track with the requested one. Worker thread only. */
    void load_requested_track();
    /**
     * @brief Opens the stream, decoder, buffer and device for a track. Worker thread only.
     * @param track Track to load.
     * @return Error message, empty on success.
     */
    std::string start_playback(const Track &track);
    /**
     * @brief Determines the length of a track without reading to its end. Worker thread only.
     * @param track Track being loaded.
     * @return Length in frames, 0 if unknown.
     */
    ma_uint64 track_length(const Track &track);
    /**
     * @brief Advances playback towards the requested state. Worker thread only.
     * @return true if it must be called again shortly.
     */
    bool update();
    /**
     * @brief Tells whether the buffer needs no attention for a while. Worker thread only.
     * @return true if playing with at least half of the buffer filled.
     */
    bool has_comfortable_buffer();
    /** @brief Turns a requested seek into a pending one and stops the device. Worker thread only. */
    void take_seek_request();
    /**
     * @brief Tells whether enough data is downloaded to seek without blocking in the decoder, where only a
     * track change or a stop request could interrupt it. Worker thread only.
     * @param frame Target frame.
     * @return true if the seek can be applied.
     */
    bool can_seek_to(ma_uint64 frame) const;
    /** @brief Seeks the decoder and empties the buffer. Worker thread only. */
    void apply_pending_seek();
    /** @brief Fills the buffer without waiting for the network. Worker thread only. */
    void decode_ahead();
    /** @brief Releases the device, buffer, decoder and stream. Worker thread only. */
    void stop_playback();
    /**
     * @brief Repeats the track, or advances the queue. Stops if the connection was lost and no track can be skipped
     * to. Worker thread only.
     */
    void handle_end_of_stream();

    /**
     * @brief Reads encoded data for the decoder, blocking until it is available.
     * @param decoder Decoder whose user data is the TrackStream.
     * @param output Destination.
     * @param size Number of bytes requested.
     * @param[out] bytes_read Number of bytes copied.
     * @return MA_SUCCESS, or MA_AT_END if nothing could be read.
     */
    static ma_result read_callback(ma_decoder *decoder, void *output, size_t size, size_t *bytes_read);
    /**
     * @brief Seeks the stream for the decoder. Seeking relative to the end is refused, as it would wait
     * for the whole download.
     * @param decoder Decoder whose user data is the TrackStream.
     * @param offset Offset relative to @p origin.
     * @param origin Reference point of the offset.
     * @return MA_SUCCESS, MA_NOT_IMPLEMENTED or MA_BAD_SEEK.
     */
    static ma_result seek_callback(ma_decoder *decoder, ma_int64 offset, ma_seek_origin origin);
    /**
     * @brief Copies decoded frames to the device. Runs on the audio thread: must not lock, allocate or decode.
     * @param device Device whose user data is the Player.
     * @param output Destination, already silenced by miniaudio.
     * @param input Unused.
     * @param frame_count Number of frames to write.
     */
    static void data_callback(ma_device *device, void *output, const void *input, ma_uint32 frame_count);
};
}
