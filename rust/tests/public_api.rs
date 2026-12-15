use mdns_avcaps::{
    AudioCodec, Candidates, Capabilities, Media, ParseError, Source, TXT_KEY, VideoCodec,
};
use std::{collections::HashSet, fmt::Debug, hash::Hash};

// These positions come from the wire format, independently of the implementation.
const VIDEO: [(VideoCodec, u32, u32, &str); 5] = [
    (VideoCodec::H264, 8, 16, "H264"),
    (VideoCodec::H265, 9, 17, "H265"),
    (VideoCodec::VP8, 10, 18, "VP8"),
    (VideoCodec::VP9, 11, 19, "VP9"),
    (VideoCodec::AV1, 12, 20, "AV1"),
];
const AUDIO: [(AudioCodec, u32, u32, &str); 7] = [
    (AudioCodec::Opus, 24, 32, "Opus"),
    (AudioCodec::AAC, 25, 33, "AAC"),
    (AudioCodec::PCM, 26, 34, "PCM"),
    (AudioCodec::FLAC, 27, 35, "FLAC"),
    (AudioCodec::MP3, 28, 36, "MP3"),
    (AudioCodec::PCMU, 29, 37, "PCMU"),
    (AudioCodec::PCMA, 30, 38, "PCMA"),
];
const SOURCES: [(Source, u32, u64); 4] = [
    (Source::Screen, 4, 0x11),
    (Source::Camera, 5, 0x21),
    (Source::Mic, 6, 0x44),
    (Source::SystemAudio, 7, 0x84),
];

fn check_declaration(caps: Capabilities, expected: u64) {
    let value: [u8; 16] = caps.to_txt_value();
    assert_eq!(caps.bits(), expected);
    assert_eq!(value, format!("{expected:016x}").as_bytes());
    assert_eq!(Capabilities::from_bits(expected), caps);
    assert_eq!(Capabilities::from_txt_value(&value), Ok(caps));

    let has = |bit: u32| expected & (1_u64 << bit) != 0;
    assert_eq!(caps.is_empty(), expected == 0);
    assert_eq!(caps.can_send(Media::Video), has(0));
    assert_eq!(caps.can_recv(Media::Video), has(1));
    assert_eq!(caps.can_send(Media::Audio), has(2));
    assert_eq!(caps.can_recv(Media::Audio), has(3));

    let mut video_send = Vec::new();
    let mut video_recv = Vec::new();
    for (codec, send, recv, _) in VIDEO {
        assert_eq!(caps.can_send_video(codec), has(send));
        assert_eq!(caps.can_recv_video(codec), has(recv));
        if has(send) {
            video_send.push(codec);
        }
        if has(recv) {
            video_recv.push(codec);
        }
    }
    assert_eq!(caps.send_video_codecs().collect::<Vec<_>>(), video_send);
    assert_eq!(caps.recv_video_codecs().collect::<Vec<_>>(), video_recv);

    let mut audio_send = Vec::new();
    let mut audio_recv = Vec::new();
    for (codec, send, recv, _) in AUDIO {
        assert_eq!(caps.can_send_audio(codec), has(send));
        assert_eq!(caps.can_recv_audio(codec), has(recv));
        if has(send) {
            audio_send.push(codec);
        }
        if has(recv) {
            audio_recv.push(codec);
        }
    }
    assert_eq!(caps.send_audio_codecs().collect::<Vec<_>>(), audio_send);
    assert_eq!(caps.recv_audio_codecs().collect::<Vec<_>>(), audio_recv);

    let mut sources = Vec::new();
    for (source, bit, _) in SOURCES {
        assert_eq!(caps.has_source(source), has(bit));
        if has(bit) {
            sources.push(source);
        }
    }
    assert_eq!(caps.iter_sources().collect::<Vec<_>>(), sources);
    assert_eq!(caps.bits(), expected);
    assert_eq!(caps.to_txt_value(), value);
}

#[test]
fn selections_set_only_their_own_bits_and_direction() {
    let empty = Capabilities::new();
    check_declaration(empty.send([Media::Video]), 1);
    check_declaration(empty.recv([Media::Video]), 2);
    check_declaration(empty.send([Media::Audio]), 4);
    check_declaration(empty.recv([Media::Audio]), 8);
    for (source, _, bits) in SOURCES {
        check_declaration(empty.sources([source]), bits);
    }
    for (codec, send, recv, name) in VIDEO {
        assert_eq!(codec.to_string(), name);
        check_declaration(empty.send_video([codec]), 1 | (1 << send));
        check_declaration(empty.recv_video([codec]), 2 | (1 << recv));
    }
    for (codec, send, recv, name) in AUDIO {
        assert_eq!(codec.to_string(), name);
        check_declaration(empty.send_audio([codec]), 4 | (1 << send));
        check_declaration(empty.recv_audio([codec]), 8 | (1 << recv));
    }
}

fn check_input(raw: u64, expected: u64) {
    let caps = Capabilities::from_bits(raw);
    let text = format!("{raw:016X}");
    assert_eq!(Capabilities::from_txt_value(text.as_bytes()), Ok(caps));
    check_declaration(caps, expected);
}

#[test]
fn every_wire_bit_with_and_without_directions() {
    for bit in 0..64 {
        let single = 1_u64 << bit;
        check_input(single, single & 0xf);
        let assigned = matches!(bit, 0..=12 | 16..=20 | 24..=30 | 32..=38);
        let expected = if assigned { single | 0xf } else { 0xf };
        check_input(single | 0xf, expected);
    }
    check_input(u64::MAX, 0x0000_007f_7f1f_1fff);
}

#[test]
fn received_values_keep_only_the_groups_with_directions() {
    // All sources and codecs present, with each combination of direction bits.
    let groups = [0x1f31, 0x1f0002, 0x7f0000c4, 0x7f00000008];
    for directions in 0_u64..16 {
        let mut expected = 0;
        for (bit, group) in groups.into_iter().enumerate() {
            if directions & (1 << bit) != 0 {
                expected |= group;
            }
        }
        check_input(0x0000_007f_7f1f_1ff0 | directions, expected);
    }

    let local = Capabilities::new().sources([Source::Screen, Source::SystemAudio]);
    check_declaration(local, 0x95);
    check_input(0x90, 0);
    check_input(0x10112, 0x10002);
}

#[test]
fn builders_preserve_snapshots_and_combine_by_union() {
    let empty = Capabilities::default();
    assert_eq!(empty, Capabilities::new());
    let unchanged = empty
        .send([])
        .recv([])
        .send_video([])
        .recv_video([])
        .send_audio([])
        .recv_audio([])
        .sources([]);
    check_declaration(unchanged, 0);

    let sources_and_video = empty
        .send_video([VideoCodec::AV1, VideoCodec::H264, VideoCodec::AV1])
        .sources([Source::Mic, Source::Camera, Source::Mic]);
    let camera = sources_and_video.send_audio([AudioCodec::Opus]);
    check_declaration(sources_and_video, 0x1165);
    let selected = VIDEO
        .into_iter()
        .map(|v| v.0)
        .filter(|c| matches!(c, VideoCodec::H264 | VideoCodec::AV1));
    let rebuilt = empty
        .send_audio([AudioCodec::Opus])
        .sources([Source::Camera])
        .sources([Source::Mic])
        .send_video(selected)
        .send_video([VideoCodec::H264]);
    assert_eq!(camera, rebuilt);
    check_declaration(empty.send_video([VideoCodec::H264]), 0x101);
    check_declaration(camera, 0x0100_1165);
    check_declaration(empty, 0);

    let display = empty
        .recv_video([VideoCodec::H265])
        .recv_audio([AudioCodec::Opus])
        .recv_video([VideoCodec::H264, VideoCodec::H265]);
    let none = VIDEO.into_iter().map(|v| v.0).filter(|_| false);
    assert_eq!(display.send_video(none), display);
    assert_eq!(
        display,
        empty
            .recv_video([VideoCodec::H264, VideoCodec::H265])
            .recv_audio([AudioCodec::Opus])
    );
    check_declaration(display, 0x0001_0003_000a);
}

#[test]
fn value_bytes_are_independent_of_key_and_input_storage() {
    assert_eq!(TXT_KEY, "caps");
    assert_eq!(
        Capabilities::from_txt_value(b"caps=000000010003000a"),
        Err(ParseError::InvalidLength)
    );
    let mut input = *b"000000010003000A";
    let display = Capabilities::from_txt_value(&input).unwrap();
    input.fill(0);
    assert_eq!(
        Capabilities::from_txt_value(&input),
        Err(ParseError::InvalidHex)
    );
    assert_eq!(display.to_txt_value(), *b"000000010003000a");
}

#[test]
fn public_traits_and_normalized_identity() {
    fn value<T: Debug + Copy + Eq + Hash>() {}
    fn error<T: core::error::Error + Copy + Eq>() {}
    value::<Capabilities>();
    value::<Candidates>();
    value::<Media>();
    value::<Source>();
    value::<AudioCodec>();
    value::<VideoCodec>();
    error::<ParseError>();
    let a = Capabilities::from_bits(0x0100_1165);
    let b = Capabilities::from_bits(0x8000_0000_0100_1165);
    assert_eq!(a, b);
    assert_eq!(HashSet::from([a, b]).len(), 1);
    assert!(format!("{a:?}").contains("0x0000000001001165"));
    let length = ParseError::InvalidLength.to_string();
    let hex = ParseError::InvalidHex.to_string();
    assert!(!length.is_empty() && !hex.is_empty());
    assert_ne!(length, hex);
}

#[test]
fn each_family_matches_only_in_its_advertised_direction() {
    let empty = Capabilities::new();
    for (codec, ..) in VIDEO {
        let sender = empty.send_video([codec]);
        let receiver = empty.recv_video([codec]);
        let candidates = sender.match_receiver(&receiver);
        assert!(!candidates.is_empty());
        assert!(candidates.video().eq([codec]));
        assert_eq!(candidates.audio().next(), None);
        assert!(receiver.match_receiver(&sender).is_empty());
    }
    for (codec, ..) in AUDIO {
        let sender = empty.send_audio([codec]);
        let receiver = empty.recv_audio([codec]);
        let candidates = sender.match_receiver(&receiver);
        assert!(!candidates.is_empty());
        assert_eq!(candidates.video().next(), None);
        assert!(candidates.audio().eq([codec]));
        assert!(receiver.match_receiver(&sender).is_empty());
    }
}

#[test]
fn matches_are_ordered_by_family_and_independent_of_sources() {
    let a = Capabilities::new()
        .send_video([
            VideoCodec::AV1,
            VideoCodec::H264,
            VideoCodec::VP8,
            VideoCodec::AV1,
        ])
        .send_audio([AudioCodec::PCMA, AudioCodec::Opus])
        .recv_audio([AudioCodec::AAC]);
    let b = Capabilities::new()
        .recv_video([VideoCodec::AV1, VideoCodec::VP9, VideoCodec::H264])
        .recv_audio([AudioCodec::Opus, AudioCodec::PCMA])
        .send_audio([AudioCodec::AAC, AudioCodec::Opus]);

    let forward = a.match_receiver(&b);
    assert!(forward.video().eq([VideoCodec::H264, VideoCodec::AV1]));
    assert!(forward.audio().eq([AudioCodec::Opus, AudioCodec::PCMA]));
    let reverse = b.match_receiver(&a);
    assert_eq!(reverse.video().next(), None);
    assert!(reverse.audio().eq([AudioCodec::AAC]));

    let with_sources = a.sources([Source::Camera, Source::Mic]);
    assert_eq!(with_sources.match_receiver(&b), forward);
    assert_eq!(b.match_receiver(&with_sources), reverse);
    assert_ne!(forward, reverse);
}

#[test]
fn directions_and_unusable_bits_cannot_create_candidates() {
    let sender = Capabilities::new()
        .send_video([VideoCodec::H264])
        .send_audio([AudioCodec::Opus]);
    let receiver = Capabilities::new()
        .recv_video([VideoCodec::H264])
        .recv_audio([AudioCodec::Opus]);
    let directions = Capabilities::new().recv([Media::Video, Media::Audio]);
    let sources = Capabilities::new().sources([Source::Screen, Source::SystemAudio]);
    assert!(sender.match_receiver(&directions).is_empty());
    assert!(sources.match_receiver(&receiver).is_empty());
    assert!(Capabilities::new().match_receiver(&receiver).is_empty());
    assert!(sender.match_receiver(&Capabilities::new()).is_empty());

    // The video send bit and audio receive bit are missing. The other
    // direction for each medium still has a complete declaration.
    let partial = Capabilities::from_bits(0x0000_0001_0101_0106);
    let to_partial = sender.match_receiver(&partial);
    assert!(to_partial.video().eq([VideoCodec::H264]));
    assert_eq!(to_partial.audio().next(), None);
    let from_partial = partial.match_receiver(&receiver);
    assert_eq!(from_partial.video().next(), None);
    assert!(from_partial.audio().eq([AudioCodec::Opus]));

    // Matching reserved positions in both media carry no claims.
    let reserved_send = Capabilities::from_bits(0x0000_0000_8000_4005);
    let reserved_recv = Capabilities::from_bits(0x0000_0080_0040_000a);
    let result = reserved_send.match_receiver(&reserved_recv);
    assert!(result.is_empty());
    assert_eq!(result.video().next(), None);
    assert_eq!(result.audio().next(), None);
}
