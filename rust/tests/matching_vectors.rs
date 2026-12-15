use mdns_avcaps::{AudioCodec, Candidates, Capabilities, VideoCodec};
use std::collections::HashSet;

const VECTORS: &str = include_str!(concat!(
    env!("CARGO_MANIFEST_DIR"),
    "/../test-vectors/matching.tsv"
));

fn labels(field: &str) -> Vec<&str> {
    if field == "-" {
        Vec::new()
    } else {
        field.split(',').collect()
    }
}

fn check_direction(case: &str, direction: &str, candidates: Candidates, video: &str, audio: &str) {
    // Compare the protocol labels in iterator order. The Rust display name
    // for Opus, for example, differs from its label in the vectors.
    let actual_video: Vec<_> = candidates
        .video()
        .map(|codec| match codec {
            VideoCodec::H264 => "H264",
            VideoCodec::H265 => "H265",
            VideoCodec::VP8 => "VP8",
            VideoCodec::VP9 => "VP9",
            VideoCodec::AV1 => "AV1",
            _ => panic!("{case}: unmapped video codec {codec:?}"),
        })
        .collect();
    let actual_audio: Vec<_> = candidates
        .audio()
        .map(|codec| match codec {
            AudioCodec::Opus => "opus",
            AudioCodec::AAC => "AAC",
            AudioCodec::PCM => "PCM",
            AudioCodec::FLAC => "FLAC",
            AudioCodec::MP3 => "MP3",
            AudioCodec::PCMU => "PCMU",
            AudioCodec::PCMA => "PCMA",
            _ => panic!("{case}: unmapped audio codec {codec:?}"),
        })
        .collect();

    assert_eq!(actual_video, labels(video), "{case} {direction} video");
    assert_eq!(actual_audio, labels(audio), "{case} {direction} audio");
    assert_eq!(
        candidates.is_empty(),
        video == "-" && audio == "-",
        "{case} {direction}"
    );
}

#[test]
fn shared_matching_vectors() {
    let mut rows = VECTORS.lines();
    assert_eq!(
        rows.next(),
        Some("case\ta\tb\ta_to_b_video\ta_to_b_audio\tb_to_a_video\tb_to_a_audio")
    );
    let mut cases = HashSet::new();
    for row in rows {
        let columns: Vec<_> = row.split('\t').collect();
        let [case, a, b, ab_video, ab_audio, ba_video, ba_audio] = columns[..] else {
            panic!("expected seven columns in {row:?}");
        };
        assert!(!case.is_empty() && cases.insert(case), "bad case: {case}");

        let a = Capabilities::from_txt_value(a.as_bytes())
            .unwrap_or_else(|err| panic!("{case} A: {err}"));
        let b = Capabilities::from_txt_value(b.as_bytes())
            .unwrap_or_else(|err| panic!("{case} B: {err}"));
        check_direction(case, "A to B", a.match_receiver(&b), ab_video, ab_audio);
        check_direction(case, "B to A", b.match_receiver(&a), ba_video, ba_audio);
    }

    assert_eq!(cases.len(), 41);
    println!(
        "{} matching vectors checked across {} ordered sets",
        cases.len(),
        cases.len() * 4
    );
}
