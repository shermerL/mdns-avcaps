use mdns_avcaps::{AudioCodec, Capabilities, Media, ParseError, Source, VideoCodec};

fn main() -> Result<(), ParseError> {
    let camera_caps = Capabilities::new()
        .sources([Source::Camera, Source::Mic])
        .send_video([VideoCodec::H264, VideoCodec::AV1])
        .send_audio([AudioCodec::Opus]);
    let display_caps = Capabilities::new()
        .recv_video([VideoCodec::H264, VideoCodec::H265])
        .recv_audio([AudioCodec::Opus]);

    // Exchange just the value bytes of each TXT property.
    let camera_value = camera_caps.to_txt_value();
    let display_value = display_caps.to_txt_value();
    assert_eq!(camera_value, *b"0000000001001165");
    assert_eq!(display_value, *b"000000010003000a");
    let camera = Capabilities::from_txt_value(&camera_value)?;
    let display = Capabilities::from_txt_value(&display_value)?;
    assert_eq!(camera, camera_caps);
    assert_eq!(display, display_caps);
    assert!(camera.has_source(Source::Camera));
    assert!(camera.can_send_video(VideoCodec::AV1));
    assert!(display.can_recv_video(VideoCodec::H264));

    let forward = camera.match_receiver(&display);
    let reverse = display.match_receiver(&camera);
    assert!(forward.video().eq([VideoCodec::H264]));
    assert!(forward.audio().eq([AudioCodec::Opus]));
    assert!(reverse.is_empty());
    println!("Camera to display  {forward:?}");
    println!("Display to camera  {reverse:?}");

    // The display now advertises a direction without any codec families.
    let direction_only = Capabilities::from_txt_value(b"0000000000000002")?;
    assert!(direction_only.can_recv(Media::Video));
    let unspecified = camera.match_receiver(&direction_only);
    assert!(unspecified.is_empty());
    assert!(direction_only.match_receiver(&camera).is_empty());
    println!("Camera to display with no codecs listed  {unspecified:?}");
    Ok(())
}
