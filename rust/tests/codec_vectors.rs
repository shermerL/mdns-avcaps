use mdns_avcaps::{Capabilities, ParseError};
use std::collections::HashSet;

const VECTORS: &str = include_str!(concat!(
    env!("CARGO_MANIFEST_DIR"),
    "/../test-vectors/codec.tsv"
));

#[test]
fn shared_codec_vectors() {
    let mut rows = VECTORS.lines();
    assert_eq!(rows.next(), Some("case\tinput_hex\tstatus\texpected"));
    let mut cases = HashSet::new();
    let (mut valid, mut wrong_length, mut invalid_hex) = (0, 0, 0);

    for row in rows {
        let columns: Vec<_> = row.split('\t').collect();
        let [case, input_hex, status, expected] = columns[..] else {
            panic!("expected four columns in {row:?}");
        };
        assert!(!case.is_empty() && cases.insert(case), "bad case: {case}");

        // input_hex represents the original bytes, including NUL and invalid UTF-8.
        assert!(input_hex.bytes().all(|b| b.is_ascii_hexdigit()), "{case}");
        assert_eq!(input_hex.len() % 2, 0, "{case}");
        let input: Vec<_> = (0..input_hex.len())
            .step_by(2)
            .map(|i| u8::from_str_radix(&input_hex[i..i + 2], 16).unwrap())
            .collect();

        let result = Capabilities::from_txt_value(&input);
        match status {
            "ok" => {
                let caps = result.unwrap_or_else(|err| panic!("{case}: {err}"));
                let raw = u64::from_str_radix(std::str::from_utf8(&input).unwrap(), 16).unwrap();
                let bits = u64::from_str_radix(expected, 16).unwrap();
                assert_eq!(caps.bits(), bits, "{case}");
                assert_eq!(Capabilities::from_bits(raw), caps, "{case}");
                let value: [u8; 16] = caps.to_txt_value();
                assert_eq!(value, expected.as_bytes(), "{case}");
                let decoded = Capabilities::from_txt_value(&value).unwrap();
                assert_eq!(decoded, caps, "{case}");
                assert_eq!(decoded.to_txt_value(), value, "{case}");
                valid += 1;
            }
            "invalid" => {
                assert_eq!(expected, "-", "{case}");
                let error = if input.len() == 16 {
                    invalid_hex += 1;
                    ParseError::InvalidHex
                } else {
                    wrong_length += 1;
                    ParseError::InvalidLength
                };
                assert_eq!(result, Err(error), "{case}");
            }
            _ => panic!("{case}: unknown status {status}"),
        }
    }
    assert_eq!(cases.len(), 47);
    assert_eq!((valid, wrong_length, invalid_hex), (29, 8, 10));
    println!(
        "{} codec vectors: {valid} valid, {wrong_length} invalid length, {invalid_hex} invalid hex",
        cases.len()
    );
}
