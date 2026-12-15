#![no_std]
#![forbid(unsafe_code)]
#![deny(missing_docs)]
#![doc = include_str!("../README.md")]

use core::fmt;

mod txt;

pub use txt::{ParseError, TXT_KEY};

const VIDEO_SEND: u64 = 1 << 0;
const VIDEO_RECV: u64 = 1 << 1;
const AUDIO_SEND: u64 = 1 << 2;
const AUDIO_RECV: u64 = 1 << 3;

const SCREEN: u64 = 1 << 4;
const CAMERA: u64 = 1 << 5;
const MIC: u64 = 1 << 6;
const SYSTEM_AUDIO: u64 = 1 << 7;

// Each codec's receive bit is one byte above its send bit.
const VIDEO_SEND_CODECS: u64 = 0x1f << 8;
const AUDIO_SEND_CODECS: u64 = 0x7f << 24;
const RECV_OFFSET: u32 = 8;

/// A medium for which the advertiser can declare a direction.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum Media {
    /// Video, including screen content.
    Video,
    /// Audio, including system playback.
    Audio,
}

impl Media {
    fn send_mask(self) -> u64 {
        match self {
            Self::Video => VIDEO_SEND,
            Self::Audio => AUDIO_SEND,
        }
    }

    fn recv_mask(self) -> u64 {
        match self {
            Self::Video => VIDEO_RECV,
            Self::Audio => AUDIO_RECV,
        }
    }
}

/// A source the advertiser can offer for sending.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[non_exhaustive]
pub enum Source {
    /// A screen or an individual window.
    Screen,
    /// Video from a camera.
    Camera,
    /// Audio from a microphone.
    Mic,
    /// System playback, including sound from a single application.
    SystemAudio,
}

impl Source {
    const ALL: [Self; 4] = [Self::Screen, Self::Camera, Self::Mic, Self::SystemAudio];

    fn mask(self) -> u64 {
        match self {
            Self::Screen => SCREEN,
            Self::Camera => CAMERA,
            Self::Mic => MIC,
            Self::SystemAudio => SYSTEM_AUDIO,
        }
    }

    fn media(self) -> Media {
        match self {
            Self::Screen | Self::Camera => Media::Video,
            Self::Mic | Self::SystemAudio => Media::Audio,
        }
    }
}

/// A video codec family, independent of profile or level.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[non_exhaustive]
pub enum VideoCodec {
    /// H.264 (AVC).
    H264,
    /// H.265 (HEVC).
    H265,
    /// VP8.
    VP8,
    /// VP9.
    VP9,
    /// AV1.
    AV1,
}

impl VideoCodec {
    const ALL: [Self; 5] = [Self::H264, Self::H265, Self::VP8, Self::VP9, Self::AV1];

    fn send_mask(self) -> u64 {
        match self {
            Self::H264 => 1 << 8,
            Self::H265 => 1 << 9,
            Self::VP8 => 1 << 10,
            Self::VP9 => 1 << 11,
            Self::AV1 => 1 << 12,
        }
    }

    fn recv_mask(self) -> u64 {
        self.send_mask() << RECV_OFFSET
    }
}

impl fmt::Display for VideoCodec {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(match self {
            Self::H264 => "H264",
            Self::H265 => "H265",
            Self::VP8 => "VP8",
            Self::VP9 => "VP9",
            Self::AV1 => "AV1",
        })
    }
}

/// An audio codec family, independent of sample rate or channel layout.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[non_exhaustive]
pub enum AudioCodec {
    /// Opus.
    Opus,
    /// Advanced Audio Coding.
    AAC,
    /// Pulse-code modulation.
    PCM,
    /// Free Lossless Audio Codec.
    FLAC,
    /// MPEG Audio Layer III.
    MP3,
    /// G.711 mu-law.
    PCMU,
    /// G.711 A-law.
    PCMA,
}

impl AudioCodec {
    const ALL: [Self; 7] = [
        Self::Opus,
        Self::AAC,
        Self::PCM,
        Self::FLAC,
        Self::MP3,
        Self::PCMU,
        Self::PCMA,
    ];

    fn send_mask(self) -> u64 {
        match self {
            Self::Opus => 1 << 24,
            Self::AAC => 1 << 25,
            Self::PCM => 1 << 26,
            Self::FLAC => 1 << 27,
            Self::MP3 => 1 << 28,
            Self::PCMU => 1 << 29,
            Self::PCMA => 1 << 30,
        }
    }

    fn recv_mask(self) -> u64 {
        self.send_mask() << RECV_OFFSET
    }
}

impl fmt::Display for AudioCodec {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(match self {
            Self::Opus => "Opus",
            Self::AAC => "AAC",
            Self::PCM => "PCM",
            Self::FLAC => "FLAC",
            Self::MP3 => "MP3",
            Self::PCMU => "PCMU",
            Self::PCMA => "PCMA",
        })
    }
}

/// One normalized declaration, from the advertiser's perspective.
///
/// Builders return a new value with the selections added. Duplicates and
/// empty iterators leave the declaration unchanged. To withdraw a claim,
/// rebuild from [`Self::new`] with the selections to keep.
///
/// A capability omitted from this declaration may still be supported.
/// Iterators yield each selection once in ascending bit order, without
/// implying a preference. Sources and codecs are independent claims.
#[derive(Clone, Copy, PartialEq, Eq, Hash, Default)]
pub struct Capabilities {
    bits: u64,
}

impl fmt::Debug for Capabilities {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Capabilities")
            .field("bits", &format_args!("{:#018x}", self.bits))
            .finish()
    }
}

impl Capabilities {
    /// Creates an empty declaration, equivalent to [`Self::default`].
    pub fn new() -> Self {
        Self::default()
    }

    /// Adds send directions without selecting codecs or sources.
    #[must_use]
    pub fn send(mut self, media: impl IntoIterator<Item = Media>) -> Self {
        for medium in media {
            self.bits |= medium.send_mask();
        }
        self
    }

    /// Adds receive directions without selecting codecs.
    #[must_use]
    pub fn recv(mut self, media: impl IntoIterator<Item = Media>) -> Self {
        for medium in media {
            self.bits |= medium.recv_mask();
        }
        self
    }

    /// Adds video codecs for sending. Any selection sets the video send bit.
    #[must_use]
    pub fn send_video(mut self, codecs: impl IntoIterator<Item = VideoCodec>) -> Self {
        for codec in codecs {
            self.bits |= VIDEO_SEND | codec.send_mask();
        }
        self
    }

    /// Adds video codecs for receiving. Any selection sets the video receive bit.
    #[must_use]
    pub fn recv_video(mut self, codecs: impl IntoIterator<Item = VideoCodec>) -> Self {
        for codec in codecs {
            self.bits |= VIDEO_RECV | codec.recv_mask();
        }
        self
    }

    /// Adds audio codecs for sending. Any selection sets the audio send bit.
    #[must_use]
    pub fn send_audio(mut self, codecs: impl IntoIterator<Item = AudioCodec>) -> Self {
        for codec in codecs {
            self.bits |= AUDIO_SEND | codec.send_mask();
        }
        self
    }

    /// Adds audio codecs for receiving. Any selection sets the audio receive bit.
    #[must_use]
    pub fn recv_audio(mut self, codecs: impl IntoIterator<Item = AudioCodec>) -> Self {
        for codec in codecs {
            self.bits |= AUDIO_RECV | codec.recv_mask();
        }
        self
    }

    /// Adds each source and its send direction without selecting a codec.
    #[must_use]
    pub fn sources(mut self, sources: impl IntoIterator<Item = Source>) -> Self {
        for source in sources {
            self.bits |= source.mask() | source.media().send_mask();
        }
        self
    }

    /// Reads an external bit pattern, discarding reserved bits and any
    /// codecs or sources whose direction is missing. Never adds a direction.
    pub fn from_bits(bits: u64) -> Self {
        let mut allowed = VIDEO_SEND | VIDEO_RECV | AUDIO_SEND | AUDIO_RECV;
        if bits & VIDEO_SEND != 0 {
            allowed |= SCREEN | CAMERA | VIDEO_SEND_CODECS;
        }
        if bits & VIDEO_RECV != 0 {
            allowed |= VIDEO_SEND_CODECS << RECV_OFFSET;
        }
        if bits & AUDIO_SEND != 0 {
            allowed |= MIC | SYSTEM_AUDIO | AUDIO_SEND_CODECS;
        }
        if bits & AUDIO_RECV != 0 {
            allowed |= AUDIO_SEND_CODECS << RECV_OFFSET;
        }
        Self {
            bits: bits & allowed,
        }
    }

    /// Returns the normalized declaration as an integer. Bit 0 is the least significant bit.
    pub fn bits(&self) -> u64 {
        self.bits
    }

    /// Returns true if no claims remain. A direction alone is a claim.
    pub fn is_empty(&self) -> bool {
        self.bits == 0
    }

    /// Returns whether sending this medium is declared, even without codecs.
    pub fn can_send(&self, media: Media) -> bool {
        self.bits & media.send_mask() != 0
    }

    /// Returns whether receiving this medium is declared, even without codecs.
    pub fn can_recv(&self, media: Media) -> bool {
        self.bits & media.recv_mask() != 0
    }

    /// Returns whether this video codec is listed for sending.
    pub fn can_send_video(&self, codec: VideoCodec) -> bool {
        self.bits & codec.send_mask() != 0
    }

    /// Returns whether this video codec is listed for receiving.
    pub fn can_recv_video(&self, codec: VideoCodec) -> bool {
        self.bits & codec.recv_mask() != 0
    }

    /// Returns whether this audio codec is listed for sending.
    pub fn can_send_audio(&self, codec: AudioCodec) -> bool {
        self.bits & codec.send_mask() != 0
    }

    /// Returns whether this audio codec is listed for receiving.
    pub fn can_recv_audio(&self, codec: AudioCodec) -> bool {
        self.bits & codec.recv_mask() != 0
    }

    /// Returns whether the advertiser offers this source for sending.
    pub fn has_source(&self, source: Source) -> bool {
        self.bits & source.mask() != 0
    }

    /// Iterates over the declared video send codecs in bit order.
    pub fn send_video_codecs(&self) -> impl Iterator<Item = VideoCodec> {
        VideoCodec::ALL
            .into_iter()
            .filter(|&codec| self.can_send_video(codec))
    }

    /// Iterates over the declared video receive codecs in bit order.
    pub fn recv_video_codecs(&self) -> impl Iterator<Item = VideoCodec> {
        VideoCodec::ALL
            .into_iter()
            .filter(|&codec| self.can_recv_video(codec))
    }

    /// Iterates over the declared audio send codecs in bit order.
    pub fn send_audio_codecs(&self) -> impl Iterator<Item = AudioCodec> {
        AudioCodec::ALL
            .into_iter()
            .filter(|&codec| self.can_send_audio(codec))
    }

    /// Iterates over the declared audio receive codecs in bit order.
    pub fn recv_audio_codecs(&self) -> impl Iterator<Item = AudioCodec> {
        AudioCodec::ALL
            .into_iter()
            .filter(|&codec| self.can_recv_audio(codec))
    }

    /// Iterates over the declared sources in bit order.
    pub fn iter_sources(&self) -> impl Iterator<Item = Source> {
        Source::ALL
            .into_iter()
            .filter(|&source| self.has_source(source))
    }

    /// Intersects this declaration's send codecs with `receiver`'s receive codecs.
    ///
    /// Video and audio are matched independently. A direction without codecs
    /// contributes no candidates. Sources have no effect on the result.
    /// Call `receiver.match_receiver(self)` to check the reverse direction.
    #[must_use]
    pub fn match_receiver(&self, receiver: &Self) -> Candidates {
        // Both declarations already exclude codecs without a direction.
        // Align the receive fields with the corresponding send fields.
        let sending = self.bits & (VIDEO_SEND_CODECS | AUDIO_SEND_CODECS);
        let receiving = receiver.bits >> RECV_OFFSET;
        Candidates {
            codecs: sending & receiving,
        }
    }
}

/// Codec families shared by a sender and a receiver in one direction.
///
/// [`Capabilities::match_receiver`] returns an owned result. Each iterator
/// yields every common family once in ascending bit order. This order implies
/// no preference. The application selects codecs and negotiates parameters.
#[derive(Clone, Copy, PartialEq, Eq, Hash)]
pub struct Candidates {
    codecs: u64,
}

impl Candidates {
    /// Iterates over the common video codec families.
    pub fn video(&self) -> impl Iterator<Item = VideoCodec> {
        VideoCodec::ALL
            .into_iter()
            .filter(|codec| self.codecs & codec.send_mask() != 0)
    }

    /// Iterates over the common audio codec families.
    pub fn audio(&self) -> impl Iterator<Item = AudioCodec> {
        AudioCodec::ALL
            .into_iter()
            .filter(|codec| self.codecs & codec.send_mask() != 0)
    }

    /// Returns true if neither medium has a common advertised codec.
    /// An empty result still allows the application to try connecting.
    pub fn is_empty(&self) -> bool {
        self.codecs == 0
    }
}

impl fmt::Debug for Candidates {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str("Candidates { video: ")?;
        f.debug_list().entries(self.video()).finish()?;
        f.write_str(", audio: ")?;
        f.debug_list().entries(self.audio()).finish()?;
        f.write_str(" }")
    }
}
