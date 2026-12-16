/**
 * @file mdns_avcaps.hpp
 * @brief C++11 value types and range-based iteration for mdns-avcaps.
 *
 * Compile mdns_avcaps.c as C99 and link its object file with your C++ code.
 * The wrapper needs no C++ standard library headers, heap, exceptions or
 * RTTI. The C core owns the wire format, normalization and matching rules.
 *
 * @code{.cpp}
 * using namespace mdns_avcaps;
 * Capabilities camera;
 * const Status status = Builder{}
 *     .add_source(Source::Camera)
 *     .add_source(Source::Mic)
 *     .add_send_video(VideoCodec::H264)
 *     .add_send_video(VideoCodec::AV1)
 *     .add_send_audio(AudioCodec::Opus)
 *     .build(camera);
 * @endcode
 *
 * Check status before using camera. A failed build leaves it unchanged.
 * Individual Capabilities::add_* calls return Status immediately.
 *
 * Each range and iterator owns a snapshot. You can iterate over a temporary
 * match or keep its iterators after the endpoints change. Compare iterators
 * from the same range. Dereference and increment only before the end.
 */
#ifndef MDNS_AVCAPS_HPP
#define MDNS_AVCAPS_HPP

#include "mdns_avcaps.h"

namespace mdns_avcaps {

/** Status values preserve each result of the C API. */
enum class Status : uint8_t {
    Ok              = MDNS_AVCAPS_OK,
    InvalidArgument = MDNS_AVCAPS_INVALID_ARGUMENT,
    InvalidLength   = MDNS_AVCAPS_INVALID_LENGTH,
    InvalidHex      = MDNS_AVCAPS_INVALID_HEX
};

/** A direction can be declared for a medium without listing any codecs. */
enum class Media : uint8_t {
    Video = MDNS_AVCAPS_MEDIA_VIDEO,
    Audio = MDNS_AVCAPS_MEDIA_AUDIO
};

/** Sources describe what the advertiser can offer for sending. */
enum class Source : uint8_t {
    Screen      = MDNS_AVCAPS_SOURCE_SCREEN,
    Camera      = MDNS_AVCAPS_SOURCE_CAMERA,
    Mic         = MDNS_AVCAPS_SOURCE_MIC,
    SystemAudio = MDNS_AVCAPS_SOURCE_SYSTEM_AUDIO
};

/** Video codec family. The application negotiates the profile and level. */
enum class VideoCodec : uint8_t {
    H264 = MDNS_AVCAPS_VIDEO_H264,
    H265 = MDNS_AVCAPS_VIDEO_H265,
    VP8  = MDNS_AVCAPS_VIDEO_VP8,
    VP9  = MDNS_AVCAPS_VIDEO_VP9,
    AV1  = MDNS_AVCAPS_VIDEO_AV1
};

/** Audio codec family. Sample rate and channel layout are negotiated later. */
enum class AudioCodec : uint8_t {
    Opus = MDNS_AVCAPS_AUDIO_OPUS,
    AAC  = MDNS_AVCAPS_AUDIO_AAC,
    PCM  = MDNS_AVCAPS_AUDIO_PCM,
    FLAC = MDNS_AVCAPS_AUDIO_FLAC,
    MP3  = MDNS_AVCAPS_AUDIO_MP3,
    PCMU = MDNS_AVCAPS_AUDIO_PCMU,
    PCMA = MDNS_AVCAPS_AUDIO_PCMA
};

/** The public bytes array holds the 16 value bytes without a trailing NUL. */
using TxtValue = mdns_avcaps_txt_t;

/**
 * @name Identifiers known to the C core
 *
 * Start at zero. A past-the-end index returns false and preserves out.
 * Positions follow protocol bit order and convey no preference.
 * @{
 */
inline bool video_codec_at(size_t index, VideoCodec& out) noexcept {
    mdns_avcaps_video_codec_t id;
    if (!mdns_avcaps_video_codec_at(index, &id)) {
        return false;
    }
    out = static_cast<VideoCodec>(id);
    return true;
}

inline bool audio_codec_at(size_t index, AudioCodec& out) noexcept {
    mdns_avcaps_audio_codec_t id;
    if (!mdns_avcaps_audio_codec_at(index, &id)) {
        return false;
    }
    out = static_cast<AudioCodec>(id);
    return true;
}

inline bool source_at(size_t index, Source& out) noexcept {
    mdns_avcaps_source_t id;
    if (!mdns_avcaps_source_at(index, &id)) {
        return false;
    }
    out = static_cast<Source>(id);
    return true;
}
/** @} */

namespace detail {

// Both the range and its iterators own a snapshot. A loop over the result
// of sender.match_receiver(receiver).video() can outlive the temporary match.
template<class Owner, class Item, bool (*At)(size_t, Item&),
         bool (Owner::*Has)(Item) const>
class Range {
public:
    explicit Range(const Owner& owner) noexcept : snapshot_(owner) {}

    // Minimal C++11 range-for iterator. Compare within the same range.
    class Iterator {
    public:
        Iterator() noexcept : snapshot_{}, next_(0), current_{} {}

        explicit Iterator(const Owner& owner) noexcept
            : snapshot_(owner), next_(0), current_{} {
            advance();
        }

        Item operator*() const noexcept { return current_; }

        Iterator& operator++() noexcept {
            advance();
            return *this;
        }

        bool operator==(const Iterator& other) const noexcept {
            return next_ == other.next_;
        }

        bool operator!=(const Iterator& other) const noexcept {
            return !(*this == other);
        }

    private:
        void advance() noexcept {
            while (At(next_, current_)) {
                ++next_;
                if ((snapshot_.*Has)(current_)) {
                    return;
                }
            }
            // A live iterator is one position ahead of its current item.
            // This leaves zero available for the end position.
            next_ = 0;
        }

        Owner snapshot_;
        size_t next_;
        Item current_;
    };

    Iterator begin() const noexcept { return Iterator(snapshot_); }
    Iterator end() const noexcept { return Iterator(); }

private:
    Owner snapshot_;
};

} // namespace detail

/**
 * Codec families shared in one direction. Applications choose among the
 * candidates and negotiate the actual media parameters. A default instance
 * is empty. An empty result still permits a connection attempt.
 */
class Candidates {
public:
    constexpr Candidates() noexcept : value_{} {}

    bool is_empty() const noexcept {
        return mdns_avcaps_candidates_is_empty(value_);
    }

    bool has_video(VideoCodec codec) const noexcept {
        return mdns_avcaps_candidates_has_video(
            value_, static_cast<mdns_avcaps_video_codec_t>(codec));
    }

    bool has_audio(AudioCodec codec) const noexcept {
        return mdns_avcaps_candidates_has_audio(
            value_, static_cast<mdns_avcaps_audio_codec_t>(codec));
    }

    using VideoRange = detail::Range<Candidates, VideoCodec,
                                     video_codec_at, &Candidates::has_video>;
    using AudioRange = detail::Range<Candidates, AudioCodec,
                                     audio_codec_at, &Candidates::has_audio>;

    /** Each common family appears once in protocol bit order. */
    VideoRange video() const noexcept { return VideoRange(*this); }
    AudioRange audio() const noexcept { return AudioRange(*this); }

private:
    friend class Capabilities;

    explicit Candidates(mdns_avcaps_candidates_t value) noexcept
        : value_(value) {}

    mdns_avcaps_candidates_t value_;
};

/**
 * An advertiser's declaration. Default construction creates an empty value.
 * Copies are independent of the original. A direction alone is a claim.
 * An omitted capability is unspecified. The application controls disclosure
 * and service discovery.
 */
class Capabilities {
public:
    constexpr Capabilities() noexcept : value_{} {}

    /** Drop reserved bits and claims that lack their required direction. */
    static Capabilities from_bits(uint64_t bits) noexcept {
        Capabilities result;
        result.value_ = mdns_avcaps_from_bits(bits);
        return result;
    }

    uint64_t bits() const noexcept { return mdns_avcaps_bits(&value_); }

    /** Encode only the lowercase hexadecimal digits of the TXT value. */
    TxtValue to_txt_value() const noexcept {
        return mdns_avcaps_to_txt_value(&value_);
    }

    /**
     * Pass the value bytes of the first matching key in wire order. The
     * buffer must be readable for length bytes and may be reused on return.
     * Only Status::Ok replaces out. On a complete update with a missing,
     * bare or malformed property, discard the previous declaration and
     * keep the service available.
     *
     * A null data pointer with nonzero length gives InvalidArgument.
     * Otherwise, lengths other than 16 give InvalidLength, even (nullptr, 0).
     * For 16 readable bytes, any non-hex digit gives InvalidHex. A valid
     * all-zero declaration succeeds and clears the previous claims.
     */
    static Status from_txt_value(const uint8_t* data, size_t length,
                                 Capabilities& out) noexcept {
        return static_cast<Status>(
            mdns_avcaps_from_txt_value(data, length, &out.value_));
    }

    /** Parse all 16 bytes. A non-hex byte gives InvalidHex and preserves out. */
    static Status from_txt_value(const TxtValue& txt,
                                 Capabilities& out) noexcept {
        return from_txt_value(txt.bytes, sizeof(txt.bytes), out);
    }

    /**
     * @name Add one local claim
     *
     * Each call reports its own status. Repeated additions succeed.
     * Invalid identifiers leave this declaration unchanged. Validate wider
     * integers before converting them to a byte-sized enum. Use Builder to
     * commit several additions together.
     * @{
     */
    Status add_send(Media media) noexcept {
        return static_cast<Status>(mdns_avcaps_add_send(
            &value_, static_cast<mdns_avcaps_media_t>(media)));
    }

    Status add_recv(Media media) noexcept {
        return static_cast<Status>(mdns_avcaps_add_recv(
            &value_, static_cast<mdns_avcaps_media_t>(media)));
    }

    /** Each codec also declares its corresponding media direction. */
    Status add_send_video(VideoCodec codec) noexcept {
        return static_cast<Status>(mdns_avcaps_add_send_video(
            &value_, static_cast<mdns_avcaps_video_codec_t>(codec)));
    }

    Status add_recv_video(VideoCodec codec) noexcept {
        return static_cast<Status>(mdns_avcaps_add_recv_video(
            &value_, static_cast<mdns_avcaps_video_codec_t>(codec)));
    }

    Status add_send_audio(AudioCodec codec) noexcept {
        return static_cast<Status>(mdns_avcaps_add_send_audio(
            &value_, static_cast<mdns_avcaps_audio_codec_t>(codec)));
    }

    Status add_recv_audio(AudioCodec codec) noexcept {
        return static_cast<Status>(mdns_avcaps_add_recv_audio(
            &value_, static_cast<mdns_avcaps_audio_codec_t>(codec)));
    }

    /** Add the source and its send direction without choosing a codec. */
    Status add_source(Source source) noexcept {
        return static_cast<Status>(mdns_avcaps_add_source(
            &value_, static_cast<mdns_avcaps_source_t>(source)));
    }
    /** @} */

    /**
     * @name Inspect the declaration
     *
     * Direction queries can succeed without a listed codec. Membership
     * queries return false for unknown or unadvertised identifiers.
     * @{
     */
    bool is_empty() const noexcept {
        return mdns_avcaps_is_empty(&value_);
    }

    bool can_send(Media media) const noexcept {
        return mdns_avcaps_can_send(
            &value_, static_cast<mdns_avcaps_media_t>(media));
    }

    bool can_recv(Media media) const noexcept {
        return mdns_avcaps_can_recv(
            &value_, static_cast<mdns_avcaps_media_t>(media));
    }

    bool can_send_video(VideoCodec codec) const noexcept {
        return mdns_avcaps_can_send_video(
            &value_, static_cast<mdns_avcaps_video_codec_t>(codec));
    }

    bool can_recv_video(VideoCodec codec) const noexcept {
        return mdns_avcaps_can_recv_video(
            &value_, static_cast<mdns_avcaps_video_codec_t>(codec));
    }

    bool can_send_audio(AudioCodec codec) const noexcept {
        return mdns_avcaps_can_send_audio(
            &value_, static_cast<mdns_avcaps_audio_codec_t>(codec));
    }

    bool can_recv_audio(AudioCodec codec) const noexcept {
        return mdns_avcaps_can_recv_audio(
            &value_, static_cast<mdns_avcaps_audio_codec_t>(codec));
    }

    bool has_source(Source source) const noexcept {
        return mdns_avcaps_has_source(
            &value_, static_cast<mdns_avcaps_source_t>(source));
    }
    /** @} */

    /**
     * Match this sender against one receiver. Swap the objects to check
     * the reverse direction. Sources never filter common codec families.
     */
    Candidates match_receiver(const Capabilities& receiver) const noexcept {
        return Candidates(
            mdns_avcaps_match_receiver(&value_, &receiver.value_));
    }

    using SendVideoRange = detail::Range<Capabilities, VideoCodec,
        video_codec_at, &Capabilities::can_send_video>;
    using RecvVideoRange = detail::Range<Capabilities, VideoCodec,
        video_codec_at, &Capabilities::can_recv_video>;
    using SendAudioRange = detail::Range<Capabilities, AudioCodec,
        audio_codec_at, &Capabilities::can_send_audio>;
    using RecvAudioRange = detail::Range<Capabilities, AudioCodec,
        audio_codec_at, &Capabilities::can_recv_audio>;
    using SourceRange = detail::Range<Capabilities, Source,
        source_at, &Capabilities::has_source>;

    /**
     * @name Enumerate a snapshot in protocol bit order
     *
     * Subsequent edits to the declaration leave existing ranges unchanged.
     * Each range supports C++11 range-based for loops. Iteration order
     * expresses no preference.
     * @{
     */
    SendVideoRange send_video_codecs() const noexcept {
        return SendVideoRange(*this);
    }

    RecvVideoRange recv_video_codecs() const noexcept {
        return RecvVideoRange(*this);
    }

    SendAudioRange send_audio_codecs() const noexcept {
        return SendAudioRange(*this);
    }

    RecvAudioRange recv_audio_codecs() const noexcept {
        return RecvAudioRange(*this);
    }

    SourceRange sources() const noexcept { return SourceRange(*this); }
    /** @} */

private:
    mdns_avcaps_t value_;
};

/**
 * Build a replacement declaration starting from an empty value.
 * The first failed addition stops the chain. Later additions do nothing.
 * Only a successful build replaces the caller's declaration. Start a new
 * builder to retry. A named builder owns its state and can be copied.
 * Each add method returns a reference to this builder. Finish a temporary
 * chain in the same expression or keep the builder by value.
 */
class Builder {
public:
    Builder& add_send(Media media) noexcept {
        if (status_ == Status::Ok) {
            status_ = pending_.add_send(media);
        }
        return *this;
    }

    Builder& add_recv(Media media) noexcept {
        if (status_ == Status::Ok) {
            status_ = pending_.add_recv(media);
        }
        return *this;
    }

    Builder& add_send_video(VideoCodec codec) noexcept {
        if (status_ == Status::Ok) {
            status_ = pending_.add_send_video(codec);
        }
        return *this;
    }

    Builder& add_recv_video(VideoCodec codec) noexcept {
        if (status_ == Status::Ok) {
            status_ = pending_.add_recv_video(codec);
        }
        return *this;
    }

    Builder& add_send_audio(AudioCodec codec) noexcept {
        if (status_ == Status::Ok) {
            status_ = pending_.add_send_audio(codec);
        }
        return *this;
    }

    Builder& add_recv_audio(AudioCodec codec) noexcept {
        if (status_ == Status::Ok) {
            status_ = pending_.add_recv_audio(codec);
        }
        return *this;
    }

    Builder& add_source(Source source) noexcept {
        if (status_ == Status::Ok) {
            status_ = pending_.add_source(source);
        }
        return *this;
    }

    /** Copy the completed declaration to out on success and return status. */
    Status build(Capabilities& out) const noexcept {
        if (status_ == Status::Ok) {
            out = pending_;
        }
        return status_;
    }

private:
    Capabilities pending_;
    Status status_ = Status::Ok;
};

} // namespace mdns_avcaps

#endif /* MDNS_AVCAPS_HPP */
