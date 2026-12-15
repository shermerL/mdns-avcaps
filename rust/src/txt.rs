use core::fmt;

use crate::Capabilities;

/// Default TXT key for services that adopt this format.
///
/// The host selects the first occurrence of the agreed key in wire order,
/// ignoring ASCII case, and passes only the value to the decoder.
pub const TXT_KEY: &str = "caps";

/// A syntax error in a capability value. The error retains no input bytes.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ParseError {
    /// The value contains fewer or more than 16 bytes.
    InvalidLength,
    /// The 16-byte value contains a byte outside ASCII `0-9`, `a-f` and `A-F`.
    InvalidHex,
}

impl fmt::Display for ParseError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::InvalidLength => {
                f.write_str("expected exactly 16 bytes for the capability value")
            }
            Self::InvalidHex => {
                f.write_str("expected ASCII hexadecimal digits in the capability value")
            }
        }
    }
}

impl core::error::Error for ParseError {}

impl Capabilities {
    /// Encodes the normalized declaration as 16 lowercase ASCII hexadecimal
    /// digits, including leading zeros. The returned array contains only the
    /// value, excluding the length byte, key, equals sign and any terminator.
    pub fn to_txt_value(&self) -> [u8; 16] {
        const HEX: &[u8; 16] = b"0123456789abcdef";
        let mut value = [0; 16];
        let mut bits = self.bits();
        for byte in value.iter_mut().rev() {
            *byte = HEX[(bits & 0xf) as usize];
            bits >>= 4;
        }
        value
    }

    /// Decodes just the bytes after the first `=` of the selected TXT item.
    ///
    /// Accepts either case and normalizes the result with [`Self::from_bits`].
    /// A valid zero yields an empty declaration. The result owns its bits
    /// and the caller can reuse the input buffer immediately.
    ///
    /// # Errors
    ///
    /// Returns [`ParseError::InvalidLength`] if the length differs from 16 bytes.
    /// At exactly 16 bytes, any non-hex digit yields [`ParseError::InvalidHex`].
    pub fn from_txt_value(value: &[u8]) -> Result<Self, ParseError> {
        parse_bits(value).map(Self::from_bits)
    }
}

fn parse_bits(value: &[u8]) -> Result<u64, ParseError> {
    if value.len() != 16 {
        return Err(ParseError::InvalidLength);
    }

    let mut bits = 0;
    for &byte in value {
        let digit = match byte {
            b'0'..=b'9' => byte - b'0',
            b'a'..=b'f' => byte - b'a' + 10,
            b'A'..=b'F' => byte - b'A' + 10,
            _ => return Err(ParseError::InvalidHex),
        };
        bits = (bits << 4) | u64::from(digit);
    }
    Ok(bits)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_byte_at_every_position() {
        let mut accepted = 0;
        let mut rejected = 0;

        for position in 0..16 {
            let mut input = [b'0'; 16];
            for byte in u8::MIN..=u8::MAX {
                input[position] = byte;
                let result = Capabilities::from_txt_value(&input);
                if let Some(digit) = char::from(byte).to_digit(16) {
                    let bits = u64::from(digit) << (4 * (15 - position));
                    assert_eq!(parse_bits(&input), Ok(bits));
                    assert_eq!(result, Ok(Capabilities::from_bits(bits)));
                    accepted += 1;
                } else {
                    assert_eq!(
                        result,
                        Err(ParseError::InvalidHex),
                        "byte {byte} at {position}"
                    );
                    rejected += 1;
                }
            }
        }

        assert_eq!(accepted, 352);
        assert_eq!(rejected, 3744);
    }

    #[test]
    fn length_errors_take_precedence_over_invalid_digits() {
        for length in [0, 1, 8, 15, 17, 32] {
            let input = &[0xff; 32][..length];
            assert_eq!(
                Capabilities::from_txt_value(input),
                Err(ParseError::InvalidLength)
            );
        }
    }

    #[test]
    fn parser_preserves_all_digits_before_normalization() {
        assert_eq!(parse_bits(b"0123456789aBcDeF"), Ok(0x0123_4567_89ab_cdef));
        assert_eq!(parse_bits(b"FFFFFFFFFFFFFFFF"), Ok(u64::MAX));
    }

    #[test]
    fn decoded_value_survives_buffer_reuse() {
        let mut input = *b"000000010003000A";
        let display = Capabilities::from_txt_value(&input).unwrap();
        input.fill(b'0');
        assert_eq!(
            Capabilities::from_txt_value(&input),
            Ok(Capabilities::new())
        );
        assert_eq!(display.bits(), 0x0000_0001_0003_000a);
        assert_eq!(display.to_txt_value(), *b"000000010003000a");
    }
}
