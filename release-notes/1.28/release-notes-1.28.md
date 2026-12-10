---
title: "GStreamer 1.28 release notes"
series: "1.28"
aliases:
  - /releases/1.28/release-notes-1.28.html
status: stable
weight: 972
date: 2026-12-10
first_release: 2026-01-27
last_release: 2026-12-10
versions:
  - version: "1.28.10"
    date: 2026-12-10
  - version: "1.28.9"
    date: 2026-11-06
  - version: "1.28.8"
    date: 2026-10-08
  - version: "1.28.7"
    date: 2026-09-07
  - version: "1.28.6"
    date: 2026-08-05
  - version: "1.28.5"
    date: 2026-07-08
  - version: "1.28.4"
    date: 2026-06-12
  - version: "1.28.3"
    date: 2026-05-11
  - version: "1.28.2"
    date: 2026-04-07
  - version: "1.28.1"
    date: 2026-02-26
  - version: "1.28.0"
    date: 2026-01-27
---

GStreamer 1.28.0 was originally released on 27 January 2026.

The latest bug-fix release in the stable 1.28 series is [1.28.10](#1.28.10) and was released on 10 December 2026.

See [https://gstreamer.freedesktop.org/releases/1.28/][latest] for the latest version of this document.

*Last updated: Thursday 10 December 2026, 18:00 UTC [(log)][gitlog]*

[latest]: https://gstreamer.freedesktop.org/releases/1.28/
[gitlog]: https://gitlab.freedesktop.org/gstreamer/www/commits/main/content/releases/1.28/_index.md

## Introduction {#introduction}

The GStreamer team is proud to announce a new major feature release in the
stable 1.x API series of your favourite cross-platform multimedia framework!

As always, this release is again packed with many new features, bug fixes, and other improvements.

## Highlights {#highlights}

- AMD HIP plugin and integration helper library
- Vulkan Video AV1 and VP9 decoding, H.264 encoding, and 10-bit support for H.265 decoder
- waylandsink: Parse and set the HDR10 metadata and other color management improvements
- Audio source separation element based on demucs in Rust
- Analytics combiner and splitter elements plus batch meta to batch buffers from one or more streams
- LiteRT inference element; move modelinfo to analytics lib; add script to help with modelinfo generation and upgrade
- Add general classifier tensor-decoder, facedetector, and more analytics convenience API
- New tensordecodebin element to auto-plug compatible tensor decoders based on their caps and many other additions and improvements
- Add a burn-based YOLOX inference element and a YOLOX tensor decoder in Rust
- applemedia: VideoToolbox VP9 and AV1 hardware-accelerated decoding support, and 10-bit HEVC encoding
- Add new GIF decoder element in Rust with looping support
- input-selector: implements a two-phase sinkpad switch now to avoid races when switching input pads
- The inter wormhole sink and source elements gained a way to forward upstream events to the producer as well as new fine-tuning properties
- webrtcsink: add renegotiation support and support for va hardware encoders
- webrtc WHEP client and server signaller
- New ST-2038 ancillary data combiner and extractor elements
- fallbacksrc gained support for encoded streams
- flv: enhanced rtmp H.265 video support, and support for multitrack audio
- glupload: Implement udmabuf uploader to share buffers between software decoders/sources and GPUs, display engines (wayland), and other dma devices
- video: Add crop, scale, rotate, flip, shear and more GstMeta transformation
- New task pool GstContext to share a thread pool amongst elements for better resource management and performance, especially for video conversion and compositing
- New Deepgram speech-to-text transcription plugin and many other translation and transcription improvements
- Speech synthesizers: expose new "compress" overflow mode that can speed up audio while preserving pitch
- ElevenLabs voice cloning element and support for Speechmatics speaker identification API
- textaccumulate: new element for speech synthesis or translation preprocessing
- New vmaf element to calculate perceptual video quality assessment scores using Netflix's VMAF framework
- decodebin3: expose KLV, ID3 PES and ST-2038 ancillary data streams with new metadata GstStream type
- New MPEG-H audio decoding plugin plus MP4 demuxing support
- LCEVC: Add autoplugging decoding support for LCEVC H265 and H266 video streams and LCEVC H.265 and H.266 encoders
- RTP "robust MPEG audio", raw audio (L8, L16, L24), and SMPTE ST291 ancillary metadata payloaders/depayloaders in Rust
- Add a Rust-based icecastsink element with AAC support
- The Windows IPC plugin gained support for passing generic data in addition to raw audio/video, and various properties
- New D3D12 interlace and overlay compositor elements, plus many other D3D12 improvements
- Blackmagic Decklink elements gained support for capturing and outputting all types of VANC via GstAncillaryMeta
- GstLogContext API to reduce log spam in several components and `GST_DEBUG_ONCE` (etc) convenience macros to log things only once
- hlssink3, hlscmafsink: Support the use of a single media file, plus I-frame only playlist support
- Webkit: New wpe2 plugin making use of the "WPE Platform API"
- MPEG-TS demuxer can now disable skew corrections
- New Qt6 QML render source element
- qml6gloverlay: support directly passing a QQuickItem for QML the render tree
- unifxfdsink: Add a property to allow copying to make sink usable with more upstream elements
- dots-viewer: Improve dot file generation and interactivity
- Python bindings: more syntactic sugar, analytics API improvements and type annotations
- cerbero: add support for Python wheel packaging, Windows ARM64, new iOS xcframework, Gtk4 on macOS and Windows, and more plugins
- Smaller binary sizes of Rust plugins in Windows and Android binary packages
- Peel: New C++ bindings for GStreamer
- Lots of new plugins, features, performance improvements and bug fixes
- Countless bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

## Major new features and changes {#major-changes}

### AMD HIP plugin and integration library {#hip}

- HIP (formerly known as Heterogeneous-computing Interface for Portability) is AMD’s
  GPU programming API that enables portable, CUDA-like development across both AMD and
  NVIDIA platforms:

    - On AMD GPUs, HIP runs natively via the ROCm stack.
    - On NVIDIA GPUs, HIP operates as a thin translation layer over the CUDA runtime and driver APIs.

  This allows developers to maintain a single codebase that can target multiple GPU vendors with minimal effort.

- The [**new HIP plugin**][hip-plugin] provides the following elements:

    - **hipcompositor**: a HIP-based video mixer/compositor
    - **hipconvert**: Converts video from one colorspace to another using HIP
    - **hipconvertscale**: Resizes video and allow color conversion using HIP
    - **hipscale**: Resize video using HIP
    - **hipdownload**: Downloads HIP device memory into system memory
    - **hipupload**: Uploads system memory into HIP device memory

- The **GStreamer HIP integration helper library** provides HIP integration functionality
  to applications and other HIP users.

- Watch the [Bringing AMD HIP into GStreamer][gstconf-hip] talk from last year's GStreamer Conference
  for more details or read Seungha's [devlog post][devlog-hip] on the subject.

[hip-plugin]: https://gstreamer.freedesktop.org/documentation/hip/index.html?gi-language=c#hip-page
[gstconf-hip]: https://gstconf.ubicast.tv/videos/bringing-amd-hip-into-gstreamer/
[devlog-hip]: https://centricular.com/devlog/2025-07/amd-hip-integration/

### Low Complexity Enhancement Video Coding (LCEVC) support for H.265 and H.266 {#lvecv}

- [LCEVC][lcevc] is a codec that provides an enhancement layer on top of
  another codec such as H.264 for example. It is standardised as MPEG-5 Part 2.

- **LCEVC H.265 and H.266 encoder and decoder elements** based on V-Nova's SDK libraries
  were added in this cycle

- **Autoplugging support for LCEVC H265 and H266 video streams**, so these can be decoded
  automatically in a decodebin3 or playbin3 scenario.

[lcevc]: https://www.lcevc.org

### Closed captions and text handling improvements {#closedcaptions}

- **cea708overlay**: suport non-relative positioning for streams with CCs
  that do not have relative positions. Instead of displaying them at the
  top, they are positioned relatively.

- **cea708mux**: expose "discarded-services" property on sink pads. This can be
  useful when muxing in an original caption stream with a newly-created one
  (e.g. transcription / translation), in which case one might wish to discard
  select services from the original stream in order to avoid garbled captions.

- **sccparse**: Better handling of streams with more byte tuples in the SCC field.

- **tttocea608**: expose "speaker-prefix" property

- Miscellaneous improvements and spec compliance fixes

- Also see SMPTE ST-2038 metadata section below.

### Speech to Text, Translation and Speech Synthesis {#stt-translations-and-speech-synthesis}

- New **audio source separation element based on demucs** in Rust. This is useful
  to separate speech from background audio before running speech to text transcription,
  but could also be used to separate vocals from music for karaoke.

- New **Deepgram speech-to-text transcription** plugin in Rust.

- The **Speechmatics transcriber** has seen a **major refactoring** for better timings,
  gap and discontinuity handling and has gained **support for the new Speechmatics speaker
  identification API** as well as a new property to **mask profanities**.

- New **ElevenLabs voice cloning element**. The new element can operate in two modes:
    - In single speaker mode, the element will directly clone a single voice
      from its input, without storing any samples.
    - Otherwise, the element will store a backlog of samples, and wait to
      receive certain events from a transcriber on its source pad before draining
      them to create potentially multiple voices.

- New **"compress" overflow mode for speech synthesizers** that can speed up
  the audio while preserving pitch. This may be needed to keep or regain audio/video
  synchronisation if translated speech output has been consistently longer in duration
  than the original and there hasn't been a sufficient amount of silence that could be
  filled in to make up the difference.

- **awstranslate**: new "brevity-on" property for turning brevity on.

- The **awstranscriber2** has been **refactored** to match the speechmatics transcriber design
  and gained a "show-speaker-label" property that defines whether to partition speakers in the
  transcription output.

- New **textaccumulate** element for speech synthesis or translation preprocessing that
  can be used to accumulate words and punctuation into complete sentences (or sentence fragments)
  for synthesis and / or translation by further elements downstream.

### HLS DASH adaptive streaming improvements {#adaptive-streaming}

- Reverse playback, seeking and stream selection fixes in the HLS/DASH clients.

- **hlscmafsink** can generate I-frame only playlists now

- Both **hlssink3** and **hlscmafsink** gained support for use of a single media file,
  in which case the media playlist will use byte range tags for each chunk whilst
  always referencing the same single media file. This can be useful for VOD use cases.

### decodebin3 and playbin3 improvements {#playback}

 - **decodebin3** now has a separate pad template for **metadata streams** and considers
   KLV, ID3 PES streams and ST-2038 ancillary streams as raw formats for meta streams. This comes
   also with a new dedicated `GST_STREAM_TYPE_METADATA` stream type in the stream collection.

### Enhanced RTMP and multitrack audio/video support in FLV {#eflv}

- The FLV container used for RTMP streaming is fairly old and limited in terms of features:
  It only supports one audio and one video track, and also only a very limited number of
  audio and video codecs, most of which are by now quite long in the tooth.

- The [Enhanced RTMP (V2) specification](https://veovera.org/docs/enhanced/enhanced-rtmp-v2.html) seeks
  to remedy this and adds **support for modern video codecs such H.265 and AV1** as well as
  **support for more than one audio and video track** inside the container.

- Both H.265 video and multiple audio/video tracks are now supported for FLV in GStreamer.

- Support for this comes in form of a **new [eflvmux][eflvmux] muxer element**, which is needed
  to accommodate both the need of backwards compatibility in the existing FLV muxer and the
  requirements of the new format. See [Tarun's blog post][eflv-devlog] for more details.

[eflvmux]: https://gstreamer.freedesktop.org/documentation/flv/eflvmux.html?gi-language=c#eflvmux-page
[eflv-devlog]: https://centricular.com/devlog/2025-11/Multitrack-Audio-Capability-in-FLV/

### MPEG-TS container format improvements {#mpeg-ts}

- The **MPEG-TS demuxer** gained a "skew-corrections" **property that allows disabling
  of skew corrections**, which are done by default for live inputs to make sure
  downstream consumes data at the same rate as it comes in if the local clock and the
  sender clock drift apart (as they usually do). Disabling skew corrections is useful if
  the input stream has already been clock-corrected (for example with `mpegtslivesrc`) or
  where the output doesn't require synchronisation against a clock, e.g. when it's
  re-encoded and/or remuxed and written to file (incl. HLS/DASH output) where it's
  desirable to maintain the original timestamps and frame spacings.

  It is also useful for cases where we want to refer to the PCR stream to figure out global
  positioning, gap detection and wrapover correction.

- **tsdemux** now also supports demuxing of ID3 tags in MPEG-TS as specified in the
  [Apple Timed Metadata for HTTP Live Streaming specification][apple-timed-metadata-spec].
  These timed ID3 tags have a media type of `meta/x-id3` which is different from the one
  used to tag audio files, and an `id3metaparse` element is needed to properly frame the
  PES data coming out of the demuxer.

- The **MPEG-TS muxer** now also reads `prog-map[PMT_ORDER_<PID>]` for PMT order
  key in addition to `prog-map[PMT_%d]`, which fixes a wart in the API and provides
  an unambiguous way to specify ordering keys.

[apple-timed-metadata-spec]: https://developer.apple.com/library/archive/documentation/AudioVideo/Conceptual/HTTP_Live_Streaming_Metadata_Spec/2/2.html

### Matroska container format improvements {#matroska}

- **matroskademux** now supports relative position cues in the seek table
  and also had its maximum block size restrictions updated so that it can
  support uncompressed video frames also in 4k UHD resolution and higher
  bit depths.

### ISO MP4 container format improvements {#isomp4}

- **mp4mux** now supports E-AC3 muxing

- **qtdemux**, the MP4 demuxer, has seen countless fixes for various
  advanced use cases (with lots more in the pipeline for 1.28.1).

- The **isomp4mux** from the Rust plugins set now support caps changes
  and has also gained support for raw audio as per ISO/IEC 23003-5.
  Plus improved brand selection.

- The **isomp4mux**, **isofmp4mux** and related elements were merged into a single **isobmff** plugin, which allows sharing more code. As part of this, codec support was consolidated between the two.

### MXF container format improvements {#mxf}

- The MXF muxer and demuxer gained **support for non-closed-caption VANC ancillary metdata**:

    - Extends mxfdemux with support for outputting VANC (ST436M) essence
      tracks as ST2038 streams instead of extracting closed captions internally.

    - Extends mxfmux with support for consuming ST2038 streams for outputting
      VANC (ST436M) essence tracks instead of only supporting closed captions.

To support ST2038 instead of the earlier closed captions, we introduce a
_breaking change_ to the caps handling on the pad. This was deemed the cleanest
way and should hopefully not cause too much breakage in the real world, as it
is likely not something that was used much in practice in this form. The
`st2038anctocc` element can be used to convert a ST2038 stream to plain
closed captions.

We also now support both 8 and 10-bit VANC data when reading from MXF.

### MPEG-H audio support {#mpeg-h}

- New **MPEG-H audio decoding** plugin based on the Fraunhofer MPEG-H decoder
  implementation plus MP4 demuxing support

### SMPTE 2038 ancillary data stream handling improvements

- New **ST-2038 ancillary data combiner and extractor elements** in
  the `rsclosedcaption` Rust plugin that extract ST-3028 metadata streams
  from `GstAncillaryMeta`s on video frames or converts ST-2038 metadata
  streams to `GstAncillaryMeta` and combines it with a given video stream.

- The MXF demuxer and muxer gained support for muxing and demuxing generic
  ancillary metadata in ST-2038 format (see below).

- decodebin3 now treats ST-2038 metadata streams as a "raw metadata format"
  and exposes those streams as `GST_STREAM_TYPE_METADATA`.

### Analytics {#analytics}

This release introduces a major improvement in how analytics pipelines are built,
moving away from manual configuration toward a fully negotiated analytics pipeline.

- **Robust Tensor Negotiation & Smart Selection**: All inference and tensor decoder
  elements adopt the tensor capability negotiation mechanism. This provides informative
  error handling by validating the pipeline during the setup phase and providing
  descriptive error messages for configuration mismatches before processing begins.
  Complementing this, the new tensordecodebin acts as an intelligent proxy that abstracts
  decoder selection by auto-plugging the correct tensor decoder. This simplifies the use of
  existing tensor decoders and allows new tensor decoders to be utilized instantly without
  requiring changes to pipeline definitions.

- **Simplified Model Integration with modelinfo**: The modelinfo library, configuration files,
  and the modelinfo-generator.py script work together to make using any ML model inside
  a GStreamer pipeline very simple. The new utility script helps you quickly generate or
  upgrade metadata files for existing models. Combined with tensor negotiation and tensordecodebin,
  these tools facilitate the seamless utilization of new models within the analytics chain.

- **analyticsoverlay**: New "expire-overlay" property added to objectdetectionoverlay and can
  also show tracking-id; New 'segmentationoverlay' to visualize segmented regions.

- Add **LiteRT inference element**

- Analytics: add **general classifier tensor-decoder**, **facedetector**, **YOLOv8 (detection)**,
  **YOLOv8segmentation tensor decoders** and more convenience API.

- **onnx**: Add **Verisilicon provider** support

- New **IoU based tracker**

- Add [**`GstAnalyticsBatchMeta`**][batchmeta] representing a batch of buffers from one or
  more streams together with the relevant events to be able to interpret the buffers and to
  be able to reconstruct the original streams.

- New [**analyticscombiner**][analyticscombiner] and [**analyticssplitter**][analyticssplitter]
  elements in the Rust plugin set which batch buffers from one or more streams into a single
  stream via the new `GstAnalyticsBatchMeta` and allow splitting that single stream into the
  individual ones again later.

- Add a [burn-based YOLOX inference element][burnyoloxinference] and a [YOLOX tensor decoder][yoloxtensordec] in Rust.

[batchmeta]: https://gstreamer.freedesktop.org/documentation/analytics/gstanalyticsbatchmeta.html?gi-language=c#GstAnalyticsBatchMeta
[analyticscombiner]: https://gstreamer.freedesktop.org/documentation/rsanalytics/analyticscombiner.html?gi-lang
[analyticssplitter]: https://gstreamer.freedesktop.org/documentation/rsanalytics/analyticssplitter.html?gi-language=c#analyticssplitter-page
[burnyoloxinference]: https://gstreamer.freedesktop.org/documentation/burn/index.html?gi-language=c#burnyoloxinference-page
[yoloxtensordec]: https://gstreamer.freedesktop.org/documentation/rsanalytics/yoloxtensordec.html?gi-language=c#yoloxtensordec-page

### Vulkan integration enhancements {#vulkan}

- The Vulkan Video encoders and decoders now dynamically generate their
  pad template caps at runtime instead of hardcoding them, so they more
  accurately reflect the actual capabilities of the hardware and drivers.

- New **Vulkan AV1 and VP9 video decoding** support

- New **Vulkan H.264 encoding** support

- The **Vulkan H.265 decoder** now also supports **10-bit** depth

### OpenGL integration enhancements {#opengl}

- Implement keyboard, mouse, and scroll wheel navigation event handling for the
  OpenGL Cocoa backend.

- Added support for the `NV24` and `Y444_12` pixel formats. The latter is used by
  certain HEVC decoders for 12-bit non-subsampled profiles.

### udmabuf allocator with glupload support {#udmabuf}

- Implement a **udmabuf-based memory allocator for user-space mappable dmabufs**.

- **glupload**: add udmabuf uploader to **share buffers between software decoders/sources and GPUs,
  display engines (wayland), and other dma devices**. This can help reduce memory copies and
  can massively improve performance in video players like Showtime or Totem for software-decoded
  video such as AV1 with `dav1ddec`.

- **gtk4paintablesink**: Similar to `glupload`, this now proposes the udmabuf memory allocator to upstream which can reduce memory copies and improve performance with certain software decoders.

### Wayland integration {#wayland}

- Added **basic colorimetry support**

- **waylandsink**:

    - Parse and set the **HDR10 metadata** and other **color management improvements**

    - **udmabuf support** (see above)

    - video **crop meta support**

    - New **"fullscreen-output"** and **"force-aspect-ratio" properties**

### Qt5 + Qt6 QML integration improvements {#qt}

- New **Qt6 QML qml6 render source element**

- **qml6gloverlay**: support directly passing a QQuickItem for QML the render tree

### GTK4 integration improvements {#gtk}

- **gtk4paintablesink**: Added YCbCr memory texture formats and
  improve color-state fallbacks. The sink will also propose a **udmabuf** buffer pool
  and allocator now if upstream asks for sysmem, which would allow direct imports of the
  memory by GL/Vulkan or the compositor. Plus many other improvements which have also
  been backported into the 0.14 branch.

### CUDA / NVCODEC integration and feature additions {#cuda-nvcodec}

- **cudacompositor**, **cudaconvert** and its variants gained **crop meta support**

- nvencoder: interlaced video handling improvements and "emit-frame-stats" property
  which if enabled makes the encoder emit the "frame-stats" signal for each encoded
  frame, allowing applications to monitor things like the average QP per frame.

- **nvjpegenc**: Add an autogpu mode element (nvautogpunvenc) similar to `nvautogpu{h264,h265,av1}enc`.

- **nvh264enc**,  **nvh265enc** gained a new "num-slices" property which is
  conditionally available based on device support for dynamic slice mode

- **nvdsdewarp**: performance improvements and support for output resizing support,
  along with a new "add-borders" property.

### Capture and playout cards support {#aja-decklink}

- **Blackmagic Decklink** elements gained support for **capturing and outputting all types of VANC via GstAncillaryMeta**

### RTP and RTSP stack improvements {#rtp}

- **rtspsrc** now sends RTSP keepalives also in TCP/interleaved modes. This fixes problems
  with some cameras that don't see the RTCP traffic as sufficient proof of liveness,
  when using TCP/HTTP tunnelled modes.

- New **Rust RTP mparobust depayloader** for "robust mp3" audio**, a more
  loss-tolerant RTP payload format for MP3 audio (RFC 5219)

- New **Rust RTP L8/L16/L24 raw audio payloader and depayloader**, which offer
  more correct timestamp handling compared to the old payloader and depayloader
  and more correctly implements multichannel support.

- New **Rust RTP SMTPE ST291 ancillary data payloader and depayloader** for sending
  or receiving ancillary data over RTP. This is also the payload format used by ST2110-40.

- Various performance improvements and fixes for `rtprecv` / `rtpsend` ("rtpbin2").

- Support for "multi-time aggregation packets" (MTAP) in the H264 RTP depayloader `rtph264depay`.

### WebRTC improvements {#webrtc}

- **webrtcbin** and **GstWebRTC library** improvements:

    - Add support for getting the selected ICE candidate pairs

    - Improve spec compliance for ICE candidate stats by filling the foundation, related-address,
      related-port, username-fragment and tcp-type fields of stats.

    - improve compatibility with LiveKit

- **webrtcsink** and **webrtcsrc** enhancements:

    - **webrtcsink** gained **renegotiation support**, and **support for va hardware encoders**

- Added a WHEP client signaller and server signaller to the Rust webrtc plugin, including
  support for server side offers for the WHEP client.

- webrtc-api: Set **default bundle policy** to max-bundle.

- The **dtls** plugin now uses a ECDSA private key for the default certificate. ECDSA is
  widely used in browsers and SFUs, and some servers such as the ones using BouncyCastle
  only accept certificates signed with ECDSA.

### New GStreamer C++ bindings {#new-cplusplus-bindings}

The old GStreamer C++ bindings (gstreamermm and qt-gstreamer) have been unmaintained for a
long time, leaving C++ developers only with the option to use the GStreamer C API.

In recent years, a new approach for C++ bindings was developed by the GNOME community:
[peel](https://gitlab.gnome.org/bugaevc/peel). While initially developed for GTK, with
various GObject Introspection and API fixes included in GStreamer 1.28, this is now also
usable for GStreamer.

Compared to gstreamermm this offers a much lower overhead, headers-only C++ binding that
just depends on the C libraries and not even the C++ STL, and provides a modern C++ API
top of the GStreamer C API. Compared to qt-gstreamer there is no dependency on Qt.

It's still in active development and various [MRs](https://gitlab.gnome.org/bugaevc/peel/-/merge_requests)
for improving the GStreamer development experience are not merged yet, but it's already usable and a
great improvement over using the plain C API from C++.

Various GStreamer examples can be found in [Sebastian's GStreamer peel examples repository][peel-examples].

[peel-examples]: https://gitlab.freedesktop.org/slomo/gstreamer-peel-examples

## New elements and plugins {#new-plugins}

- Many exciting **new Rust elements**, see Rust section below.

- New **D3D12** interlace, overlay compositor, fish eye dewarp and uv coordinate remapping elements

- **VMAF**: New element to **calculate perceptual video quality assessment scores using Netflix's VMAF framework**

- **Webkit**: New wpe2 plugin that makes use of the "WPE Platform API" with support
  for rendering into GL and SHM buffers and navigation events (but not audio yet).

- Many other new elements mentioned in other sections (e.g. CUDA, NVCODEC, D3D12, Speech, AMD HIP, Rust etc.)

## New element features and additions {#new-element-features}

- The **AWS S3 sink and source** elements now support S3 compatible URI schemes.

- **clocksync**: new "rate" property and "resync" action signal so that clocksync
  can synchronise buffer running time against the pipeline clock with a specified
  rate factor. This can be useful if one wants to throttle pipeline throughput such
  as e.g. in a non-realtime transcoding pipeline where the pipeline's CPU and/or
  hardware resource consumption needs to be limited.

- **fallbacksrc** is able to support **encoded outputs** now, not just uncompressed
  audio/video. As part of this it supports stream selection via the `GstStream` API now.

- **h265parse** now automatically inserts AUDs where needed if it outputs
  byte-stream format, which helps fix decoding artefacts for multi-slice HEVC
  streams with some hardware decoders.

- **input-selector** now implements a two-phase sinkpad switch to avoid races when switching
  input pads. Extensive tests have been added to avoid regressions.

- The **inter plugin wormhole sink and source elements** for sending data between pipelines
  within the same application process gained new **properties to fine tune the inner elements**.
  intersrc can now also be configured to **forward upstream events to the producer pipeline** via
  the new "event-types" property.

- The **quinn** plugin supports **sharing of the QUIC/WebTransport connection/session** with an
  element upstream or downstream. This is required for supporting Media over QUIC (MoQ) later, for
  which [an MR is already pending](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/1906).

- **replaygain** will use EBU-R128 gain tags now if available.

- **threadshare: many improvements** to the various threadshare elements, plus examples and
  a new benchmark program. The plugin was also relicensed to MPL-2.0.

- The **unixfdsink** element for zero-copy 1:N IPC on Linux can now also copy the
  input data if needed, which makes it usable with more upstream elements. Before
  it would only work with elements that made use of the special memory allocator
  it advertised. This (copy if needed) is enabled by default, but can be disabled
  by setting the new "min-memory-size" property to -1.

  There's also a new "num-clients" property that gets notified when the number
  of clients (unixfdsrc elements tapping the same unixfdsink) changes.

- **videorate** and **imagefreeze** now also support JPEG XS.

- **videorate**'s formerly defunct "new-pref" property was revived for
  better control which frame to prefer for output in case of caps changes.

## Plugin and library moves and renames {#plugin-library-moves}

- The `y4mdec` plugin moved from gst-plugins-bad into gst-plugins-good and
  was merged with the existing `y4menc` there into a single `y4m` plugin
  containing both a YUV4MPEG encoder and decoder.

- The `fmp4` and `mp4` plugins in the Rust plugins set were merged into a
  single `isobmff` plugin.

## Plugin and element deprecations {#plugin-element-deprecations}

- The old librtmp-based **rtmpsrc** and **rtmpsink** elements are deprecated
  are scheduled for removal in the next release cycle. Use the **rtmp2src**
  and **rtmp2sink** elements instead (which will likely also be registered
  under the old names after removal of the old rtmp plugin).

- Deprecate the **webrtchttp** plugin in the Rust plugins set along with its
  **whipsink** and **whepsrc** elements, in favour of the whipclientsink and
  whepclientsrc elements from the webrtc plugin in the Rust plugins set.

- The libmpeg2-based **mpeg2dec** element is deprecated and scheduled for
  removal in the next release cycle, as libmpeg2 has been unmaintained for
  a very long time. The libavcodec-based decoder has had a higher rank for
  many years already and is also more performant. We would recommend that
  distros that also ship the FFmpeg-based decoder out of the box stop shipping
  the mpeg2dec plugin now or reduce its rank to `GST_RANK_NONE`.

## Plugin and element removals {#plugin-element-removals}

- The **cc708overlay** element has been removed. It is replaced by the
  [cea708overlay][cea708overlay] element from the `rsclosedcaption` plugin
  in the Rust plugins module.

[cea708overlay]: https://gstreamer.freedesktop.org/documentation/rsclosedcaption/cea708overlay.html?gi-language=c

- Drop registration of **rusotos3src** and **rusotos3sink** in the AWS
  plugin in the Rust plugins set. These were legacy names that were renamed
  to awss3src and awss3sink in 2022, but had been kept around for a while
  so applications had time to move to the new name space.

## Miscellaneous API additions {#new-api}

### GStreamer Core {#core-api}

- [`gst_call_async()`][gst-call-async] and [`gst_object_call_async()`][gst-object-call-async]
  are more generic and convenient replacements for `gst_element_call_async()`

- [`gst_check_version()`][gst-check-version] is a new convenience function to check for
  a minimum GStreamer core version at runtime.

- GstClock: Add [gst_clock_is_system_monotonic()][gst_clock_is_system_monotonic] utility function

- GstController: [gst_timed_value_control_source_list_control_points()][gst_timed_value_control_source_list_control_points]
  is a thread-safe method to retrieve the list of control points, replacing
  `gst_timed_value_control_source_get_all()`.

- GstCpuId: [`gst_cpuid_supports_x86_avx()`][cpuid-supports] and friends can be used to check
  which SIMD instruction sets are supported on the current machine's CPU without
  relying on liborc for that. This is useful for plugins that rely on an external
  library that wants to be told which SIMD code paths to use.

- [`gst_object_get_toplevel()`][gst_object_get_toplevel] can be used to get the
  toplevel parent of an object, e.g. the pipeline an element is in.

- **New API for tensor caps descriptions**:

    - [`GstUniqueList`][GstUniqueList] is a new unordered, unique container value type for `GValue`s
      similar to `GstValueList` but guaranteed to have unique values. Can only be queried and
      manipulated via the `gst_value_*` API same as `GstValueList` and `GstValueArray`.

    - [`gst_structure_get_caps()`][gst_structure_get_caps] gets a `GstCaps` from a structure

- More accessor functions for `GstPadProbeInfo` fields and the `GstMapInfo` `data` field, as well as a generic `gst_map_info_clear()` which is useful for language bindings.

- New EBU-R128 variants of the replay gain tags: `GST_TAG_TRACK_GAIN_R128` and `GST_TAG_ALBUM_GAIN_R128`

- **GstReferenceTimestampMeta**: additional information about the timestamp can be provided via the
  new optional info `GstStructure`. This should only be used for information about the timestamp and
  not for information about the clock source. This is used in an implementation of the TAI timestamp
  functionality described in ISO/IEC 23001-17 Amendment 1 in the Rust MP4 muxer.

- GstValue: add [`gst_value_hash()`][gst_value_hash] and support `0b` / `0B` prefix for
  bitmasks when deserialising.

 - Add missing `_take()` and `_steal()` functions for some mini objects:
   - `gst_buffer_take()`, `gst_buffer_steal()`
   - `gst_buffer_list_steal()`
   - `gst_caps_steal()`
   - `gst_memory_take()`, `gst_memory_replace()`, `gst_memory_steal()`
   - `gst_message_steal()`
   - `gst_query_steal()`

- GstElement: Deprecate `gst_element_state_*()` API and provide `gst_state_*()`
  replacements with the right namespace

[gst-call-async]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstutils.html?gi-language=c#gst_call_async
[gst-object-call-async]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstobject.html#gst_object_call_async
[gst-check-version]: https://gstreamer.freedesktop.org/documentation/gstreamer/gst.html?gi-language=c#gst_check_version
[gst_clock_is_system_monotonic]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstclock.html?gi-language=c#gst_clock_is_system_monotonic
[gst_structure_get_caps]: https://gstreamer.freedesktop.org/documentation/gstreamer/gststructure.html?gi-language=c#gst_structure_get_caps
[gst_timed_value_control_source_list_control_points]: https://gstreamer.freedesktop.org/documentation/controller/gsttimedvaluecontrolsource.html?gi-language=c#gst_timed_value_control_source_list_control_points
[GstUniqueList]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstvalue.html?gi-language=c#gst_value_unique_list_append_value
[cpuid-supports]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstcpuid.html?gi-language=c
[gst_object_get_toplevel]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstobject.html?gi-language=c#gst_object_get_toplevel
[gst_value_hash]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstvalue.html?gi-language=c#gst_value_hash

#### GstMetaFactory to dynamically register metas {#meta-factory}

- [`gst_meta_factory_register()`][meta-factory-register] allows to dynamically register metas
  and store them in the registry by name. This is useful in combination with the `GstMeta`
  serialisation and deserialisation functionality introduced in GStreamer 1.24, for metas that
  are not provided by GStreamer core. If an element comes across a meta name that is not
  registered yet with GStreamer, it can check the registry and load the right plugin which will
  in turn register the meta with GStreamer. This is similar to how flag and enum types can be
  stored in the registry so that if during caps deserialisation an unknown enum or flag type is
  encountered, it can be loaded dynamically and registered with the type system before
  deserialisation continues.

  The `pbtypes` plugin in gst-plugins-base registers `GstAudioMeta` and `GstVideoMeta` in the
  registry so that e.g. `unixfdsrc` and other elements can make sure they get pulled in and
  registered with GStreamer before deserialising them.

[meta-factory-register]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstmetafactory.html?gi-language=c#gst_meta_factory_register

### App Sink and Source Library {#gstapp}

- **appsrc** and **appsink** gained support for a more bindings-friendly
  "simple callbacks" API that can be used instead of GObject signals (which have considerable overhead) or the normal callbacks API (which couldn't be used from most bindings).

### Audio Library {#gstaudio}

- added **support for 20-bit PCM audio stored in 32-bit containers**,
  both signed (**`S20_32`**) and unsigned (**`U20_32`**), each in
  little-endian and big-endian variants.

### Plugins Base Utils Library {#gstpbutils}

- Many minor improvements.

### Tag Library {#gsttag}

- Vorbis comments: parse EBU R128 tags

### Video Library and OpenGL Library {#gstvideo}

- Add DRM equivalents for various 10/12/16 bit SW-decoders formats

- New **`GstVideoMetaTransformMatrix`** that adds crop, scale, rotate,
  flip, shear and more meta transformations. The current "scaling" transformation
  doesn't work if either the input buffer is cropped or if any kinds of borders
  are added. And it completely falls down with more complex transformations like
  compositor.

- **`GstVideoOverlayCompositionMeta`**: handling of multiple video overlay composition metas
  on a single buffer has been fixed in lots of places (overlays and sinks). Many elements
  assumed there would only ever be a single overlay composition meta per buffer. For
  that reason `gst_buffer_get_video_overlay_composition_meta()` has been deprecated,
  so that elements have to iterate over the metas and handle multiple occurences of it.

#### New Raw Video Formats

- Add **more 10bit RGB formats** commonly used on ARM SoCs in GStreamer Video, OpenGL and Wayland,
  as well as in deinterlace and gdkpixbufoverlay:
    - **`BGR10x2_LE`**: packed 4:4:4 RGB (B-G-R-x), 10 bits for R/G/B channel and MSB 2 bits for padding
    - **`RGB10x2_LE`**: packed 4:4:4 RGB (R-G-B-x), 10 bits for R/G/B channel and MSB 2 bits for padding

- Add 10-bit 4:2:2 **`NV16_10LE40`** format, which is a fully-packed variant of `NV16_10LE32` and
  also known as `NV20` and is produced by Rockchip `rkvdec` decoders.

### GstPlay Library {#gstplay}

- GstPlay: Add **support for gapless looping**

## Miscellaneous performance, latency and memory optimisations {#optimisations}

- New **task pool GstContext to share a thread pool amongst elements in a pipeline for better resource
  management and performance**, especially for video conversion and compositing. This is currently only
  made use of automatically in the GStreamer Editing Services library.

- **glupload**: Implement **udmabuf uploader to share buffers between software decoders/sources and GPUs,
  display engines (wayland)**, and other dma devices (see above).

- **GstDeviceMonitor** now starts device providers in a **separate thread**. This **avoids blocking** the
  application when `gst_device_monitor_start()` is called, which avoids each app having to spawn
  a separate thread just to start device monitoring. This is especially important on Windows, where
  device probing can take several seconds or on macOS where device access can block on user input.
  A new `GST_MESSAGE_DEVICE_MONITOR_STARTED` is posted on the bus to signal to the application that
  the device monitor has completed its async startup.

- On Windows **audioresample** now has SIMD optimisations enabled also for the MSVC build.

- **audiomixmatrix** / **audioconvert**: sparse matrix LUT optimisation which uses precomputed LUTs for
  non-zero coefficients instead of blindly traversing all input/output channel combinations.

- As always there have been plenty of performance, latency and memory optimisations
  all over the place.

## Miscellaneous other changes and enhancements {#misc-changes}

- The **ALSA device provider** now supports enumerating virtual PCM sinks

- The **ASIO** device monitor can now detect dynamically added and removed devices by monitoring USB events.

## Tracing framework and debugging improvements {#tracing}

- There are **new hooks to track when buffers are queued or dequeued from**
  **buffer pools** in the tracing system.

- The **pad-push-timings tracer** gained a new **"write-log" action signal**

<!--
### New tracers

- None

-->

#### Dot tracer/viewer

- **Enhanced dots-viewer**: Major refactoring with modular JavaScript
  architecture, bundled dependencies (no more CDN), clickable pipeline
  references for navigation between related dot files, download SVG button,
  and improved UI/UX with better text handling and zoom fixes.

### Dot file pipeline graphs

- Dot file dumps of **pipeline graphs now show the list of active tracers**
  at the bottom along with the tracer configuration.

### Debug logging system improvements

#### GstLogContext to fine-tune logging output and reduce log message spam

- [`GstLogContext`][GstLogContext] is a new API to control logging behavior, particularly for implementing "log once" functionality and periodic logging. This helps avoid spamming logs with repetitive messages. This comes with a whole suite of new [`GST_CTX_*`][GST_CTX] debug log macros that take a context argument in addition to the usual arguments.

- A number of [`GST_{MEMDUMP,TRACE,LOG,DEBUG,INFO,WARNING,ERROR}_ONCE`][LOG_ONCE] convenience macros for logging something only once.

[GstLogContext]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstinfo.html?gi-language=c#GstLogContext
[GST_CTX]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstinfo.html?gi-language=c#GST_CTX_LOG
[LOG_ONCE]: https://gstreamer.freedesktop.org/documentation/gstreamer/gstinfo.html?gi-language=c#GST_LOG_ONCE_OBJECT

- The source code of elements and plugins has to be updated to make use of this new feature,
  so if there are any particular log messages in certain elements that you feel are particularly
  spammy, please feel free to file an issue in GitLab so we can see if it would make sense to
  use the new API there.

## Tools {#tools}

- **gst-inspect-1.0** now shows the type of each field when it prints caps
  and also pretty-prints tensor caps.

## GStreamer FFmpeg wrapper {#ffmpeg}

- The avdec video decoders have seen many improvements and fixes for their
  buffer pool and allocation query handling.

## GStreamer RTSP server {#rtsp}

- rtsp-client: Add a "pre-closed" signal which provides a way for an application
  to be notified when a connection is closed, before the client's sessions are
  cleaned up. This is useful when a client terminates its session improperly,
  for example, by sending a TCP RST.

- rtsp-stream-transport: expose new "timed-out" property. Upon RTCP timeout,
  rtpsession emits a signal that we can catch and then also expose the timed
  out state a property of the transport in order for users (such as rtspclientsink)
  to get notified about it.

- **rtspclientsink** now errors out on timeout.

## VA-API integration {#vaapi}

### VA plugin for Hardware-Accelerated Video Encoding and Decoding on Intel/AMD

- **vaav1enc**: Enable intrablock copy and palette mode.

- Lots of other improvements and bug fixes.

### GStreamer-VAAPI has been removed in favour of the va plugin

- **gstreamer-vaapi has been removed and is no longer updated going forward**
  Users who relied on gstreamer-vaapi are encouraged to migrate to the `va`
  plugin's elements at the earliest opportunity. It should still be possible
  to build old versions of gstreamer-vaapi against newer versions of GStreamer.

<!--

## GStreamer Video4Linux2 support {#v4l2}

- Nothing major?

-->

## GStreamer Editing Services and NLE {#ges}

- **Task Pool Context Support**: GESPipeline now supports task pool context
  handling for better resource management. It automatically creates and manages
  a GstSharedTaskPool with threads set to the number of processors, also
  allowing applications to provide their own shared task pool via context
  negotiation.

- **MT-Safe Controller API**: New
  `gst_timed_value_control_source_list_control_points()` function provides
  thread-safe access to control points, addressing use-after-free bugs in the
  previous API which returned references to internal structures.

- **OTIO Formatter Migration**: The OpenTimelineIO formatter has been moved from
  embedded GLib resources to a standalone Python plugin located in gst-python,
  simplifying the implementation and avoiding duplicated code.

- **Framepositioner Z-order Enhancements**: The z-order property is now
  controllable and exposed for manipulation, enabling dynamic adjustment of
  layer stacking order during timeline editing.

- **Clip Layer Movement Detection**: New `ges_clip_is_moving_between_layers()`
  API distinguishes actual layer moves from other operations like split/ungroup,
  with separate flags for track element freezing and layer movement.

- **GES Error Domain**: Added `ges_error_quark()` function for proper GError
  domain support, enabling automatic ErrorDomain implementation generation in
  language bindings.

- **Timeline Error Reporting**: Added GError parameter to
  `ges_base_bin_set_timeline()` for proper error reporting when timeline setup
  fails.

- Various bug fixes for memory leaks, frame position calculations with
  non-square pixel aspect ratios, and control binding handling.


## GStreamer validate {#validate}

- **New `check-last-frame-qrcode` action type**: New action type (from the Rust
  validate plugin) to validate QR code content in video frames. Supports exact
  string matching for single or multiple QR codes, and JSON field validation.

- **Override Severity Levels**: New `overrides` parameter in the `meta` action
  type allows changing issue severity levels during test execution. Tests can
  now pass when encountering known issues by downgrading severity from critical
  to warning/issue/ignore.

- **Enhanced dots-viewer** (see dots-viewer section above)

- **SSIM Validation Improvements**: Changed validation to check all images
  before reporting errors instead of stopping at the first error.

- **Reverse Playback Validation**: Changed segment.time mismatch from critical
  to warning for reverse playback scenarios, acknowledging the additional
  complexity demuxers face during reverse playback.

- **Launcher Improvements**: Log files for passing tests are now removed by
  default to reduce storage usage (with option to keep them), and debug log
  colors are now supported when redirected to files.

- **Python 3.14 Compatibility**: Fixed file:/// URI generation for Python 3.14
  with proper RFC 8089 compliance.

- Various bug fixes for scenario handling, memory leaks, and improved backward
  compatibility with GLib 2.64.

## GStreamer Python Bindings {#python}

gst-python is an extension of the regular GStreamer Python bindings based on
gobject-introspection information and PyGObject, and provides "syntactic sugar"
in form of overrides for various GStreamer APIs that makes them easier to use
in Python and more pythonic; as well as support for APIs that aren't available
through the regular gobject-introspection based bindings, such as e.g.
GStreamer's fundamental GLib types such as `Gst.Fraction`, `Gst.IntRange` etc.

- More **pythonic API for analytics**

- Type annotations have been updated in [PyGObject-stubs](https://pypi.org/project/PyGObject-stubs/).

- Writability of `Gst.Structure`, `Gst.Caps` and other objects has been improved.
  * `caps.writable_structure()` now returns a ContextManager inside of which
     the returned Gst.Structure can be modified.
  * `obj.make_writable()` makes any MiniObject writable.
  * Pad probe callbacks now has `info.writable_object()` and `info.set_object()`
    to modify objects inside the callback.
- Breaking change: `Gst.ElementFactory.make` and `Gst.Bin.make_and_add` now
  raise `Gst.MissingPluginError` exception when the element is not found.

## GStreamer C# Bindings {#csharp}

- The C# bindings have been updated for the latest GStreamer 1.28 APIs.

## GStreamer Rust Bindings and Rust Plugins {#rust}

The GStreamer Rust bindings and plugins are released separately with a different
release cadence that's tied to the gtk-rs release cycle.

The latest release of the bindings (0.24) has already been updated for the new
GStreamer 1.28 APIs, and works with any GStreamer version starting from 1.14.

`gst-plugins-rs`, the module containing GStreamer plugins written in Rust,
has also seen lots of activity with many new elements and plugins.

The GStreamer 1.28 binaries will be tracking the `main` branch of `gst-plugins-rs`
for starters and then track the 0.15 branch once that has been released (around
the end of February 2026). After that, fixes from newer versions will be
backported as needed into the new 0.15 branch for future 1.28.x bugfix releases.

Rust plugins can be used from any programming language. To applications,
they look just like a plugin written in C or C++.

### New Rust elements {#rust-elements}

- New **icecastsink element with AAC support** that is similar in functionality
  to the existing shout2send element but also supports AAC, which upstream
  libshout is not planning to support.

- New **audio source separation element based on demucs** (see above).

- New **Deepgram speech-to-text transcription** plugin,
  **ElevenLabs voice cloning element** and  **textaccumulate** element. See
  [Speech to Text, Translation and Speech Synthesis](#stt-translations-and-speech-synthesis)
  section above.

- New **analytics combiner and splitter elements** for batch metas (see above).

- New **mpa robust RTP depayloader**, **L8/L16/L24** raw audio payloaders and depayloaders and **SMPTE ST291** ancillary data payloader and depayloader.

- New **GIF decoder** element that supports looping.

- New **ST-2038 ancillary data combiner and extractor elements** (see above)

- Added a **burn-based YOLOX inference element and a YOLOX tensor decoder**

- s302mparse: Add new **S302M audio parser**

- New **Rust validate plugin** with a **check-last-frame-qrcode action**.

<!--
### Other improvements {#rust-other-improvements}

- to be filled in
-->

For a full list of changes in the Rust plugins see the
[gst-plugins-rs ChangeLog][rs-changelog] between versions 0.14
(shipped with GStreamer 1.26) and current `main` (soon `0.15`) branch
(shipped with GStreamer 1.28).

Note that at the time of GStreamer 1.28.0 gst-plugins-rs 0.15 was not
released yet and the git `main` branch was included instead (see above).

[rs-changelog]: https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/blob/main/CHANGELOG.md

## Build and Dependencies {#build-and-deps}

- Meson >= 1.4 is now required for all modules

- liborc >= 0.4.42 is strongly recommended

- libnice >= 0.1.23 is now required for the WebRTC library.

- The `closedcaption` plugin in gst-plugins-bad no longer depends on pangocairo after
  removal of the `cc708overlay` element (see above).

- Please also note plugin removals and deprecations.

### Monorepo build

- Updated wraps, incl. glib: cairo, directxmath, expat, fdk-aac, ffmpeg, flac,
  freetype2, gdk-pixbuf, gtest, harfbuzz, json-glib, lame, libjpeg-turbo, libnice,
  libopenjp2, libpng, libsrtp2, libxml2, nghttp2, ogg, pango, pcre2, pygobject,
  soundtoch, sqlite3, wayland-protocols, zlib.

- Added wraps: librsvg, svtjpegxs

<!--

### gstreamer-full

- Nothing major

-->

### Development environment

- Local pre-commit checks via git hooks have been moved over to `pre-commit`,
  including the code indentation check.

- Code indentation checking no longer relies on a locally installed copy of
  GNU indent (which had different outcomes depending on the exact version
  installed). Instead, pre-commit will automatically install the gst-indent-1.0
  indentation tool through pip, which also works on Windows and macOS.

- A pre-commit hook has been added to check documentation cache updates and
  since tags.

- Many meson wrap updates, including to FFmpeg 7.1 (FFmpeg 8.0 is pending)

- The uninstalled development environment should work better on macOS now,
  also in combination with homebrew (e.g. when libsoup comes from homebrew).

- New `python-exe` Meson build option to override the target Python installation
  to use. This will be picked up by the `gst-python` and `gst-editing-sevices`
  subprojects.

## Platform-specific changes and improvements {#platform-specific}

### Android {#android}

- **Overhaul hw-accelerated video codecs detection**:

    - Android 10 (API 29) added support for `isHardwareAccelerated()` to
      `MediaCodecInfo` to detect whether a particular MediaCodec is backed by
      hardware or not. We can now use that to ensure that the video hw-codec
      is rank `PRIMARY+1` on Android, since using a software codec for video is
      simply not feasible most of the time.

    - If we're not able to detect `isHardwareAccelerated()`, perhaps because
      the Android API version is too old, we try to use the codec name as
      a fallback and also rank as `PRIMARY+1` the `c2.android`, `c2.exynos` and
      `c2.amlogic` audio codecs alongside `OMX.google`, because they are known-good.

### Apple macOS and iOS {#apple}

- **VP9 and AV1 hardware-accelerated video decoding** support

- Support for **10-bit HEVC encoding**

- Implement keyboard, mouse, and scroll wheel navigation event
  handling for the OpenGL Cocoa backend.

### Windows {#windows}

#### GStreamer Direct3D12 integration {#d3d12}

- New elements:
    - [d3d12interlace][d3d12interlace]: A Direct3D12 based **interlacing** element
    - [d3d12overlaycompositor][d3d12overlaycompositor]: A Direct3D12-based **overlay composing** element
    - [d3d12fisheyedewarp][d3d12fisheyedewarp]: A Direct3D12-based **fisheye dewarping** element
    - [d3d12remap][d3d12remap]: A Direct3D12-based UV coordinate remapping element

- Upload/download optimisations via a staging memory implementation

- **d3d12swapchainsink** improvements:
    - added a "last-rendered-sample" action signal to retrieve the last rendered frame
    - added "uv-remap" and "redraw" action signals

[d3d12interlace]: https://gstreamer.freedesktop.org/documentation/d3d12/d3d12interlace.html#d3d12interlace
[d3d12overlaycompositor]: https://gstreamer.freedesktop.org/documentation/d3d12/d3d12overlaycompositor.html?gi-language=c
[d3d12fisheyedewarp]: https://gstreamer.freedesktop.org/documentation/d3d12/d3d12fisheyedewarp.html?gi-language=c
[d3d12remap]: https://gstreamer.freedesktop.org/documentation/d3d12/d3d12remap.html?gi-language=c

#### Windows inter process communication {#win32ipc}

- The **Windows IPC plugin gained support for passing generic data** in addition to
  raw audio/video, and various new properties. It also serialises metas now where that
  is supported.

#### Windows audio {#wasapi2}

- **wasapi2**: add **support for dynamic audio device switching, exclusive mode and format negotiation**,
  in addition to device provider improvements and latency enhancements.

- **Disable all audio device providers except wasapi2** by default (by setting the
  others' rank to NONE). We had too many device providers outputting duplicate device
  entries, and it wasn't clear to people what they should be using. After the recent
  device switching work done on WASAPI2, there is no reason to use directsound anymore.

<!--

### Linux {#linux}

- Many improvements which are described in other sections.

-->


### Cerbero {#cerbero}

Cerbero is a meta build system used to build GStreamer plus dependencies on platforms where dependencies are not readily available, such as Windows, Android, iOS, and macOS. It is also used to create the GStreamer Python Wheels.

#### General improvements

- **New features:**

  - Support for generating Python wheels for macOS and Windows
    - These will be uploaded to PyPI, currently [blocked on PyPI](https://github.com/pypi/support/issues/8847)
  - Support for iPhone Simulator on ARM64 macOS, via the new iOS xcframework
  - Inno Setup is now used for Windows installers, which also bundle the MSVC runtime
  - An installer is now shipped for Windows ARM64, built using MSVC
  - GTK4 is now shipped on macOS and Windows (MSVC and MinGW)
  - Smaller binary sizes of Rust plugins on all platforms except macOS and iOS
  - Linux builds now integrate better with system dependencies
  - Debuginfo is now correctly shipped on Windows and macOS

- **API/ABI changes:**

  - Android NDK r25 is now used, targeting API level 24 (Android 7.0)
  - Merge modules are no longer shipped for Windows
  - Windows installers are no longer MSIs
  - The legacy iOS framework with iPhone ARM64 and iPhoneSimulator x86_64 binaries is now **deprecated**. It will be removed in the next release. Please use the new iOS xcframework which supports iPhone ARM64 and iPhoneSimulator ARM64+x86_64.

- **Plugins added:**

  - `pbtypes` is now shipped on all platforms
  - `curl` is now shipped on all platforms except iOS and Android
  - `lcevcdec` is now shipped on all platforms except Windows ARM64 and Windows 32-bit x86
  - `svtjpegxs` is now shipped on Linux and Windows, only on 64-bit
  - `unixfd` is now shipped on all platforms except Windows
  - `mediafoundation` is now shipped additionally on MinGW
  - `wasapi2` is now shipped additionally on MinGW
  - New Rust plugins on all platforms except Windows ARM64:
    - `analytics`
    - `audioparsers`
    - `burn`
    - `demucs`
    - `elevenlabs`
    - `gopbuffer`
    - `hlsmultivariantsink`
    - `icecastsink`
    - `mpegtslive`
    - `raptorq`
    - `speechmatics`
    - `streamgrouper`
    - `vvdec`

- **Plugins changed:**

  - `mp4` and `fmp4` plugins have been merged into `isobmff`

- **Development improvements**:

  - Debuginfo is now correctly shipped on Windows and macOS
  - Support for iPhone Simulator on ARM64 macOS, via the new iOS xcframework

- **Known issues**:

  - [cerbero: Rust plugins fail to link with Xcode 26 on macOS](https://gitlab.freedesktop.org/gstreamer/cerbero/-/issues/538)
  - [cerbero: Rust plugins are not shipped in the Windows ARM64 installer](https://gitlab.freedesktop.org/gstreamer/cerbero/-/issues/548)
  - [cerbero: Android devices with API level >= 30 cannot play tutorials 4 or 5](https://gitlab.freedesktop.org/gstreamer/cerbero/-/issues/529) -- Fix aimed for 1.28.1
  - [cerbero: Missing pkg-config for macOS in the Android release](https://gitlab.freedesktop.org/gstreamer/cerbero/-/issues/522)

## Documentation improvements {#docs}

- Added a **Windows section** to "building from source" page

- New **Python tutorials for dynamic pipelines** and time handling

- The **Android tutorials were updated**: provided projects were updated to Gradle 8.11 and API level 24

- Updates of the **Machine Learning and Analytics design documentation** and the **GstMeta design docs**

## Possibly Breaking Changes {#breaking-changes}

- The MXF muxer and demuxer used to have direct support for standalone closed caption streams
  (`closedcaption/x-cea-708`) as ancillary data, but that was removed in favour of more generic
  ST 2038 ancillary metadata which is a better fit for how the data is stored internally and
  also supports generic ancillary metadata. Closed captions can still be stored or extracted
  by using the ST 2038 elements from the Rust plugins module. Also see the MXF section above.

- Analytics: Previously it was guaranteed that there is only ever up to one `GstTensorMeta`
  per buffer. This is no longer true and code working with `GstTensorMeta` must be able to
  handle multiple `GstTensorMeta` now (after this [Merge Request](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/9564),
  which was apparently backported into 1.26 as well).

- The thread ID reported in debug logs is no longer prefixed with a `0x` on Windows, Linux and
  FreeBSD platforms. This change can potentially break log parsers. GstDebugViewer was adapted accordingly.

- Python bindings: `Gst.ElementFactory.make` and `Gst.Bin.make_and_add` now
  raise `Gst.MissingPluginError` exception when the element is not found.


## Known Issues {#known-issues}

- There are some [open issues with the Apple hardware-accelerated AV1 decoding][vtdec-av1-issues],
  which we hope will be fixed in due course. Please let us know if you run into them and can
  test patches.

[vtdec-av1-issues]: https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4768

- Autoplugging LCEVC H.264/H.265/H.266 streams is currently disabled until [an issue][lcevc-issue]
  with decodebin3 and non-LCEVC streams has been resolved. It is still possible to re-enable this
  locally by overriding the rank of `lcevch26*decodebin` using the `GST_PLUGIN_FEATURE_RANK`
  environment variable.

[lcevc-issue]: https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4870

## Statistics {#statistics}

- 3548 commits
- 1765 Merge requests merged
- 476 Issues closed
- 190+ Contributors

- more than 35% of all commits and Merge Requests were in Rust modules/code

- 5430 files changed
- 395856 lines added
- 249844 lines deleted
- 146012 lines added (net)

## Contributors {#contributors}

Aaron Boxer, Abd Razak, Adrian Perez de Castro, Adrien Plazas,
Albert Sjolund, Aleix Pol, Alexander Slobodeniuk, Alicia Boya García,
Alyssa Ross, Amotz Terem, Amy Ko, Andoni Morales Alastruey,
Andrew Yooeun Chun, Andrey Khamukhin, anonymix007, Arnout Engelen,
Artem Martus, Arun Raghavan, Ben Butterworth, Biswapriyo Nath, Brad Hards,
Brad Reitmeyer, Branko Subasic, Camilo Celis Guzman, Carlos Bentzen,
Carlos Falgueras García, Carlos Rafael Giani,
César Alejandro Torrealba Vázquez, Changyong Ahn, Chengfa Wang,
Christian Gräfe, Christo Joseph, Christopher Degawa, Christoph Reiter,
Daniel Almeida, Daniel Morin, David Maseda Neira, David Monge,
David Smitmanis, Denis Shimizu, Derek Foreman, Detlev Casanova,
Devon Sookhoo, Diego Nieto, Dominique Leroux, DongJoo Kim, Dongyun Seo,
Doug Nazar, Edward Hervey, Ekwang Lee, eipachte, Eli Mallon, Elliot Chen,
Enock Gomes Neto, Enrique Ocaña González, Eric, Eva Pace, F. Duncanh,
François Laignel, Gang Zhao, Glyn Davies, Guillaume Desmottes,
Gustav Fahlen, Haejung Hwang, Haihua Hu, Havard Graff, Hanna Weiß,
He Junyan, Hou Qi, Hyunjun Ko, Ian Napier, Inbok Kim, Jaehoon Lee,
Jakub Adam, James Cowgill, Jan Alexander Steffens (heftig), Jan Schmidt,
Jan Tojnar, Jan Vermaete, Jaslo Ziska, Jeehyun Lee, Jeffery Wilson,
jeongmin kwak, Jeongmin Kwak, Jerome Colle, Jiayin Zhang, Jihoon Lee,
Jochen Henneberg, Johan Sternerup, Jonathan Lui, Jordan Petridis,
Jordan Yelloz, Jorge Zapata, Julian Bouzas, Kevin Scott, Kevin Wolf,
L. E. Segovia, Linus Svensson, Loïc Le Page, Manuel Torres,
Marc-André Lureau, Marc Leeman, Marek Olejnik, Mark Nauwelaerts,
Marko Kohtala, Markus Hofstaetter, Mathieu Duponchelle, Matteo Bruni,
Matthew Semeniuk, Matthew Waters, Max Goltzsche, Mazdak Farzone,
Michael Grzeschik, Michael Olbrich, Michiel Westerbeek, Monty C,
Muhammad Azizul Hazim, Nicholas Jin, Nicolas Dufresne, Nirbheek Chauhan,
Norbert Hańderek, Ognyan Tonchev, Ola Fornander, Olivier Blin,
Olivier Crête, Oz Donner, Pablo García, Patricia Muscalu, Patrick Fischer,
Paul Fee, Paweł Kotiuk, Paxton Hare, Peter Stensson, pfee, Philippe Normand,
Piotr Brzeziński, Piotr Brzeziński, Pratik Pachange, Qian Hu (胡骞),
r4v3n6101Rafael Caricio, Raghavendra Rao, Rares Branici,
Ratchanan Srirattanamet, Razvan Grigore, Rick Ye, Rinat Zeh,
Robert Ayrapetyan, Robert Mader, Ross Burton, Ruben Gonzalez, Ruben Sanchez,
Samuel Thibault, Sanchayan Maity, Santiago Carot-Nemesio, Santosh Mahto,
Sebastian Dröge, Seungha Yang, Shengqi Yu (喻盛琪), Sjoerd Simons,
Slava Sokolovsky, Stefan Andersson, Stefan Dangl, Stéphane Cerveau, stevn,
Sven Püschel, Sylvain Garrigues, Taruntej Kanakamalla, Teus Groenewoud,
Théo Maillart, Thibault Saunier, Tim-Philipp Müller, Tjitte de Wert,
Tobias Schlager, Tobias Koenig, Tomasz Mikolajczyk, Tulio Beloqui,
Val Packett, Vasiliy Doylov, Víctor Manuel Jáquez Leal,
Vincent Beng Keat Cheah, Vineet Suryan, Vivia Nikolaidou, Vivian Lee,
Vivienne Watermeier, Wilhelm Bartel, William Wedler, Wim Taymans,
Xavier Claessens, Yun Liu,

... and many others who have contributed bug reports, translations,
sent suggestions or helped testing. Thank you all!

## Stable 1.28 branch

After the 1.28.0 release there will be several 1.28.x bug-fix releases which
will contain bug fixes which have been deemed suitable for a stable branch,
but no new features or intrusive changes will be added to a bug-fix release
usually. The 1.28.x bug-fix releases will be made from the git 1.28 branch,
which is a stable release series branch.

### 1.28.1 {#1.28.1}

The first 1.28 bug-fix release (1.28.1) was released on 26 February 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.0 and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.1

 - Various [security fixes][security] and playback fixes
 - Add new whisper-based speech-to-text transcription element
 - Add new debugseimetainserter plugin for testing SEI meta insertion
 - Fix scaling and resizing with UIView on EAGL and Vulkan
 - Reverse playback and gap handling fixes in various components
 - avviddec: Handle field/order changes in mixed interlace mode
 - awstranscriber2: workaround for suspected Rust SDK regression
 - cudaupload, cudadownload: Fix CUDA/GL interop copy path
 - decodebin3: Fix switch to smaller collections and improve collection change on existing pad
 - devenv: Add a subproject for providing the LunarG MoltenVK SDK
 - livesync: fixes and reverse playback handling; ignore upstream latency when upstream is not live
 - objectdetectionoverlay: add support for rotated bounding boxes
 - qml6glsrc: Fix rendering of scene with clipped items
 - speechmatics: allow configuring audio events such as detecting applause, laughter and music
 - livekit webrtc: emit session-requested only for Producer role
 - tsdemux: Fix Continuity Counter handling and handle clock change/resets without skew correction
 - v4l2: Add support for AV1 stateful V4l2 decoder
 - vpxdec: Support downstream pools with alignment requirements
 - vtdec, vtenc: Lots of Apple VideoToolbox decoder and encoder fixes
 - applemedia build improvements, patches for tvOS support, tvos cross file 
 - wavpack: Fix handling of format changes, extend parser with new features, handle non-S32 samples
 - webrtcsink: allow specifying custom headers to signalling server
 - webrtcsink: negotiate profile and level for input encoded in H.264
 - webrtcsrc: add request type pads and allow sending encoded data downstream
 - cerbero: wheel: Add a new `gstreamer_meta` package with fewer deps
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [aggregator: Handle gap event before segment](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10789)
 - [aggregator: Various introspection annotations / docs fixes for vfuncs](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10723)
 - [basesink: Race condition when pausing can cause `render()` to not block on prerolling but process buffers like in PLAYING state](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4846)
 - [bitwriter: Steal owned data in reset_and_get_data()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10805)
 - [caps: Fix the features leak in gst_caps_append_structure_full](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10689)
 - [filesink: Report write error correctly on Windows](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10758)
 - [gst: Add explanatory comment to call_async implementation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10872)
 - [input-selector: fix several shortcomings](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10621)
 - [multiqueue: reverse playback: use segment stop position as start time](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10770)
 - [registry: Skip .dSYM bundles when loading plugins, try 2](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10853)
 - [typefindfunctions: Promote y4m_typefind](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10632)
 - [gst-stats: Also allow ANSI colored logs without 0x in front of the thread id](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10857)
 - [Fix a couple of new const-ness warnings around strstr() usage, out-of-bounds read in PTP clock and uninitialized variable compiler warning](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10656)

#### gst-plugins-base

 - [Fix scaling and resizing with UIView on EAGL and Vulkan](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10669)
 - [audiobuffersplit: Various smaller fixes and implement handling of negative rates correctly](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10670)
 - [audiodecoder / videodecoder: Fix gap event handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10750)
 - [compositor: Do copy_metas also for background frame](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10825)
 - [decodebin3: Fix switch to smaller collections](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10674)
 - [decodebin3: Improve handling collection change on existing pad](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10638)
 - [input-selector: fix several shortcomings](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10621)
 - [playsink: unref color balance channels with g_object_unref()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10710)
 - [riff: Correctly check that enough RGB palette data is available](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10892)
 - [rtp: Add mappings for H266 and AV1 encoding-names](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10661)
 - [rtsp: Validate transport parameter parsing in RFC 2326](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10717)
 - [typefindfunctions: Promote y4m_typefind](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10632)
 - [video-converter: Do not transform_metas with 0 width or height](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10833)
 - [videodecoder: Handle recovery from temporary reordered output](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10692)
 - [videofilter: Add VIDEO_ALIGNMENT to downstream pool](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10811)
 - [Fix a couple of new const-ness warnings around strstr() usage, out-of-bounds read in PTP clock and uninitialized variable compiler warning](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10656)
 - [Various element factory metadata fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10729)
 
#### gst-plugins-good

 - [qml6glsrc: Fix rendering of scene with clipped items](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10678)
 - [qtdemux: Don't ignore flow return when pushing queued buffers downstream](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10680)
 - [qtdemux: Fix out-of-bounds read when parsing PlayReady DRM UUIDs](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10890)
 - [qtdemux: Make sure to not output the same samples multiple times in reverse playback mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10690)
 - [qtdemux: Push raw audio/video buffers downstream in reverse order if rate < 0](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10708)
 - [qtdemux: Set the segment position to the start on EOS in reverse playback mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10629)
 - [rtpqdm2depay: error out if anyone tries to use this element](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10897)
 - [rtpsource: Add locking for receive reports table](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10700)
 - [rtspsrc: Set new mki in the encoder upon crypto update](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10756)
 - [rtspsrc: fix Memory leak in gst_rtspsrc_close() when GST_RTSP_EEOF error occurs](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10768)
 - [rtspsrc: Not handling valid RTP-Info headers for RTSP 2.0](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/3064)
 - [v4l2: Add support for AV1 stateful V4l2 decoder](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10664)
 - [vpxdec: Support downstream pools with alignment requirements](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10666)
 - [wavpack: Fix handling of format changes, extend parser with new features, handle non-S32 samples in all variations](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10707)
 - [wavparse: Avoid integer overflow and out-of-bounds read when parsing adtl chunks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10903)
 - [Various element factory metadata fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10729)
 - [meson: Fix libxml2 not building due to wrong option type](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10618)

#### gst-plugins-bad

 - [Fix scaling and resizing with UIView on EAGL and Vulkan](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10669)
 - [GstPlay: fix segmentation fault due to use after free](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10660)
 - [ajasink: Only allow 6 / 8 / 16 audio channels](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10624)
 - [ajasinkcombiner: Only forward the segment events from the video sinkpad](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10748)
 - [analytics: Fix dims_order handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10862)
 - [applemedia: Fix vtenc draining logic, port other existing fixes between vtdec and vtenc](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10860)
 - [applemedia: elements can now be individually registered with gst-full](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10828)
 - [applemedia build improvements, patches for tvOS support, tvos cross file](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10866)
 - [asiosink: Fill silence when paused](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10830)
 - [asio: asiosink can not handle pause event properly and generates noise when paused.](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4909)
 - [audiobuffersplit: Various smaller fixes and implement handling of negative rates correctly](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10670)
 - [audiobuffersplit: fix reverse playback](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10712)
 - [ccconverter: Reset counters on flush-stop](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10845)
 - [cea608mux: fix overflow when calculating output PTS](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10726)
 - [codecs: v4l2: Add short and long term ref sets support in v4l2 codecs](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10851)
 - [codectimestamper: Fix latency query handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10653)
 - [cudaupload, cudadownload: Fix CUDA/GL interop copy path](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10620)
 - [decklink: Explicitly use cpp_std=c++11 for decklink](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10804)
 - [dvbsuboverlay: Add missing bounds checks to the parser everywhere](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10894)
 - [h264,h265ccextractor: Fix framerate in initial caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10841)
 - [h265parser: Validate num_decoding_units_minus1 in pic_timing SEI](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10904)
 - [h266parser: Fix APS ID bounds check in APS parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10899)
 - [h266parser: Fix out of bounds write when parsing pic_timing SEI](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10901)
 - [h266parser: Validate tile index bounds in picture partition parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10898)
 - [jpegparser: boundary checks before copying it](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10896)
 - [mpeghdec: memory leak fix in MPEG-H Audio decoder plugin](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10687)
 - [mpegtspacketizer: Handle clock change/resets without skew correction](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10635)
 - [mxfdemux: always send a segment before sending eos or segment-done](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10650)
 - [mxfdemux: fix gst_mxf_demux_pad_get_stream_time ()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10633)
 - [objectdetectionoverlay: add support for rotated bounding boxes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10671)
 - [openh264enc: remove broken drain and simplify handle_frame](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10739)
 - [tsdemux: Fix Continuity Counter handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10643)
 - [tsmux: reduce noise for DEBUG log level](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10736)
 - [v4l2: Add support for AV1 stateful V4l2 decoder](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10664)
 - [vabasetransform: copy buffer's metadata at copy when import buffer](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10810)
 - [vavp8enc: set color format chroma](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10806)
 - [vkav1dec: fix to set SavedOrderHints properly](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10846)
 - [vtdec: Avoid busy looping when queue length is smaller than DPB size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10827)
 - [vtdec: Don't re-create session if only the framerate changed](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10702)
 - [vtdec: Fix CM memory leak due to incorrect unref](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10794)
 - [vtdec: Fix race condition when negotiating during playback](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10715)
 - [vtdec: Reverse playback fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10654)
 - [vtdec: Seeking to a frame with a simple pipeline causes a hang for some (ProRes only?, MOV-only?) videos in macOS (arm64, x86_64)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4861)
 - [vtdec: Fix wrong DPB size check in the output loop](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10863)
 - [vtenc: Fix DTS offset calculation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10873)
 - [vulkan: load video function pointers conditionally based on codec operation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10773)
 - [wayland: Fix CLAMP operation of maxFALL and maxCLL](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10685)
 - [waylandsink: make gst_wl_window_commit_buffer handle NULL buffers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10793)
 - [webrtc: sink floating refs of ICE transports](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10627)
 - [webrtcbin: Check the presence of encoding-name fields in answer caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10662)
 - [zxing: Fix version check for zxing-cpp 3.0.1](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10813)
 - [Fix a couple of new const-ness warnings around strstr() usage, out-of-bounds read in PTP clock and uninitialized variable compiler warning](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10656)
 - [meson: Add a subproject for providing the LunarG MoltenVK SDK](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10752)
 - [meson: Fix libxml2 not building due to wrong option type](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10618)
 - [Minimal support for compiling with zxing-cpp 3.x](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10799)
 - [Various element factory metadata fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10729)
 - [gst-plugins-bad is incompatible with zxing-cpp 3.0.0+](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4893)

#### gst-plugins-ugly

 - [asfdemux: Error out on files with more than 32 streams](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10891)
 - [rmdemux: Check if new video fragment overflows the fragment storage before storing it](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10893)

#### GStreamer Rust plugins

 - [audio: add new whisper-based transcription element](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2851)
 - [aws: Don't run whole GStreamer tests in a tokio runtime](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2883)
 - [awstranscriber2: workaround suspected rust SDK regression](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2849)
 - [Block on a tokio runtime if available instead of going via futures::executor()](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2835)
 - [debugseimetainserter: add new plugin for testing SEI meta insertion](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2756)
 - [demucs: document how to build with a specific python version](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2871)
 - [demucs: Don't fail if std deviation of the input is too close to zero](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2872)
 - [demucs: improve url doc](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2868)
 - [demucs: pin python 3.13 in uv setup](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2867)
 - [demucs, speechmatics: don't take stream lock on FlushStart](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2869)
 - [elevenlabs,speechmatics: fix license](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2863)
 - [isobmff: add support for bayer video formats](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2855)
 - [isomp4mux: Improving level indicator in vpcC for vp8/vp9 with helpers in pbutils](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2815)
 - [livesync: fixes & reverse playback handling](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2830)
 - [livesync: ignore upstream latency when upstream is not live](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2877)
 - [polly: don't panic when no caps were received before first buffer](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2879)
 - [polly: fix panic in async send()](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2838)
 - [rtpav1pay: insert sequence header if a keyframe is missing it](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2902)
 - [rtprecv: Don't panic if no buffers of a bufferlist can be directly forwarded](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2844)
 - [rtprecv: Various improvements and bugfixes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2852)
 - [rtpsend: send mandatory events on the rtcp srcpad before sending the first buffer](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2904)
 - [rtpsmpte291depay: Drop the current packet after processing if it was empty](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2875)
 - [rtp: smpte291: Use upper-case encoding-name](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2865)
 - [rtp: smpte291: Use video as media type instead of application](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2847)
 - [speechmatics: allow configuring audio events](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2837)
 - [st2038combiner: Sort by line and then horizontal offset](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2873)
 - [st2038combiner: Various minor fixes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2857)
 - [transcriberbin: forward handled error messages as warning messages](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2839)
 - [transcriberbin: fix latency reported when transcriber=translationbin](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2885)
 - [transcribers: Ignore return value when pushing gap events](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2840)
 - [webrtc-api: Report pressed mouse buttons as modifiers](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2860)
 - [webrtc/livekit: emit session-requested only for Producer role](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2807)
 - [webrtcsink: allow specifying custom headers to signalling server](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2882)
 - [webrtcsink: multiple improvements](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2842)
 - [webrtcsink: negotiate profile and level for input encoded in H.264](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2658)
 - [webrtcsrc: add request type pads](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2796)
 - [webrtcsrc: allow sending encoded data downstream](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2786)
 - [cargo_wrapper: Add nasm dir to path only if needed](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2903)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2834)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2853)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2891)

#### gst-libav

 - [audiodecoder / videodecoder: Fix gap event handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10750)
 - [avviddec: Allow stride changes for some decoders](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10663)
 - [avviddec: Fix handling of mixed interlaced content](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10879)
 - [avviddec: Handle field/order changes in mixed interlace mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10696)
 - [avvidcmp: set colorimetry on AVFrame](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10665)
 - [libav: Don't process lines that won't be outputted in the debug log](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10815)
 - [Various element factory metadata fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10729)

#### gst-rtsp-server

 - [rtspclientsink: don't error out when stream transport notifies timeout](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10864)
 - [rtspclientsink <-> MediaMTX times out when migrating to 1.28](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4911)

#### gstreamer-sharp

 - No changes

#### gst-python

 - [More Python typing fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10625)

#### gst-editing-services

 - [meson: Fix libxml2 not building due to wrong option type](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10618)

#### gst-devtools, gst-validate + gst-integration-testsuites

 - [Update Rust dependencies](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10870)

#### gst-examples

 - [Update Rust dependencies](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10870)

#### gstreamer-docs

 - No changes

#### Development build environment

 - [Add a Meson subproject for providing the LunarG MoltenVK SDK](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10752)
 - [Fix support for cross-compiling to iOS and add a cross file for it, remove HAVE_IOS, port to tvOS](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10807)
 - [pcre2.wrap: Add patch to fix the build on non-macOS Apple platforms](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10741)
 - [Revert "pygobject: Update to 3.55.0"](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10732)

#### Cerbero build tool and packaging changes in 1.28.1

 - [Add environment variable for building run with background priority](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2137)
 - [Rename vaapi variant to va and by default on Linux, test built plugins correctly on CI](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2135)
 - [fetch: use the Oven for parsing the dependency tree](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2118)
 - [fetch-package` may not fetch all dependencies needed for `package`](https://gitlab.freedesktop.org/gstreamer/cerbero/-/issues/125)
 - [filesprovider: Check missing files at the recipe level on CI runs](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2109)
 - [glib: Upstream old iOS GIO_MODULE_DIR hack](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2095)
 - [gtk.recipe: Enable gstreamer media backend on Windows](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2125)
 - [gst-plugins-rs: pin to 0.15 branch for 1.28](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2134)
 - [inno: Fix incorrect MSVC redistributable when cross-building for Arm64](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2096)
 - [inno: Restrict usage to native Windows as exposed by sys.platform](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2119)
 - [libpng: update to 1.6.55](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2101)
 - [osx-framework: Add missing gstreamer libraries](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2129)
 - [osx: fix file duplication in .pkg payloads](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2117)
 - [pygobject.recipe: Fix overflow when comparing GstMessageType on Windows](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2098)
 - [wheel: Add a new gstreamer_meta package with fewer deps](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2097)
 - [wheels: Add proper description / long_description](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2112)
 - [wheels: Don't raise an exception if cli exits with non-zero code](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2128)
 - [wheels: Use static python requires for all wheels](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2124)
 - [wheel: Add debuginfo wheel](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2136)
 - [x265: drop common source recipe](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2123)
 - [Bump up to NDK 29 and pin cpp_std to c++11 in opencore-amr](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2111)
 - [Update to Rust 1.93 / cargo-c 0.10.20](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2094)

#### Contributors to 1.28.1

Adrian Perez de Castro, Andrey Sidorov, Axxel, Carlos Bentzen, Christian Gräfe,
Daniel Morin, Deepa Guthyappa Madivalara, Detlev Casanova, Dominique Leroux,
Edward Hervey, François Laignel, Guillaume Desmottes, He Junyan, Hyunjun Ko,
Jakub Adam, Jan Alexander Steffens (heftig), Jeongmin Kwak, L. E. Segovia,
Mathieu Duponchelle, Matthew Waters, Monty C, Nicolas Dufresne, Nirbheek Chauhan,
Ognyan Tonchev, Peter Stensson, Philippe Normand, Piotr Brzeziński, Rinat Zeh,
Robert Mader, Ruben Gonzalez, Sebastian Dröge, Seungha Yang, Sjoerd Simons,
Stéphane Cerveau, Sven Püschel, Taruntej Kanakamalla, Thibault Saunier,
Tim-Philipp Müller, Tobias Koenig, Víctor Manuel Jáquez Leal, Vivia Nikolaidou,
Xabier Rodriguez Calvar, Xavier Claessens, Xi Ruoyao,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.1

- [List of Merge Requests applied in 1.28.1](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.1)
- [List of Issues fixed in 1.28.1](https://gitlab.freedesktop.org/groups/gstreamer/-/issues?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.1)

### 1.28.2 {#1.28.2}

The second 1.28 bug-fix release (1.28.2) was released on 07 April 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.2

 - Various [security fixes][security] and playback fixes
 - audioencoder: allow change of channel configuration with avenc_aac
 - audioinvert: fix float format handling
 - h264parse, h265parse, baseparse: Preserve upstream buffer duration if possible
 - compositor: fix segfault with force-live=true and no sink pads (regression)
 - fallbacksrc: send select-streams event to collection source element directly
 - hlsdemux2: fix seekable range for live HLS streams
 - glupload: Fix linking glupload with restrictive caps filter
 - nvcodec: Add capability caching to speed up plugin initialization
 - RTP and RTCP packet handling fixes
 - RTSP server fixes for clean-up of timed out play requests
 - video-converter: fix I420/A420 BGRA/ARGB output on big-endian
 - qtdemux: fix invalid WebVTT timestamps, and other fixes
 - qmlgl6sink: Qt6GLVideoItem caps update handling fixes
 - threadshare udp sink and source fixes
 - transcriberbin and speechmatics text-to-speech fixes and improvements
 - videorate: Fix wrong caps in case of PTS going backward
 - vtdec: more Apple VideoToolbox decoder fixes
 - wavparse: Fix parsing of RF64 wave files
 - wasapi2sink: Ignore transient device errors from default device
 - waylandsink: various fixes and improvements
 - WebRTC DTLS robustness/stability improvements
 - Cerbero: Various inno Windows installer fixes and improvements; new 'gstreamer_bundle' wheels meta-package 
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [bin: iterator is not nullable](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11036)
 - [registry: Skip .dSYM bundles when loading plugins, try 3](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10970)
 - [baseparse: Preserve upstream buffer duration if possible](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11016)
 - [baseparse: Fix out_buffer leak in frame_free and missing ref in frame_copy](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11056)
 - [filesink: Fix wrong open() in overwrite mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10990)
 - [queue: Fix potential use-after-free in log function](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11192)
 - [GThreadFunc return type fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10955)
 - [Strange File-sink-file-mode property value in filesink plugin](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4946)

#### gst-plugins-base

 - [GstAudio/VideoDecoder: Fix different seqnum for eos event error](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11136)
 - [gst-validate reports event::eos-has-wrong-seqnum in GstAudio/VideoDecoder](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4987)
 - [audioencoder: Remove fixed caps from srcpad](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11131)
 - [audio-resampler-neon: read array operand by hand to fix build errors with some armv7hf toolchains](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11231)
 - [audio-resampler: build error with some armv7hf toolchains: 'asm' operand has impossible constraints](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5015)
 - [compositor: move gst_compositor_init_blend() to element class_init](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11080)
 - [exiftag: Add missing bounds check and integer overflow protections in various places](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11261)
 - [exiftag: Ignore invalid fractions with numerator/denominator G_MININT](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11229)
 - [exiftag: Unmap buffer if parsing a rational number gives a zero denominator](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11210)
 - [gl: upload: Fix linking glupload with restrictive caps filter](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11050)
 - [glupload: can't handle caps video/x-raw(memory:GLMemory)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4622)
 - [glcolorconvert: Fix NULL pointer dereference on buffers without video meta](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10953)
 - [libs_gstglcolorconvert test failure in 1.28.1](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4935)
 - [opusenc: Use correct memcpy() size when copying Vorbis channel positions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10984)
 - [opusenc: using invalid size for memcpy?](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4948)
 - [playback: Make sure to check for empty/any caps before getting the first structure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11212)
 - [rtcp: Fix buffer overread in SDES packet parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10971)
 - [rtpbuffer: Add validation for CSRC list length](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10957)
 - [rtsp: gstrtspurl: Parse URL having user without password](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11083)
 - [rtsp: Does not parse URL with user but no password as valid](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4922)
 - [subparse: Avoid NULL-pointer dereferences in mdvdsub parsing code](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11256)
 - [subparse: Fix integer overflow when calculating qttext timestamp](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11265)
 - [subparse: Replace regex string matching / replacing with plain C string parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11249)
 - [typefindfunctions: Avoid signed 32 bit integer overflow and OOB reads when parsing LEB128 values](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11259)
 - [video-converter: fix I420/A420 BGRA/ARGB output on big-endian](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11024)
 - [video: fix too small default stride for UYVP with odd widths](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11039)
 - [videorate: Fix unrestored caps on backward PTS](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11038)
 - [GThreadFunc return type fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10955)
 
#### gst-plugins-good

 - [audioinvert: fix float truncation in transform_float](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11171)
 - [audioinvert float path broken](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4998)
 - [compositor: segfault with force-live=true and no sink pads (regression in 1.28)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4978)
 - [flvdemux: Avoid assertions on corrupted streams](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11258)
 - [flvmux: fix race condition on caps get and check](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11235)
 - [hlsdemux2: fix seekable range for live HLS streams](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11051)
 - [matroskademux: Fix calculation of bz2 buffer sizes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11263)
 - [qtqml: Avoid parsing caps on every buffer (same fix for both qt5 and qt6)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11184)
 - [qtdemux: Add various integer overflow and bounds checks to uncompressed video handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11252)
 - [qtdemux: fix invalid WebVTT timestamps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11019)
 - [qtdemux: fix handling of in-between fragments without tfdt](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11067)
 - [qtdemux: Don't immediately push segment after moov in push mode for fmp4](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11055)
 - [qtdemux: Preserve Metas and Flags when doing row alignment](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11156)
 - [qtdemux: Avoid a couple of integer overflows](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11164)
 - [qtdemux: Various fixes related to audio channel counts](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11253)
 - [Qt6GLVideoItem: caps update fixed](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10968)
 - [GstGLQt6VideoItem crashes after source pipeline change](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4944)
 - [rgvolume: don't apply dBSPL reference level compensation for LUFS values](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11043)
 - [rtspsrc: Discard early data in ONVIF mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11197)
 - [rtspsrc: Fix const-correctness issue around strchr() usage](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11217)
 - [rtph264depay: fix invalid memory access in gst_rtp_h264_finish_fragmentation_unit](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10960)
 - [rtptwcc: fix feedback packet count wrapping at 255](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10925)
 - [vmncdec: Set cursormask to NULL to prevent double free](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11264)
 - [wavenc: Skip writing empty LIST INFO chunk](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11058)
 - [wavparse: Avoid overflow in length when setting ignore-length=true](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11026)
 - [wavparse: Fix integer overflow when checking available buffer size for reading cues](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11262)
 - [wavparse: Fix parsing of RF64 wave files](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11028)
 - [GThreadFunc return type fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10955)

#### gst-plugins-bad

 - [analytics: Set default pixel-aspect-ratio for inference elements](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11048)
 - [av1dec: Enable VIDEO_META and VIDEO_ALIGNMENT for pool](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10993)
 - [av1parse, vp9parse: Remove segment clipping to let downstream handle frame boundaries](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11087)
 - [av1parse: Avoid signed 32 bit integer overflow and OOB reads when parsing LEB128 values](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11259)
 - [av1parse: split the alignment and stream type logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10912)
 - [av1parse: Misc fixes 2 typo](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11003)
 - [av1parse: Invalid assertion in gst_av1_parse_detect_stream_format()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4919)
 - [dashsink: test: use playbin3 for DASH playback verification](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10914)
 - [decklinkvideosink: fix element leak in decklink callback](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11009)
 - [dtls: unregister signal handlers from connection](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11079)
 - [gdppay: Fix null pointer dereference on duplicated caps event](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11021)
 - [h264parse, h265parse: Preserve upstream buffer duration if possible](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11016)
 - [h264parser: Fix memory leak in gst_h264_parser_parse_nal()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11060)
 - [h264parse: Avoid NULL pointer dereferences when freeing partially parsed SPS/MVC data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11251)
 - [h264: Memory Leak in gst_h264_parser_parse_nal()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4966)
 - [h266parser: Avoid integer overflow when parsing profile / tier / level](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11257)
 - [jp2kdecimator: Avoid integer overflows and divisions by zero on invalid tile configurations](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11239)
 - [mxfdemux: hardening](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11127)
 - [nice: Fix leak of webrtc libnice thread](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11112)
 - [nvcodec: Add capability caching to speed up plugin initialization](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10767)
 - [tsmux: Fix integer overflow in SCTE35 NULL interval](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11076)
 - [sctp: Set number of outgoing & incoming streams to the same value](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11209)
 - [shm: fix shmsink exit code 1 on clean shutdown](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11163)
 - [soundtouch: Only allow up to 192kHz and 16 channels](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11011)
 - [srtpenc: preserve ROC when master key is updated for an ongoing session](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10977)
 - [svtav1: fix "Level of parallelism" property type discrepencies](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10913)
 - [vkswapper/vksink: Don't advertise unsupported formats](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11160)
 - [vmncdec: Set cursormask to NULL to prevent double free](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11264)
 - [vtdec: vp9 support is only enabled in first vtdec element](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4964)
 - [vtdec: Do not hold the stream lock when pushing out frames](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11099)
 - [vtdec: Prefer outputting VulkanImage instead of sysmem, fix some leaks, ensure vulkansink provides a window](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11138)
 - [vtdec: Store supplemental codec support in a global variable](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11045)
 - [vtdec: Supplemental VideoToolbox decoders now registered via vtutil helper](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11146)
 - [vtdec: handle decoder error status for iOS, vtenc: restart if VTCompressionSessionCompleteFrames fails](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/erge_requests/11233)
 - [vulkan: Clear mutex when GstVulkanImageMemory is freed](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11059)
 - [vulkanvp9dec: Fix case in device-specific factory name](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11117)
 - [wasapi2: Log target device information](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11202)
 - [wasapi2sink: Ignore device errors from default device](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11120)
 - [wayland: display: Add protection when replacing wl_output](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11086)
 - [waylandsink: fix waylandsink crash when call window flush](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11137)
 - [waylandsink: Properly reset the tag orientation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11216)
 - [wlwindow: fix viewport source outside buffer when play resolution change stream](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11142)
 - [Fix a couple of const correctness bugs around strchr() usage](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11186)
 - [GThreadFunc return type fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10955)
 - [meson: Fix downloading MoltenVK SDK, make it work when meson-installed](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10918)

#### gst-plugins-ugly

 - No changes

#### GStreamer Rust plugins

 - [burn: yoloxinference: Restrict widths/heights to a multiple of 32](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2967)
 - [fallbacksrc: Send select-streams event to collection source element](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2923)
 - [gtk4paintablesink: Error out in NULL->READY if there is no default GDK display](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2932)
 - [png: implement image repacking when buffer is padded](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2972)
 - [rtpbin2: don't panic in Drop impl](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2960)
 - [rtpbin2: improve logs](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2999)
 - [rtpbin2: jitterbuffer: fix deadline for re-ordered packets](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2998)
 - [rtpbin2: more log improvements](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2994)
 - [rtprecv: JitterBufferStream: avoid polling JitterBuffer when possible](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3003)
 - [speechmatics: fix first_buffer_pts race condition in dispatch_message](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2910)
 - [speechmatics, textaccumulate: fix flushing issues](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2943)
 - [threadshare: fix socket leak in ts-udpsink](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2920)
 - [threadshare: udpsink/src: don't error out failing to send packet to a client / receiving an ICMP error](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2950)
 - [tracers: Mark enum types as plugin API](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3000)
 - [transcriberbin: ignore flow errors from transcription branch](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2978)
 - [webrtc: Silence new clippy warning](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2935)
 - [webrtc: tests: run signalling server with unique port number](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2995)
 - [whisper: fix compiling on ARM](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2986)
 - [whisper: update to latest release 0.16](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2952)
 - [Don't transform push_event() false returns into flow errors](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2915)
 - [Switch from `std::os::raw` to `std::ffi` for C types](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3011)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2917)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3006)
 - [meson: only add example features when dependencies are found](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2937)
 - [build: update rustfmt edition to 2024](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/2965)

#### gst-libav

 - [avviddec: Refcount codec frame associated with video frame](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11188)

#### gst-rtsp-server

 - [rtsp-client: Lock media when unlinking session medias](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11041)
 - [rtsp-stream: Clear send_thread when it's freed](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10950)
 - [Attempt to use freed thread for reusable RTSP media](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/4920)
 - [Fix a couple of const correctness bugs around strchr() usage](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11186)

#### gstreamer-sharp

 - No changes

#### gst-python

 - [bin: iterator is not nullable](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11036)

#### gst-editing-services

 - [Remove spurious python-embed dependency from libges](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11069)
 - [Fix a couple of const correctness bugs around strchr() usage](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11186)

#### gst-devtools, gst-validate + gst-integration-testsuites

 - No changes

#### gst-examples

 - No changes

#### gstreamer-docs

 - No changes

#### Development build environment

 - [libxml2: update wrap to v2.15.2](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/10979)

#### Cerbero build tool and packaging changes in 1.28.2

 - [Update to Rust 1.94 and cargo-c 0.10.21](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2157)
 - [build: include plugin's .pc file in Linux and macOS](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2155)
 - [inno Windows installer: Restructure features and fix required components triggering on Devel and Debug levels](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2086)
 - [inno Windows installer: fix environment variable being created outside SessionManager/Environment](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2153)
 - [inno: assorted fixes for Registry key handling](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2173)
 - [libpng: update to 1.6.56](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2182)
 - [libsoup: update to 3.6.6](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2164)
 - [libsrtp: update to v2.8.0](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2168)
 - [soundtouch: update to 2.4.1](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2189)
 - [packaging: Fix missing devel payloads for gstreamer-1.0-python](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2172)
 - [recipe: do not run symbolication if nodebug](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2151)
 - [wheels: Add a new meta-package 'gstreamer_bundle'](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2147)
 - [GStreamer 1.28 installer issue. GSTREAMER_1_0_ROOT_MSVC_X86_64 env variable](https://gitlab.freedesktop.org/gstreamer/cerbero/-/issues/574)
 - [GStreamer 1.28.1 Windows doesn't have python-devel component](https://gitlab.freedesktop.org/gstreamer/cerbero/-/issues/576)
 - [GStreamer 1.28.1 Windows uninstaller doesn't remove the registry values](https://gitlab.freedesktop.org/gstreamer/cerbero/-/issues/575)
 - [Shipping a pkg-config for consuming Android binaries on macOS](https://gitlab.freedesktop.org/gstreamer/cerbero/-/work_items/522)
 - [Fixes for cross-compiling to android on macOS and consuming the built binaries](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2188)
 - [Adjust CI for xcframework iOS tutorials](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2186)

#### Contributors to 1.28.2

Albert Sjölund, Alicia Boya García, Adrian Perez de Castro,
Andoni Morales Alastruey, Charles, Cameron O'Neal, Cole Richardson,
Daniel Morin, Dominique Leroux, Emil Ljungdahl, Fabian Orccon, François Laignel,
Frédéric Chanal, Haihua Hu, Havard Graff, He Junyan, Hou Qi, James Liu,
Jan Alexander Steffens (heftig), Jan Schmidt, Jeongmin Kwak, Johan Sternerup,
László Károlyi, L. E. Segovia (Amyspark),Marko Kohtala, Mathieu Duponchelle,
Matthew Waters, Mattia, Michael Olbrich, Nicolas Dufresne, Nirbheek Chauhan,
Ognyan Tonchev, Olivier Crête, Pablo García, Pavel Guzenfeld, Per Enstedt,
Peter Stensson, Piotr Brzeziński, Robert Mader, Sanchayan Maity,
Sebastian Dröge, Sergey Radionov, Seungha Yang, Seungmin Lee, Stéphane Cerveau,
Taruntej Kanakamalla, Thibault Saunier, Tim-Philipp Müller, Tobias Rapp,
Tobias Schlager, Tulio Beloqui, Vadym Markov, Vitaly Vlasov, Vivia Nikolaidou,
Vivienne Watermeier, Wojciech Kapsa, Xabier Rodriguez Calvar, Xavier Claessens,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.2

- [List of Merge Requests applied in 1.28.2](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.2)
- [List of Issues fixed in 1.28.2](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?sort=created_date&state=closed&milestone_title=1.28.2)

### 1.28.3 {#1.28.3}

The third 1.28 bug-fix release (1.28.3) was released on 11 May 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.3

 - Various [security fixes][security] and playback fixes
 - applemedia: vtdec stability, MoltenVK integration and planar video format handling fixes
 - audioresample: Fix regression on armv7hf
 - bpmdetect: Fixes for stereo and multi-channel modes
 - devicemonitor: wait for start thread to finish when listing devices so all the info is there for e.g. v4l2 provider
 - fallbacksrc: Add fallback-source and enable-dummy properties
 - nvidia: fix cudaconvert performance regression and nvdec device creation regression
 - opengl: add GBRA swizzle support, and fix glcolorconvert vertical flip issue on crop
 - rtspsrc: include user-agent property in HTTP tunnel requests and fix mikey regression
 - threadshare: add leaky mode to dataqueue-based elements
 - v4l2: fix negotiation error when trying to force stateful decoders to output dmabufs
 - webrtcsink: Add support imx8mp vpuenc_hevc hardware H.265 encoder
 - cerbero: Extend gst-plugins-rs melding to Darwin platforms for smaller binary sizes and static linking improvements
 - inno Windows installer fixes, including silent install mode via the command line
 - macOS: provide script to allow uninstalling the package; relocate absolute paths to Python.framework in wheels
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [pad: fix potential buffer leak in get_range_failed error handler](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11284)
 - [aggregator: Fix documentation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11488)
 - [allocator: Use g_try_malloc() instead of g_malloc() for sysmem](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11569)
 - [baseparse: Fix memory leak when subclass returns error](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11567)
 - [bitwriter: Allow unsetting set bits when overwriting them](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11471)
 - [devicemonitor: Wait for start thread to finish when listing devices](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11554)
 - [streams: Add METADATA to the valid stream flags for serialization](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11566)
 - [value: On buffer deserialization errors first unmap the buffer and then unref it](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11590)
 - [gst-inspect-1.0: type for string caps fields should be 'string' not 'gchararray'](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11460)

#### gst-plugins-base

 - [appsink, appsrc: Allow passing NULL callbacks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11431)
 - [appsrc: Fix dropped counting with bufferlist](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11312)
 - [audioaggregator: Don't drop pending input buffers on sinkpads on srcpad caps changes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11483)
 - [audioaggregator: Don't reset samples_per_buffer unless sample rate / output-buffer-duration has changed](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11487)
 - [audioaggregator: Don't try converting buffers on caps changes if impossible](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11479)
 - [audioresample: Fix extra samples produced at speech-to-silence transitions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11439)
 - [audio-resampler-neon: fix Thumb encoding and use Clang O2 calculation for strides](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11491)
 - [audio sounds strange on release 1.28.2 for armv7hf](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5075)
 - [decodebin2: fix leak of endpads list on shutdown while exposing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11470)
 - [discoverer: Take the DISCO_LOCK while parsing stream topology](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11539)
 - [exiftag: Use a hashtable instead of a linked list for storing the pending tags](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11364)
 - [gl: add GBRA swizzle support](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11422)
 - [id3v2: Add input validation and refactor id3v2_ununsync_data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11320)
 - [id3v2: Check valid frame sizes more](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11380)
 - [opengl: Fix glcolorconvert vertical flip issue on crop](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11413)
 - [glcolorconvert: GBRA input hits unreachable swizzle path](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5060)
 - [subparse / samiparse: Various robustness fixes and minor other fixes.](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11362)
 - [subparse: Fix memory leakage for text colour and background colour](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11359)
 - [subparse: O(N^2) complexity in SAMI parser causes timeout with crafted large input](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5046)
 - [tag: Prevent ubsan and wrong fraction usage](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11293)
 - [tag: Off-by-one checking for id3v2 unnsync tag parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5049)
 - [video: add precondition check on dma helpers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11451)
 - [videodmabufpool: Break ref cycle between the pool and its thread](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11337)
 
#### gst-plugins-good

 - [adaptivedemux/hlsdemux assertions / fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11572)
 - [avidemux: Fix divide by zero if VPRP contains fields==0](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11305)
 - [avidemux: Divide-by-Zero in vprp parser](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5027)
 - [isomp4: Fix memory leak when file is corrupted](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11564)
 - [isomp4: qtdemux: Add bounds checks for ESDS descriptors](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11382)
 - [matroska: Fix wrong object type bug](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11561)
 - [qml6glsink: Fix redraw issues on buffer change](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11338)
 - [qtdemux: Check for minimum stride requirements and width/height constraints with uncompressed video](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11591)
 - [rtspsrc: mki is optional upon crypto update](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11448)
 - [rtspsrc: mikey without mki failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5050)
 - [rtspsrc: include user-agent property in HTTP tunnel requests](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11286)
 - [v4l2: object: Fix caps filtering in caps negotiation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11288)
 - [v4l2transform: release input buffers earlier](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11368)
 - [wavparse: Remove assertion about upstream file size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11506)
 - [wavparse: recover from invalid av_bps instead of failing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11331)
 - [wavparse: Assert and execute an integer overflow on invalid duration](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5077)
 - [Require C std gnu11 or c11, remove custom 'restrict' definition, fixing build with Qt 6.11](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11563)

#### gst-plugins-bad

 - [ajasink: Correctly set reference source](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11309)
 - [analytics: fix meta transform function for copy cases](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11476)
 - [android: an AMC video decoder is always found, fix decoding of constrained-baseline files](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11551)
 - [androidmedia: Free element name after use for logging](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11573)
 - [applemedia: Don't expose unsupported formats for Vulkan/GL](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11498)
 - [applemedia: Fix MoltenVK usage with vtdec-imported textures](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11285)
 - [applemedia: Fix test instability and nofork issues](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11461)
 - [applemedia: Require Xcode 12.4 for all builds](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11369)
 - [applemedia: fix planar CoreVideo buffer plane offsets](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11432)
 - [applemedia: Unable to build on MacOS 12 1.28.1](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4941)
 - [av1parse: Fix null pointer deference](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11529)
 - [bpmdetect: Fix calculation of number of samples for >1 channels](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11297)
 - [codecparsers: Stack Buffer Overflow in H.265 Buffering Period SEI Parser](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5036)
 - [cudaconvert: fix performance regression caused by double precision floating point constants](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11400)
 - [decklink: Fix various refcount issues and related leaks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11558)
 - [h263parse: Fix wrong ratio masking](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11537)
 - [h263parse: Missing handling of reserved invalid EPAR_D value](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11535)
 - [h265parser: use sub-layer 0 CPB count in buffering_period SEI loops](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11339)
 - [h266parser: Add missing clearing function for H266 SEI message](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11571)
 - [h266parser: Avoid out-of-bounds write when parsing PPS tile slices](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11588)
 - [mpegdemux: Add various bounds checks related to PES header parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11587)
 - [interlace: Revert "Drop framerate from query caps of sinkpad"](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11428)
 - [mpegtsdemux: Various fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11454)
 - [mpegtspacketizer: Avoid potential overflow](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11307)
 - [mse: Also disable the library if the meson option is disabled](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11473)
 - [mxf: Fix multiple writing / parsing issues when handling VANC packets](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11592)
 - [mxfdemux: Fix reverse temporal offsets array upper bounds check](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11589)
 - [mxfmux: aes-bwf: Use correct size when serializing user data / channel status mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11345)
 - [mxf: Theoretical heap Buffer Overflow in MXF AES3 Audio Descriptor write_tags](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5037)
 - [nvcodec: Fix missing adapter-luid when loading decoders](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11329)
 - [nvdec regression in 1.28.2: "Couldn't create new device with adapter luid 0"](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5031)
 - [pngparse: Fix Use-after-free bug](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11531)
 - [qml6d3d11sink: Clear texture on Paused-to-Ready transition](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11520)
 - [qt6d3d11: fix null check in SetForceAspectRatio()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11575)
 - [tsdemux: Fix parsing of PES ESCR and following PES header fields](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11324)
 - [tsdemux: Fix segfault when trying to handle SCTE-35 with incorrect program specified](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11294)
 - [va: do not post error message when push fails](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11504)
 - [vkupload/vkdownload: Fix possible corrupted image due to mismatched stride/padding](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11387)
 - [vtdec: Avoid blocking decoder output callback](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11430)
 - [vtdec: Avoid locking up during a decoder reset](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11395)
 - [vtdec: deadlock when restarting pipeline](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5029)
 - [vtdec: fix deadlock when restarting pipeline](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11343)
 - [webrtc: take ownership of src_bin and sink_bin and don't leak error message](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11420)
 - [Require C std gnu11 or c11, remove custom 'restrict' definition, fixing build with Qt 6.11](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11563)

#### gst-plugins-ugly

 - No changes

#### GStreamer Rust plugins

 - [fallbacksrc: Add fallback-source and enable-dummy properties](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3017)
 - [isobmff: Change caps updates in test to not be delayed](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3041)
 - [quinn: Disable tests which were flaky](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3030)
 - [quinnwtsrc/sink: Fix session close](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3034)
 - [rtpbin2: examples: fix audio resyncs, stream offsets and frame drops](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3029)
 - [rtprecv: extend jitter accounted for](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3019)
 - [threadshare: add leaky mode to dataqueue-based elements](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3036)
 - [tracers: feature gate remaining PluginAPIFlags makers behind doc](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3013)
 - [webrtcsink: actually allow custom signaller to be set](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3043)
 - [webrtcsink: Adding imx8mp vpuenc_hevc support for 265](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3044)
 - [Switch from `std::os::raw` to `std::ffi` for C types](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3011)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3021)
 - [all: address clippy 1.95.0 suggestions](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3037)
 - [Fix new 1.95 clippy warnings](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3048)

#### gst-libav

 - No changes

#### gst-rtsp-server

 - No changes

#### gstreamer-sharp

 - No changes

#### gst-python

 - No changes

#### gst-editing-services

 - [Plug memory leaks reported running valgrind on our testsuite](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11284)
 - [Fix use-after-free in GESUriSource decodebin callbacks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11375)
 - [Fix use-after-free in structured-interface and asset cache](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11349)

#### gst-devtools, gst-validate + gst-integration-testsuites

 - [Plug memory leaks reported running valgrind on our testsuite](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11284)

#### gst-examples

 - No changes

#### gstreamer-docs

 - [android: trim tutorials by using fewer plugins, ensure that an AMC video decoder is always found, fix decoding of constrained-baseline files](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11551)

#### Development build environment

 - [Add AGENTS.md file to let agents know what the participation rules are](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11475)
 - [libffi.wrap, proxy-libintl.wrap: switch to wrap-file, g-i: add support for wrap-file libffi/libintl](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11444)

#### Cerbero build tool and packaging changes in 1.28.3

 - [cerbero: Fix entering into the build environment, add explicit non-interactive mode](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2199)
 - [cerbero: Fix invalid target_subsystem when targeting Android on macOS](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2209)
 - [cerbero: Fixes for background build setup](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2201)
 - [cerbero: Fixes for background mode on macOS](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2183)
 - [cerbero: Support differently named Xcode for iOS and tvOS builds](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2212)
 - [cmake: Fix destination for the Java plugin initializers](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2241)
 - [gst-plugins-rs: Extend melding to Darwin platforms](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2202)
 - [gst-plugins-rs: fix MSVC link errors for cargo binary consumers](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2237)
 - [libffi.recipe: Update to latest 3.2.9999.5 release, update proxy-libintl to 0.5](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2210)
 - [libproxy: add backend, gio module and add to gstreamer-1.0-net.package](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2213)
 - [osxrelocator: relocate absolute paths to Python.framework](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2211)
 - [srt: update to 1.5.5](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2219)
 - [vvdec: upgrade to 3.1.0](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2214)
 - [wheels: rename and placehold the msvc runtime wheel](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2222)
 - [wheels must have static dependency metadata, no conditional dep on gstreamer-msvc-runtime](https://gitlab.freedesktop.org/gstreamer/cerbero/-/work_items/573)
 - [wheels: Version number needs to follow PEP 440](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2223)
 - [gstreamer_python: hardcoded path for libgstpython.dylib](https://gitlab.freedesktop.org/gstreamer/cerbero/-/work_items/577)
 - [inno: do not automatically create envvars or Registry keys with portable mode enabled](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2238)
 - [inno Windows installer: allow setting User or Admin-level install via command line](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2220)
 - [ios: Execute postinstall template copy only with user level installs](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2226)
 - [m4: Update to 1.4.21](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2236)
 - [macos: document or provide a way to uninstall the package](https://gitlab.freedesktop.org/gstreamer/cerbero/-/work_items/370)
 - [osx: Add uninstaller script via osascript](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2224)
 - [Update to Rust 1.95 / rustup 1.29.0 / cargo-c 0.10.22](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2230)

#### Contributors to 1.28.3

Anders Hellerup Madsen, Andreas Frisch, Andrew Yooeun Chun, Arthur Chan,
Dennis Han, Bartel Wilhelm, Dominique Leroux, Edward Hervey, Fabian Orccon,
François Laignel, Jan Schmidt, Jeongmin Kwak, Leonardo Salvatore,
L. E. Segovia, Mathieu Duponchelle, Michael Olbrich, Michiel Westerbeek,
Monty C, Nicolas Dufresne, Nirbheek Chauhan, Ognyan Tonchev, Philippe Normand,
Philipp Wallrich, Piotr Brzeziński, Sanchayan Maity, Santiago Carot-Nemesio,
Sebastian Dröge, Seungha Yang, Shigeharu Kamiya, Thibault Saunier,
Tim-Philipp Müller, Tjitte de Wert, Tobias Koenig, Tomasz Bujewski,
Víctor Manuel Jáquez Leal, Vivia Nikolaidou, Xabier Rodriguez Calvar,
Xavier Claessens,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.3

- [List of Merge Requests applied in 1.28.3](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.3)
- [List of Issues fixed in 1.28.3](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.3)

### 1.28.4 {#1.28.4}

The fourth 1.28 bug-fix release (1.28.4) was released on 12 June 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.4

 - Various [security fixes][security] and playback fixes
 - audioaggregator: fixes for conversion of in-progress buffers when input caps change
 - audioresample: more armv7 fixes
 - camerabin: Fix caps negotiation failure when starting video capture
 - Debug logging performance improvements
 - fmp4mux: Fix draining in chunk mode after partial GOPs were drained
 - gldownload: fix handling of directly imported dmabufs from glupload
 - matroskamux: Write ReferenceBlock for non-keyframe video in BlockGroups
 - rtp2: session: add "stats" property
 - rtspsrc2: handle parse errors with TCP interleaved more gracefully where the server just drops data
 - rtspsrc2: implement support for SRTP, authentication, HTTP tunnelling, keep alive, stream selection, TLS validation, latency configuration
 - st2038combiner: only forward video pad segment, fixing issues for cases where the ST2038 segment differs
 - Wavpack audio: Various channel and channel-mask related fixes
 - webrtc, sdp: set level in negotiated caps only if level asymmetry not allowed, fixing an H.264 negotiation regression with higher resolutions
 - androidmedia: add various new codec mime / profile mappings (WMV, VC1, AC3/EAC3/AC4, AAC, H265) and support decoding FLAC
 - d3d12decoder: Fix decoding on Qualcomm GPUs on ARM64 Windows
 - wasapi2src: fix hang when using loopback-target-pid (regression from 1.26)
 - cerbero: update to Rust 1.96, plus glib-networking OpenSSL backend fixes
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [bufferpool: avoid leaking partially preallocated buffers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11664)
 - [caps: fix multiple caps leaks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11756)
 - [datetime: Improve correctness of ISO-8601 string parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11616)
 - [info: Don't use fwrite() on Windows for debug logging](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11632)
 - [info: Use stack allocation for messages smaller than 1kB](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11624)
 - [task: Fix racy tests by making unref deterministic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11638)
 - [value: fix crash when converting NULL G_TYPE_VALUE_ARRAY to G_TYPE_STRING](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11737)
 - [registry: detect libgstreamer load from Android container and skip canonicalization](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11612)
 - [tests: Fix build with glib <= 2.67.2](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11618)

#### gst-plugins-base

 - [audio-resampler-neon: fix accumulated stride](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11703)
 - [audio-resampler-neon: re-increment address](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11760)
 - [audioaggregator: Remove brittle conversion of in-progress buffers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11775)
 - [discoverer: Lock the DISCO_LOCK whenever accessing the streams list](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11840)
 - [gl: egl: Set TRANSFER_NEED_DOWNLOAD flag](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11710)
 - [gldownload: Can't handle directly imported dmabufs from glupload](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4965)
 - [glupload: fix memleak on failure path](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11640)
 - [glwindow: Allow setting a NULL window handle](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11611)
 - [id3v2: Don't modify const data and check for enough data when reading RVA2 tags](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11808)
 - [id3v2: Don't unnecessarily assert on size==0 when unsyncing data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11641)
 - [pbutils: Add NULL check for tmpcaps parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11746)
 - [pbutils: Fix possible null dereference when empty string is provided](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11747)
 - [rtcpbuffer: Add some missing bounds checks when parsing SDES](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11796)
 - [sdp: keep level-asymmetry-allowed in the caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11727)
 - [subparse: Avoid zero and extreme fps when parsing mdvdsub subtitles](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11810)
 - [uridecodebin3: Use PLAY_ITEMS_LOCK for URI-related getter](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11633)
 - [uridecodebin: Protect missing_plugin_errors list from concurrent access](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11615)
 - [videodmabufpool: Fix debug category](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11677)
 - [xmptag: Correctly initialize pointer to the end of the input array](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11806)

#### gst-plugins-good

 - [matroska-mux: Write ReferenceBlock for non-keyframe video in BlockGroups](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11722)
 - [osxaudio: Fix stack overflow with >64ch audio devices](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11658)
 - [qtdemux: parse mastering luminance as u32 instead of u16](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11661)
 - [qt6: remove an unneeded QOpenGLContext->makeCurrent()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11833)
 - [rtph265depay: fix memory leak](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11715)
 - [sbcparse: Add bounds checking to header parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11817)
 - [tests: mpegaudioparse: Fix raciness in the state change handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11724)
 - [v4l2: Fix buffer leak on qbuf failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11759)
 - [wavpack: Various channel / channel-mask related fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11757)
 - [wavpackdec: Avoid integer overflow when calculating output buffer size and related fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11811)
 - [wavpackenc fails for channels > 2](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5129)

#### gst-plugins-bad

 - [ahcsrc: Register exposure-mode property for GstPhotography interface](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11613)
 - [amc: Don't try printing NULL caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11688)
 - [amcvideodec: Don't keep crop-rectangle uninitialized if not specified](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11686)
 - [androidmedia: Add various new codec mime / profile mappings](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11614)
 - [androidmedia: Don't print error logs if downstream returns flushing / EOS](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11610)
 - [androidmedia: Fix typo in error message](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11692)
 - [androidmedia: support decoding flac](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11647)
 - [av1parser: Fix bytes/bits confusion when parsing tile data size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11827)
 - [camerabin: Fix caps negotiation when starting video capture](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11774)
 - [d3d12decoder: Fix decoding on Qualcomm GPUs](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11781)
 - [mpegtspacketizer: Do not seek before the first PCR](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11786)
 - [mxfdemux: Use unsigned integers in more places and don't truncate 64 bit integers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11837)
 - [svtav1enc: Scale MDCV and CLL to SVT-AV1's expected units](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11609)
 - [va: drm: Fix fd leak and return type in create_va_display](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11642)
 - [vajpegdecoder: Validate that enough data is available for the current JPEG segment](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11834)
 - [vulkanupload: Don't reallocate the pool when the framerate changes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11628)
 - [wasapi2: Don't reset process loopback capture client](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11683)
 - [wasapi2src hangs when using loopback-target-pid in GStreamer 1.28 (regression from 1.26)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4878)
 - [tests: Fix build with glib <= 2.67.2](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11618)
 - [meson: fix building -bad tests with disabled mse](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11617)

#### gst-plugins-ugly

 - [realmedia: Fixes for various out-of-bounds reads](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11826)

#### GStreamer Rust plugins

 - [fmp4mux: Fix draining in chunk mode after partial GOPs were drained](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3062)
 - [Rtp2Session: add ParamSpec for property stats](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3061)
 - [rtspsrc2: Add support for SET_PARAMETER and GET_PARAMETER using signals](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3095)
 - [rtspsrc2: Add support for SRTP](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3086)
 - [rtspsrc2: Add TLS support](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3064)
 - [rtspsrc2: handle parse errors with tcp interleaved rtsp more gracefully](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3077)
 - [rtspsrc2: Implement authentication support](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3063)
 - [rtspsrc2: Implement support for HTTP tunnelling](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3065)
 - [rtspsrc2: Implement support for keep alive](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3066)
 - [rtspsrc2: Implement support for streams](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3078)
 - [rtspsrc2: Include user-agent property in HTTP tunnel requests](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3067)
 - [rtspsrc2: Support TLS validation flags for server certificate](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3104)
 - [rtspsrc2: Support latency configuration property](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3100)
 - [rtspsrc2: Update README with implemented features](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3069)
 - [st2038combiner: only forward video pad segment](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3097)
 - [webrtc: set level in negotiated caps only if level asymmetry not allowed](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3089)
 - [webrtcsink: handle payloader timestamp-offset prop type variants](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3081)
 - [webrtcsrc, webrtcsink: Fix SDP renegotiation bugs](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3098)
 - [Added script to convert git sourced dependencies to crates.io packages](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3084)
 - [gst-plugin-version-helper: Relax version requirements and update to 0.8.4](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3072)

#### gst-libav

 - [avdemux: Always free AVIOContext and open failure and don't dereference NULL AVFormatContext](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11823)
 - [avprotocol: Don't free GstFFMpegPipe when closing the AVIOContext](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11820)

#### gst-rtsp-server

 - [RTSPMediaFactory: make create_pipeline virtual method introspectable](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11726)

#### gstreamer-sharp

 - No changes

#### gst-python

 - No changes

#### gst-editing-services

 - No changes

#### gst-devtools, gst-validate + gst-integration-testsuites

 - [use relative paths in the printed validate command, fix flaky tests due to non-deterministic pad task unref](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11646)

#### gst-examples

 - No changes

#### gstreamer-docs

 - No changes

#### Development build environment

 - [AGENTS.md: Add explicit exception for including tool output in issue descriptions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11728)

#### Cerbero build tool and packaging changes in 1.28.4

 - [Update to Rust 1.96 / cargo-c 0.10.23](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2261)
 - [Read recipe files as UTF-8](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2263)
 - [glib-networking: Backport various OpenSSL backend fixes](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2251)
 - [pkg-config.recipe: Never enable --define-prefix](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2259)
 - [source: serialize tarball extracts that share an unpack path](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2252)

#### Contributors to 1.28.4

Albert Sjölund, Arthur Chan, Carlos Falgueras García, Cheah, Vincent Beng Keat,
dec05eba, Dino Spiller, Edward Hervey, François Laignel, Gordon Smith, Hou Qi,
Jakub Adam, Jan Alexander Steffens (heftig), Jan Schmidt, L. E. Segovia,
Marcus Hanestad, Mathieu Duponchelle, Matthew Waters, Niclas Götting,
Nirbheek Chauhan, Piotr Brzeziński, Qian Hu (胡骞), Rares Branici, Robert Mader,
Sanchayan Maity, Sebastian Dröge, Seungha Yang, Seungmin Lee, Stéphane Cerveau,
Suhwan Choi, Taruntej Kanakamalla, Tim-Philipp Müller, Víctor Manuel Jáquez Leal,
Vivia Nikolaidou, Xavier Claessens,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.4

- [List of Merge Requests applied in 1.28.4](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.4)
- [List of Issues fixed in 1.28.4](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.4)

### 1.28.5 {#1.28.5}

The fifth 1.28 bug-fix release (1.28.5) was released on 08 July 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.5

 - Various [security fixes][security] and playback fixes
 - Fix subtitles cause green flickering with VA decoders on AMD GPUs
 - core: Fix sticky event raciness when pads are linked mid-push
 - appsrc: Uniformly handle EOS events being pushed
 - audio-resampler-neon fails to build for targets with neon but without thumb
 - avtp: Correct ptime generation from avtp timestamp
 - fmp4mux: Various fixes for splitting at fragment boundaries
 - gldownload: fix wrong DRM format negotiation causing R/B channel swap
 - gdkpixbufdec: Drop rank to NONE and handle resolution/format changes
 - gopbuffer: add support for H.266/VVC
 - h265decoder: Fix HEVC with alpha decoding
 - mp4mux: fix AC-3 template caps so muxer can accept input from ac3parse
 - mpegtsmux: Always assign PTS to output buffers in CBR mode
 - mpegtsmux: Output buffers with PCR-only bitrate-padding packets have wrong PTS
 - rtcpbuffer: Fix parsing of SR+SDES compound packets (regression from security fix)
 - rtspsrc2: Allow disabling SRTP/SRTCP encryption and SRTP authentication
 - tsdemux: Improve PTS rollover handling in ignore-pcr mode, fixing intermittent corruption with YouTube HLS streams 
 - textaccumulate: output joined single buffer, add list as meta
 - threadshare: add ts-clocksync
 - webrtcsink: negotiation fixes and improvements
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [caps: fix field name leak in gst_caps_structure_simplify](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11914)
 - [info: Use a more optimized version of GST_TIME_ARGS](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11995)
 - [pads: Fix sticky event raciness when linked mid-push](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11948)
 - [typefindhelper: Drop unnecessary check for factories without a function](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12020)
 - [Use named pipes when spawning gst-ptp-helper on Windows](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11994)

#### gst-plugins-base

 - [appsink: Clear local sample storage when flushing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11947)
 - [appsrc: Uniformly handle EOS events being pushed](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11925)
 - [audio-resampler-neon fails to build for targets with neon but without thumb](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5164)
 - [encoding-target: Validate that encoding profile name is UTF-8 before using it](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12068)
 - [gldownload: fix wrong DRM format negotiation causing R/B channel swap](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11997)
 - [opusdec: Don't use any channel positions for >64 channels](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12067)
 - [rtcpbuffer: Fix parsing of SR+SDES compound packets (regression from security fix)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12033)
 - [subparse: Don't allow very small framerates for microdvd subtitles](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11852)
 - [typefind: assorted fixes for the image-rs plugin typefinding](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11972)
 - [typefindhelper: Drop unnecessary check for factories without a function](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12020)
 - [WBMP typefinding rejects a valid 1280x800 file](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5001)
 - [typefinding: detect animation on PNG (and WebP, GIF, AVIF)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4986)
 - [typefindfunctions: remove Sun and Andrew raster format typefinders](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11901)
 - [uridecodebin3: deactivate input_item in erroneous ready->paused transition](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11952)
 - [vorbistag: Check for enough base64 data before trying to decode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11856)
 - [xmptag: Don't allocate -1 bytes of memory if there's only a single tag](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11853)
 - [xmptag: Handle fractions with 0 denominator as invalid](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11922)

#### gst-plugins-good

 - [flacenc: Fix g_object_notify on loose-mid-side-stereo property](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11860)
 - [gdkpixbufdec: Drop rank to NONE and handle resolution/format changes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12060)
 - [gdkpixbufdec: stop advertising Sun and Andrew raster formats](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11901)
 - [gdkpixbufdec announces unsupported raster mediatypes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5004)
 - [matroskademux: Don't pass non-GstElement pointers to GST_ELEMENT_ERROR](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11918)
 - [matroska: Update lzo decompression implementation from latest ffmpeg](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12079)
 - [mp4mux: fix AC-3 template caps so muxer can accept input from ac3parse](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12028)
 - [pngdec: fix wrong macro being used for ICC support test](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11972)
 - [qtmoovrecover: Validate box sizes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12058)
 - [rtpceltdepay: error out if anyone tries to use this element](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12039)
 - [rtpjpegdepay: Ensure that quantization table is big enough](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12071)
 - [rtpsbcdepay: Check for available data in the adapter before getting data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12059)
 - [shapewipe: Fix missing mutex unlock in shutdown path](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12016)
 - [wavparse: Avoid NULL pointer dereference when parsing adtl in push mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12078)

#### gst-plugins-bad

 - [amcviddec: Fix double-free happening when codec gets reconfigured](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11902)
 - [avtp: Correct ptime generation from avtp timestamp](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11934)
 - [ccconverter: Use truncated length when converting CEA608 raw to CEA708 CDP](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12074)
 - [curlsmtpsink: Use the correct content-type if known](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11991)
 - [d3d12: Fix command list leak](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12006)
 - [dtlsconnection: Allocate large enough buffer for the peer certificate subject DN](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12076)
 - [h264parse: Check for enough slice header data being available](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11941)
 - [h2654parse: Unset GValue in every code path](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11921)
 - [h265decoder: Fix HEVC with alpha decoding](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11916)
 - [h266parser: Avoid out-of-bounds read if too many exp slices are signalled](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12069)
 - [h266parser: Check bounds before writing to CTU entrypoint array](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12070)
 - [h266parser: Check aspect ratio index against lookup table length](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11942)
 - [h266parser: Heap-allocate parameter sets before parse to avoid stack overflow](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11990)
 - [h266parser: Use long bit skipping function for potentially large values](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11920)
 - [mpeg4videoparse: Ensure enough config data is available before extracting profile/level](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12057)
 - [mpegpsdemux: Release stream lock when seeking fails](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11871)
 - [mpegtsmux: Always assign PTS to output buffers in CBR mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11955)
 - [mpegtsmux: Output buffers with PCR-only bitrate-padding packets have wrong PTS](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5151)
 - [mxfdemux: fix essence track offsets array population](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11892)
 - [netsim: Fix racy test failures](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11933)
 - [pcapparse: Add missing bounds checks to ensure packets are large enough](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11874)
 - [pnmdec: Avoid overflows when calculating frame sizes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11926)
 - [qroverlay: Fix use after free bug](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11960)
 - [rfbsrc: Use correct bpp for copying hextile data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12077)
 - [rfbsrc: Validate framebuffer update rectangles against the framebuffer size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11868)
 - [rtmp2: Don't retry on G_IO_ERROR_TIMED_OUT](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11889)
 - [rtmp2: Remove socket timeout after handshake completes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11890)
 - [rtpsink: fix mutex not unlocked on invalid URI in set_property](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11949)
 - [tsdemux: YouTube HLS streams have intermittent corruption](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5141)
 - [tsdemux: Improve PTS rollover handling in ignore-pcr mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11905)
 - [v4l2decoder: Fix media_fd leak when video_fd open fails](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11999)
 - [va: surfacecopy: get surface's image in `gst_va_surface_copy`](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11935)
 - [va: VOBSUB: compositing error with VA decoder in NV12](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5014)
 - [va: radeonsi: subtitles cause green flickering](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/3906)
 - [va: radeonsi: Subtitles cause green flickering with VA decoders](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5165)
 - [videoparsers: Always clear LCEVC enhancement data when resetting frame](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11987)
 - [videoparsers: Leak of LCEVC user data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5192)
 - [vnmdec: Avoid integer overflows when rectangle positions and sizes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11876)
 - [vp9parser: Check that enough data is available for parsing superframe info](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12073)
 - [webrtcbin: validate remote dtls certificates](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11963)
 - [webrtcsdp: Fix inverted fingerprint existence logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12075)

#### gst-plugins-ugly

 - [asfdemux: Ensure that enough data is available for reading all replicated extensions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12072)

#### GStreamer Rust plugins

 - [fmp4mux: Various fixes for splitting at fragment boundaries](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3130)
 - [gopbuffer: add support for H.266/VVC](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3138)
 - [onvifmeta2relatiometa: fix inversion between width and height](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3110)
 - [rtprecv: fix buffer list split handling](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3115)
 - [rtspsrc2: digest authentication fixes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3139)
 - [rtspsrc2: Allow disabling SRTP/SRTCP encryption and SRTP authentication](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3148)
 - [textaccumulate: output joined single buffer, add list as meta](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3150)
 - [threadshare: add ts-clocksync](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3136)
 - [webrtcsink: add support for h264 profile constrained-high](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3126)
 - [webrtcsink: allow change of interlace-mode in the input caps](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3129)
 - [webrtcsink: allow renegotiation if caps is missing interlace-mode](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3128)
 - [webrtcsink: fix negotiation for nvh264enc in the GLMemory case](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3134)
 - [webrtcsink: read rav1enc bitrate as i32](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3113)
 - [webrtcsrc, webrtcsink: Fix SDP renegotiation bugs](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3098)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3142)

#### gst-libav

 - No changes

#### gst-rtsp-server

 - No changes

#### gstreamer-sharp

 - No changes

#### gst-python

 - No changes

#### gst-editing-services

 - [tests: Implement assertion check macros as functions to speed up compilation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12012)

#### gst-devtools, gst-validate + gst-integration-testsuites

 - No changes

#### gst-examples

 - No changes

#### gstreamer-docs

 - No changes

#### Development build environment

 - No changes

#### Cerbero build tool and packaging changes in 1.28.5

 - No changes

#### Contributors to 1.28.5

Alexei Walisiewicz, Amy Ko, Arthur Chan, Benoît Mauduit, Christopher Meltzer,
Christoph Seitz, Daniel Morin, Diego Nieto, Dominique Leroux, Erik Strandh,
François Laignel, Gordon Smith, Jan Alexander Steffens (heftig), Jan Schmidt,
Jeehyun Lee, Jerome Colle, Julian Bouzas, L. E. Segovia, Marcus Hanestad,
Mathieu Duponchelle, Matthew Waters, Nirbheek Chauhan, Pablo García,
Philippe Normand, Piotr Brzeziński, Qi Hou, Sanchayan Maity, Sebastian Dröge,
Seungha Yang, Taruntej Kanakamalla, Thibault Saunier, Tim-Philipp Müller,
Tomas Granath, Víctor Manuel Jáquez Leal, Xavier Claessens,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.5

- [List of Merge Requests applied in 1.28.5](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.5)
- [List of Issues fixed in 1.28.5](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.5)

### 1.28.6 {#1.28.6}

The sixth 1.28 bug-fix release (1.28.6) was released on 05 August 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.6

 - Various [security fixes][security] and playback fixes
 - playbin3, playbin: fix stalls after re-enabling previously disabled subtitles
 - Fix regression in core if a pad is re-linked while changed sticky events are being pushed
 - dtls/webrtc: fix some issues with OpenSSL 4.0.0
 - RTP retransmission bitrate estimation fixes
 - Fix RTP depayloading of SMPTE ST291 frames with multiple ANC packets
 - Add H.266 muxing support to the Rust (f)mp4 muxers
 - Better handling of input buffers without timestamps in Rust (f)mp4 muxers
 - webrtcsink H.264 level/profile negotiation fixes and support for nvv4l2h265enc encoder
 - SMPTE ST2038 ancillary metadata and closed caption combiner improvements
 - Fix SEI insertion into H.265/HEVC streams with alpha
 - Windows D3D11 WinRT screen capture element fixes
 - Improved coded buffer size handling for VA encoders
 - Textaccumulate: various tweaks how the element outputs text, plus better handling of French punctuation
 - hlssink3: improved handling of input buffers without timestamps
 - Fix build against FFmpeg 9.0
 - cerbero: fix Windows packages binary size increase regression; upgrade libsrt recipe to 1.5.6
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [baseparse: Don't reset infer_ts/pts_interpolate subclass configuration in reset() and related fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12102)
 - [cpuid: fix AArch64 NEON detection to check HWCAP_ASIMD, not HWCAP_NEON](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12224)
 - [pad: fix livelock when pushing changed sticky events when the pad is re-linked](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12142)
 - [valve: Don't send a reconfigure even when setting the `drop` property to the same value](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12082)
 - [meson: Make the g-ir-scanner init section consistent across modules](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12163)
 - [meson: use dependency('dl') instead of cc.find_library('dl')](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12154)

#### gst-plugins-base

 - [gl/eagl: Fix GstGLUIView leak from duplicate __bridge_retained](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12118)
 - [playsink: don't wait for text pad block during reconfiguration](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12178)
 - [typefind: Actually register various forgotten typefinders](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12098)
 - [meson: Make the g-ir-scanner init section consistent across modules](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12163)
 - [Remove incorrect G_GNUC_CONST annotation for _get_type() functions and some other functions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12157)

#### gst-plugins-good

 - [aacparse: Don't assert on parsing errors or insufficient data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12143)
 - [avidemux: Make sure enough data is available when parsing FUJIFILM strd and various other fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12241)
 - [matroskademux: Make sure enough data is available when parsing FLAC headers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12242)
 - [rtph264depay: rtph265depay: Limit the maximum fragmentation unit size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12244)
 - [rtpqcelpdepay: Handle changes in interleave value correctly](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12237)
 - [rtpsource: fix bitrate estimation for RTX](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12171)
 - [v4l2: Use MPLANE flag to determine n_v4l_planes directly](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12177)
 - [y4mdec: Some parsing fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12122)
 - [tests: qtmux: drain to EOS before teardown in test_caps_renego](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12200)
 - [Remove incorrect G_GNUC_CONST annotation for _get_type() functions and some other functions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12157)

#### gst-plugins-bad

 - [adpcmdec: Fix IMA ADPCM input size check to match with the actual code](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12245)
 - [baseparse: Don't reset infer_ts/pts_interpolate subclass configuration in reset() and related fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12102)
 - [d3d11winrtcapture: Fix incorrect capture height](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12115)
 - [dtls: make BIO read signal retry instead of EOF when no data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12191)
 - [dtls: New DTLS test failure with OpenSSL 4.0.0](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5234)
 - [dvdspu: Fix too strict off-by-one bounds check in a couple of places](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12126)
 - [h263parse: diracparse: Sync baseparse configuration with other compressed video parsers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12096)
 - [h265parser: Fix out-of-bounds writes in RPS parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12239)
 - [h265seiinserter: Fix HEVC with alpha stream handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12189)
 - [h266parser: fix SEI parsing error handler](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12132)
 - [meson: Make the g-ir-scanner init section consistent across modules](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12163)
 - [mpegpsdemux: Use byte readers for parsing data and make sure enough data is available](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12183)
 - [openjpegdec: Various issues related to striped mode and image origins, plus memory leaks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12246)
 - [pnmdec: Don't assert if creating the output state fails and don't flush more data than is available](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12124)
 - [tfliteinference: fix leaks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/11404)
 - [tsdemux: Don't assert if stream pad was not yet created](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12162)
 - [vabaseenc: clamp driver-reported coded size to the coded buffer size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12123)
 - [vtdec: Don't register the hw-only variant on simulators](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12112)
 - [vulkantrash: avoid reinitializing trash objects multiple times](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12117)
 - [waylandsink: Omit reporting drop frame on preroll](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12037)
 - [webrtcbin: fix possible floating leak for post-aux](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12085)
 - [wlvideobufferpool: Fix memory leak in gst_wl_video_buffer_pool_alloc_buffer](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12160)
 - [docs: Fix build when mse library is disabled](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12113)
 - [Remove incorrect G_GNUC_CONST annotation for _get_type() functions and some other functions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12157)

#### gst-plugins-ugly

 - [asfdemux: Avoid integer overflows during bounds checks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12243)
 - [dvdsubdec: Clip subpicture rectangle to the frame size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12240)
 - [rtpasfdepay: Drop packets that are larger than the negotiated maximum packet size and various other fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12236)

#### GStreamer Rust plugins

 - [hlsbasesink: Don't unwrap() running_time when a segment is added](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3175)
 - [hlssink3: don't unwrap() PTS of a fragment's first buffer](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3193)
 - [isobmff: Add support for video/x-h266](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3165)
 - [isofmp4mux: use previous highest PTS when none are available](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3180)
 - [rtp: fix overflowing adds](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3187)
 - [rtpsmpte291depay: Fix depayloading frames with multiple ANC packets](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3161)
 - [rtprecv: fix deadlock handling RTCP packet in buffer list](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3190)
 - [st2038combiner: Fix off-by-one when ST-2038 pads are skewed](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3156)
 - [textaccumulate: output joined single buffer, add list as meta](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3150)
 - [webrtc: add support for nvv4l2h265enc](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3160)
 - [webrtcsink: handle level-asymmetry-allowed when answering](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3184)
 - [meson: Work around openssl-sys detection bug on Windows](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3158)
 - [meson: Sort entries for deterministic build results](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3209)
 - [Clippy and cargo test fixes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3182)
 - [Fix some hotdoc markdown code blocks in various docs](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3172)

#### gst-libav

 - [Fix build failure with FFmpeg 9.0](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12221)
 - [libav: FFmpeg 9.0 Build Failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5251)
 - [avdemux: Close demuxer on pad deactivation instead of state change and don't use uninitialized audio channel positions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12099)
 - [avdemux: Use a dynamic-sized array for the AVStreams](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12238)

#### gst-rtsp-server

 - [rtsp-server: fix racy leak in test_pool_thread_copy under valgrind](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12201)
 - [meson: Make the g-ir-scanner init section consistent across modules](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12163)

#### gstreamer-sharp

 - No changes

#### gst-python

 - [meson: use dependency('dl') instead of cc.find_library('dl')](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12154)

#### gst-editing-services

 - [meson: Make the g-ir-scanner init section consistent across modules](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12163)
 - [Remove incorrect G_GNUC_CONST annotation for _get_type() functions and some other functions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12157)

#### gst-devtools, gst-validate + gst-integration-testsuites

 - [meson: Make the g-ir-scanner init section consistent across modules and fix validate g-ir-scanner invocation so that it doesn't load any plugins](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12163)
 - [meson: use dependency('dl') instead of cc.find_library('dl')](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12154)
 - [Remove incorrect G_GNUC_CONST annotation for _get_type() functions and some other functions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12157)

#### gst-examples

 - No changes

#### gstreamer-docs

 - No changes

#### Development build environment

 - No changes

#### Cerbero build tool and packaging changes in 1.28.6

 - [gst-plugins-rs: Don't incorrectly package .lib plugin static libs, fixing package binary size regression](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2307)
 - [windows inno installer: add support for v7](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2316)
 - [soundtouch: download the tarball from surina.net vice codeberg.org](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2302)
 - [srt: upgrade to 1.5.6](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2310)
 - [windows.config: fix Windows MinGW cross compilation for certain Rust recipes](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2304)

#### Contributors to 1.28.6

Albert Sjölund, Bernhard M. Wiedemann, Charles Turner, Diego Nieto,
Emiel Van Severen, François Laignel, Gareth Sylvester-Bradley, He Junyan,
Ingmar Steen, Jan Schmidt, Jeongkeun Kim, Jerome Colle, Jihoon Lee,
L. E. Segovia, Maksim Nikolaev, Marcus Hanestad, Mathieu Duponchelle,
Matthew Waters, Nicolas Dufresne, Nirbheek Chauhan, Olivier Crête,
Piotr Brzeziński, Qi Hou, Reilly Brogan, Sanchayan Maity, Sebastian Dröge,
Seungha Yang, Seyi Kuforiji, Thibault Saunier, Tim-Philipp Müller,
Tjitte de Wert,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.6

- [List of Merge Requests applied in 1.28.6](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.6)
- [List of Issues fixed in 1.28.6](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.6)

### 1.28.7 {#1.28.7}

The seventh 1.28 bug-fix release (1.28.7) was released on 07 September 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.7

 - Various [security fixes][security] and playback fixes
 - appsrc EOS handling regression fix for applications pushing EOS into a blocked appsrc
 - glcolorconvert fixes for older OpenGL/GLSL versions
 - mxfdemux: Fix keyframe detection regression and possible artefacts after seeking
 - QML6 GL Overlay output texture lifetime handling fixes
 - opencv: Add support for building against OpenCV 5
 - hip: Add missing API version suffix in HIP support library filename and fix hipcc detection on Windows with HIP SDK 7.x
 - analytics: fix classes off-by-one in ssdtensordec leading to mislabelling of objects in the examples
 - isobmff: Fix min_display_mastering_luminance in mdcv box
 - rtpbin2: rtprecv: limit the number of remote sources being tracked
 - st2038anc: parity bit handling fixes for ST 291 ADF words
 - video converter and videoconvertscale fixes
 - mpegdemux: restore gap event sending in MPEG-PS demuxer
 - typefinding: fix typefinding regressions for ogg and text files
 - Fix x264enc high bit depth support in binary packages
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [cpuid: Clean up NEON and ASIMD getauxval detection + port Orc's elf_aux_info support](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12258)
 - [dataurisrc: Fix empty payloads and unsupported charset conversion](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12407)
 - [pipeline: Avoid lock inversion when handling GST_MESSAGE_RESET_TIME](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12421)
 - [validate: Use a single value type in configs lists](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12343)

#### gst-plugins-base

 - [appsrc: Don't push EOS directly in event handler (regression fix)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12283)
 - [glcolorconvert: don't rely on integer modulus '%'](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12286)
 - [mikey: use TEK_WITH_SALT for proper key/salt separation in KEY_DATA](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12404)
 - [overlay-composition: Don't try to scale high bitdepth rectangles](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12330)
 - [rtpbasedepayload: Don't assert if previous buffer's delayed header extensions are still queued](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12444)
 - [rtsp: message: fix crash when an auth value started with whitespace](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12431)
 - [typefindhelper: Revert "Drop unnecessary check for factories without a function"](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12443)
 - [typefind: regression causes txt file to be detected as subtitle](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5285)
 - [typefindfunctions: Critical warnings when typefinding invalid ogv file](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5279)
 - [validate: Use a single value type in configs lists](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12343)
 - [video-converter: Fix GRAY output border color](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12374)
 - [video-format: Fix annotation on component function](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12425)
 - [videoconvertscale: keep input colorimetry in scale-only elements](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12378)
 - [videotimecode: Fix documentation bug and update annotations](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12255)

#### gst-plugins-good

 - [effectv: quarktv: read from mapped memory to reduce latency and improve performance](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12422)
 - [flxdec: Various read fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12387)
 - [qml6gloverlay: output texture lifetime fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12342)
 - [qtdemux: Add 'stream-format' field for AC-4 caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12371)
 - [qtdemux: Ensure enough data is available for reading closed caption boxes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12437)
 - [rtpmanager: crash on malformed RTCP SDES due to uninitialized values being used](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5277)
 - [rtpmanager: Fix malformed SDES processing segfault](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12375)
 - [rtpsession: implement DoS protection mechanisms](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12436)
 - [scaletempo: fix integer overflow in output_overlap_s16](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12265)
 - [soup: fix redirect uri when not using automatic redirects](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12391)
 - [souphttpsrc: Add new `location-trusted` property](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12438)

#### gst-plugins-bad

 - [amc: Don't set the Hardware class in metadata for sw video codecs](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12327)
 - [d3d12: Fix copy-paste typos](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12368)
 - [d3d12cmdqueue: Fix deadlock during GC](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12353)
 - [d3d12screencapturesrc: Fix out-of-bounds access with monochrome cursors](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12320)
 - [dwritebaseoverlay: Fix assertion 'G_VALUE_HOLDS_UINT (value)'](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12323)
 - [hip: Add missing API version suffix in library filename](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12299)
 - [gstreamer-hip api_version failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5245)
 - [hip: Fix hipcc detection on Windows with HIP SDK 7.x](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12332)
 - [hipstream: Return actual device_id instead of vendor from device_id getter](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12394)
 - [hipmemorycopy: Add missing ifdef guard](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12361)
 - [jpegparse: Fix byte order of JFIF density fields](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12259)
 - [mpegdemux: restore gap sending](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12400)
 - [mxfdemux: Fix keyframe detection](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12324)
 - [onnx: Fix nullptr dereference on ORT init failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12295)
 - [onnxinference: fix dead lock with wrong model file](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12329)
 - [opencv: Support OpenCV 5](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12363)
 - [pnmdec: Protect against bogus dimensions headers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12390)
 - [ssdtensordec: The classes were off by one](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12256)
 - [tsdemux: Add 'stream-format' field for AC-4 caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12371)
 - [validate: Use a single value type in configs lists](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12343)
 - [vulkan(av1,vp9)dec: set access NONE at buffer pool allocation parameters](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12417)

#### gst-plugins-ugly

 - No changes

#### GStreamer Rust plugins

 - [isobmff: Fix min_display_mastering_luminance in mdcv box](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3227)
 - [rtprecv: limit the number of remote sources being tracked](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3229)
 - [rtspsrc2: Fix handling of scheme and parameter parsing](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3237)
 - [st2038anc: Fix inverted even/odd parity on ST 291 ADF words](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3217)
 - [Fix a couple of new Rust 1.97 clippy warnings](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3198)
 - [Sort entries for deterministic build results](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3209)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3200)
 - [closedcaption: update to winnow to 1.0](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3220)

#### gst-libav

 - [avauddec, avaudenc: Don't try channel layout mapping with >64 channels](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12439)

#### gst-rtsp-server

 - No changes

#### gstreamer-sharp

 - No changes

#### gst-python

 - No changes

#### gst-editing-services

 - [validate: Use a single value type in configs lists](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12343)

#### gst-devtools, gst-validate + gst-integration-testsuites

 - [validate: Use a single value type in configs lists](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12343)

#### gst-examples

 - No changes

#### gstreamer-docs

 - No changes

#### Development build environment

 - [wraps: macos-bison-binary: Fix cross-compile when host/build machine cpu family differ](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12312)
 - [wraps: update libnice to 0.1.24](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12402)

#### Cerbero build tool and packaging changes in 1.28.7

 - [x264: Fix high bit-depth support](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2328)
 - [libnice: update to 0.1.24](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2336)

#### Contributors to 1.28.7

Aisuneko icecat, Antonio Rojas, Colin Kinloch, Dominique Leroux, Edward Hervey,
Eric Chandrasekhar,François Laignel, Frank Wennerdahl, Gareth Sylvester-Bradley,
Jan Schmidt, Lei Zhen, L. E. Segovia, Marcus Hanestad, Mark Nauwelaerts,
masa-iwm, Mathieu Duponchelle, Matthew Waters, Nirbheek Chauhan, Pablo García,
Sanchayan Maity, Sebastian Dröge, Seungha Yang, Seyi Kuforiji, Stéphane Cerveau,
Thibault Saunier, Thomas Devoogdt, Tim-Philipp Müller, YoungSoo Lee,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.7

- [List of Merge Requests applied in 1.28.7](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.7)
- [List of Issues fixed in 1.28.7](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.7)

### 1.28.8 {#1.28.8}

The eight 1.28 bug-fix release (1.28.8) was released on 08 October 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.8

 - Various [security fixes][security] and playback fixes
 - Fix adaptivedemux2 HLS and DASH playback regression
 - Fix FLAC audio seeking regression
 - Various RTP depayloader and RTSP client SDP handling fixes
 - MXF demuxer: Added support for reading AAF AIFF-AIFC audio
 - VA-API compositor: Fix alpha blending with Intel driver
 - Windows media audio/video seeking improvements
 - AMD AMF AV1 video encoder force-keyframe fixes
 - Fix endless drain in some FFmpeg wrapper audio encoders and support dual mono
 - hlssink3 improvements
 - ISOBMFF dash/iso/fmp4 muxer fixes for timestamp rollover in 2036
 - cerbero: Rework checksum verification to allow mirror retries
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [baseparse: Fix accumulating of detection buffers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12489)
 - [buffer: Don't leave buffers with dangling memory pointers if appending memory fails](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12616)
 - [buffer: Prevent NULL pointer dereferences when deserializing reference timestamp meta](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12652)
 - [value: fix crash when comparing mixed-type lists](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12649)
 - [ptp: Fix build failures with Rust 1.99](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12617)

#### gst-plugins-base

 - [appsink: Reset EOS state on PAUSED → READY](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12663)
 - [audio-resampler-neon: handle Thumb1-only builds correctly](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12501)
 - [audio-resampler-neon: Follow-up from "fix Thumb encoding and use Clang O2 calculation for strides"](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5280)
 - [audio: video: Validate audio/video meta deserialization & other meta deserialization fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12652)
 - [audioconverter: guard against NULL input in do_convert_out](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12517)
 - [sdpmessage: Avoid sign bit when hex-escaping chars](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12532)
 - [udmabuf: Open device with O_RDONLY instead O_RDWR](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12567)
 - [videoconvertscale: Take GstVideoMeta into account when converting](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12516)

#### gst-plugins-good

 - [adaptivedemux2: Drain downloadhelper main context with the main context as the thread default](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12472)
 - [adaptivedemux2: SIGABRT in downloadhelper_stop() draining transfer context](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5296)
 - [adaptivedemux2: Remove redundant hls_dep fallback, re-enabling unit tests](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12553)
 - [audiofx: Miscellaneous FIR filter fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12615)
 - [flacparse: regression since 1.28 - valid FLAC errors out with "Internal data stream error" after a seek](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5314)
 - [flacparse: Fix resyncing after a seek](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12574)
 - [matroska: Use the display unit for storing the display aspect ratio more accurately](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12572)
 - [matroskamux: DisplayWidth rounding loses aspect ratio for non-integer PARs](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5272)
 - [matroskademux: fix crash caused by bogus xiph codec data packet sizes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12658)
 - [qtmux: preserve earliest reordered presentation time](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12635)
 - [rtph265depay: Check for short packets before processing them](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12655)
 - [rtph265pay: unmap the RTP header before appending the payload](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12547)
 - [rtpsession: Ignore SDES priv RTCP packets with invalid lengths](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12659)
 - [rtp: Various small (RTP and not) depayloader fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12533)
 - [rtpL8depay, rtpL16depay, rtpL24depay: fix out of bounds write for high channel count](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12657)
 - [rtspsrc: Fix handling of missing control attribute with multiple media sections](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12504)
 - [rtspsrc: SIGSEGV in gst_rtspsrc_setup_streams_start() when an SDP media section has no a=control attribute](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5270)
 - [v4l2: fix guint overflow in calculate_max_sizeimage](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12494)
 - [v4l2: object: Don't corrupt the caller's filter caps when probing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12537)

#### gst-plugins-bad

 - [adpcmenc: stop the IMA encode loop before reading past the input frame](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12515)
 - [amfav1enc: Force a key frame on force-key-unit](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12524)
 - [ccutils: Miscellaneous parsing fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12543)
 - [closedcaption: Use truncated length when converting CEA708 / CEA608 S334-1A data too](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12661)
 - [d3d12: Various GstBaseTransform::transform_meta() related fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12480)
 - [jpegparse: handle missing NUL terminator in COM segment](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12526)
 - [hipevent: Fix device ID getter](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12669)
 - [hipmemory: Fix minor leak and typo](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12636)
 - [mpegts: fix GError usage in a loop](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12605)
 - [mxfdemux: Add support for reading AAF AIFF-AIFC audio](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12453)
 - [mxfmux: Fix possible crash when adding a new segment due to frame reordering](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12506)
 - [nvh264dec: Fix top field POC in DPB entry](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12608)
 - [rsvgdec: Fix out-of-bounds read when scanning for SVG end tag](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12660)
 - [rtp: Various small (RTP and not) depayloader fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12533)
 - [segmentationoverlay: Fix off-by-one bug and add test](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12595)
 - [segmentationoverlay: Respect video meta strides](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12566)
 - [va: compositor: Fix alpha blending with Intel driver](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12557)
 - [vmaf: use GST_PARAM_DOC_SHOW_DEFAULT for "threads" property](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12556)
 - [vulkan h26x enc/dec misc fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12575)
 - [vulkan: encoder: DPB slots and DBP barrier fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12570)
 - [vulkan: tests: examples fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12573)
 - [webrtc/nice: Fix crash in nice_candidate_free during gather](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12454)

#### gst-plugins-ugly

 - [asfdemux: Explicitly set packet to zero if seek_time is zero](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12505)
 - [asfdemux: Clamp simple index entry count against the available data size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12656)
 - [rtpasfdepay: Ignore zero-length ASF packets](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12533)

#### GStreamer Rust plugins

 - [fmp4mux: Fix racy test_large_gop_split_at_fragment_boundary_chunked test](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3252)
 - [gifdec: error out if a frameless GIF is somehow supplied](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3268)
 - [gifdec: error out if a frameless GIF is somehow supplied, try 2](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3281)
 - [HLS sink improvements](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3285)
 - [isobmff: Fix NTP seconds roll-over past 2036](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3288)
 - [raptorq: Downgrade to 2.0.0 again](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3256)
 - [reqwesthttpsrc: Handle empty response chunks](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3274)
 - [rtspsrc2: Fix handling of scheme and parameter parsing](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3237)
 - [Reapply "Switch to aws-lc-rs"](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3273)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3272)
 - [meson: Skip validate-plugins if gstreamer-validate-1.0 is missing](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3279)

#### gst-libav

 - [avaudenc: Fix endless drain of encoders that support flushing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12571)
 - [avcodecmap: Take the dual mono case into account](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12578)
 - [avenc_tta: Allow up to 16 channels and use that in the 16 channel test](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12590)
 - [Disable OMX encoders and decoders](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12488)

#### gst-rtsp-server

 - [rtsp-stream: Use updated string length when stripping invalid characters](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12654)

#### gstreamer-sharp

 - No changes

#### gst-python

 - No changes

#### gst-editing-services

 - No changes

#### gst-devtools, gst-validate + gst-integration-testsuites

 - No changes

#### gst-examples

 - No changes

#### gstreamer-docs

 - No changes

#### Development build environment

 - No changes

#### Cerbero build tool and packaging changes in 1.28.8

 - [cerbero: Retry in another case when cargo-cinstall fails on Windows](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2351)
 - [cerbero: Rework checksum verification to allow mirror retries](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2360)
 - [config, filesprovider: make Python module capture version agnostic](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2359)
 - [filesprovider seems to only pick up one pyd file when multiple are present](https://gitlab.freedesktop.org/gstreamer/cerbero/-/work_items/572)
 - [glib-networking: Update to 2.90.0 with OpenSSL backend threading fixes](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2353)
 - [libpng: fix assorted MSVC linking issues](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2355)
 - [soundtouch.recipe: Use the fdo mirror for tarballs](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2352)
 - [util: consider 2025 Server as Windows 11](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2349)

#### Contributors to 1.28.8

Abdulla Anam, Amyspark, Brendan McGrath, Bruno Fournier, David Lincoln,
Finlay Moss, Hunter Ford, Jan Schmidt, Jeremy Whiting, Josef Kolář,
Kushal Arora, L. E. Segovia, Maksim Nikolaev, Marcus Hanestad,
Maxandre Ogeret, Nicolas Dufresne, Nirbheek Chauhan, Olivier Crête,
Piotr Brzeziński, Robert Mader, Qi Hou, Remus Lazar, Sanchayan Maity,
Sebastian Dröge, Seungha Yang, Thibault Saunier, Tim-Philipp Müller,
Víctor Manuel Jáquez Leal, Vivia Nikolaidou, Xabier Rodriguez Calvar,
Xavier Claessens, Zhaoxuan Zhai,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.8

- [List of Merge Requests applied in 1.28.8](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.8)
- [List of Issues fixed in 1.28.8](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.8)

### 1.28.9 {#1.28.9}

The ninth 1.28 bug-fix release (1.28.9) was released on 06 November 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

This release also contains follow-up fixes for two security issues addressed
in earlier releases: an incomplete fix for an out-of-bounds read in the MPEG-4
video parser (GST-SA-2026-0049), and a use-after-free and race condition in
the RTP session DoS protection (GST-SA-2026-0074).

#### Highlighted bugfixes in 1.28.9

 - Various [security fixes][security] and playback fixes
 - decodebin3, playbin3: fix assertion that would crash music players with certain files and sources
 - qtdemux: fix seeking beyond the end of file in push mode
 - flvdemux: don't prematurely EOS on AVC/audio sequence end
 - rtspsrc: Reuse non-compliant URL fallback across tracks
 - H.264 and H.265 RTP depayloader header extension tracking fixes
 - level: Add 24 bits support
 - gtk4paintablesink: Mark EGL display as foreign to not terminate it
 - amfcodec: fix rate_control (H.265, AV1) and gop_size (H.265) properties
 - asio: fix stopping asio element causing crashes
 - cuda: Correctly save alpha and blend on property change
 - HLS: fix awss3hlssink EXT-X-PROGRAM-DATE-TIME moving at twice the speed of the target duration
 - hlssink3: Fix stream writing regression for CMAF and WebVTT sinks
 - isobmff: Fix NTP seconds roll-over past 2036
 - Fix gap event regression in MPEG-PS demuxer with certain subtitle streams
 - qsv, d3d11, d3d12: Build fixes on latest msys2 environment
 - va: do not advertise unsupported formats in encoder caps
 - v4l2 video decoder fixes including delay negotiation for H.264 and H.265 for better decodebin2 compatibility
 - wayland: output hotplug fixes
 - webrtcsink: add support of mpph264enc encoder (rockchip)
 - Rust plugins: enable cross-compilation with sysroot in Meson build
 - cerbero: update ca-certificates and pip, and fix issue with rolling distro versions
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [paramspecs: Fix GType name mess with GstParamSpecArray/Fraction](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12915)
 - [taglist: don't critical when parsing random strings](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12819)
 - [value: Skip the caps attempt when a bracketed value can't be caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12810)
 - [value: unset the GValue when parsing a value token fails](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12912)
 - [value: validate int/double/fraction ranges when parsing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12864)
 - [doc: Passing size=-1 to gst_buffer_extract_dup() returns all data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12754)
 - [baseparse: Don't dereference frame->buffer after a zero-sized finish_frame() and explicitly forbid negative skip values from handle_frame()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12746)
 - [base: Avoid memcpy()/memset() with NULL pointers and zero size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12872)
 - [ptp: Make sure the ptp-helper tests are compiled and running unless tests are disabled](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12973)

#### gst-plugins-base

 - [appsink: keep queued sticky events across a flush](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12986)
 - [eagl and vulkan: Remove internal_view from the superview when finalizing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12975)
 - [decodebin3 aborts on giostreamsrc + parsebin with ID3-tagged MP3](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5181)
 - [decodebin3: Crash in GstPad playing a MP3 file](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4972)
 - [decodebin3: mq_slot_handle_stream_start: assertion failed: (collection)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4756)
 - [decodebin3: Null-deref crash in `gst_decodebin_input_link_to_slot` with Strawberry player](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4626)
 - [discoverer: Fix use-after-free when a stream reuses its parent](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12906)
 - [parsebin: Handle lazy stream-id generation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12716)
 - [qsv,d3d11,d3d12: Build fixes on latest msys2 environment](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12757)
 - [samiparse: Drop already parsed text from the HTML context buffer](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12820)
 - [samiparse: Fix when encountering unclosed tags to prevent slowdown](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12880)
 - [udmabuf: Allow disabling via env var](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12843)
 - [video: fix undefined behaviour on empty unregistered user data meta](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12867)
 - [video: vbi: reject pixel widths narrower than one conversion group](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12911)
 - [videoconvertscale: Don't scale in the padding described by GstVideoMeta](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12718)

#### gst-plugins-good

 - [adaptivedemux2: Ensure period stream access is protected by the right mutexes everywhere / Fix recursive scheduler lock double unlocks on stream preparation interruption](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12974)
 - [adaptivedemux2: Restrict URI schemes in the download helper](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13002)
 - [flvdemux: Don't report EOS on AVC/audio sequence end](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12751)
 - [hlsdemux: Validate PKCS7 padding before unpadding decrypted fragments](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12753)
 - [imagefreeze: keep the caps across a flush](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12925)
 - [level: Add 24bits support](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12816)
 - [mpegaudioparse: Avoid OOB read when looking for Xing header](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12774)
 - [qml6glsrc: Qt6GLWindow destructor abort due to active render thread callback](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12850)
 - [qml6glsrc: fix possible race with Qt6GLWindow::onSceneGraphInvalidated](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12795)
 - [qtdemux: Harden CENC parsing against crafted sample_count](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12781)
 - [qtdemux: fix seek beyond the end of file in push mode](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12808)
 - [rtph264depay: Fix out of bounds read in MTAP16/MTAP24 depayloading](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13003)
 - [rtph264depay: rtph265depay: Various delayed header extension tracking fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12826)
 - [rtpsession: fix source use-after-free on DoS protection](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12981)
 - [rtpvrawdepay: Validate caps before using them](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13005)
 - [rtsp: unset response even on error path](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12756)
 - [rtspsrc: Reuse non-compliant URL fallback across tracks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12813)
 - [scaletempo: drop empty buffer instead of outputting 0-sized with no GAP](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12817)
 - [v4l2: fix non-constant initializer in colorspace_variants](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12920)
 - [v4l2bufferpool: deactivate other pool on start failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12865)
 - [v4l2bufferpool: fix buffer leak on streamon failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12698)
 - [v4l2dec: fix POLLERR from dec loop](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12921)
 - [v4l2object: accept any colorimetry on coded OUTPUT caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12699)
 - [v4l2object: providing aligned size when propose allocation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12935)
 - [v4l2videodec: Don't cancel pending source change when draining](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12769)
 - [v4l2videodec: fix codec_data leak](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12823)
 - [v4l2videodec: race condition between drain and source change](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/3522)
 - [v4l2h265dec fails negotiation with H.265 stream using colorimetry=2:3:0:1](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5142)
 - [vpxdec: Implement no-op drain callback](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12768)

#### gst-plugins-bad

 - [amfcodec: fix rate_control(h265, av1) and gop_size (h265) properties](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12723)
 - [analyticsoverlay: Remove Visualization classifier](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12741)
 - [androidmedia: Fix drain deadlock when the srcpad loop stops](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12996)
 - [asfmux: Fix header size calculation for non-BMP characters in string tags](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13006)
 - [asfmux: Minor fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12983)
 - [asio: fix stopping asio element causing crashes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12777)
 - [codecparsers, videoparsers: Fix OOB accesses and undefined behaviour found by fuzzing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12874)
 - [codecparsers: Fix undefined shift in nal_reader_get_ue](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12771)
 - [codecparsers: h265: Do not overflow conformance window size](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12899)
 - [codecparsers: h265: Free SEI payload when parsing fails](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12959)
 - [codecparsers: h26x: Reject NALs with forbidden_zero_bit set](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12962)
 - [codecparsers: vp9: Do not read past the end of the frame data](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12806)
 - [cuda: Correctly save alpha and blend on property change](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12778)
 - [cudaipc: Release Unix socket server resources on teardown](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12758)
 - [d3d12h264enc: Various fixes and enhancement](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12682)
 - [eagl and vulkan: Remove internal_view from the superview when finalizing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12975)
 - [faac: support faac >= 2.0 (faac_* API)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12985)
 - [festival: check read return value](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13004)
 - [h26*parse: Reject malformed NALs with forbidden_zero_bit set](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12767)
 - [h264 parsing : UB fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12854)
 - [h264decoder: Fix division by zero on bogus SPS dimensions](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12841)
 - [h264parse: Don't finish a zero-sized frame when no start code follows](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12746)
 - [h265parse: only extrapolate duration for vcl nal](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12733)
 - [h265parse: Fix use of uninitialized HRD parameters](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13000)
 - [h265parser: Handle oversized SEI payloads](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12748)
 - [h266parser: Fix infinite loop parsing picture timing SEI](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12792)
 - [h266parser: Fix out-of-bounds write when parsing DCI](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12926)
 - [h266parser: Validate that rectangular slices fit into the tile grid](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12883)
 - [hlsdemux: Validate PKCS7 padding before unpadding decrypted fragments](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12753)
 - [ivfparse: Reject frame sizes that overflow the size check](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12907)
 - [mpeg4videoparse: Clamp VOS length when no terminating start code](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12802)
 - [mpegdemux: compare to segment position for sending gap updates](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12946)
 - [mpegts: Various OOB reads and similar](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13007)
 - [mpegts: Various fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12919)
 - [mxf: Fix metadata creation by using g_object_new, not g_type_create_instance](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12852)
 - [mxfdemux: fix a typo and improve log](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12745)
 - [mxfdemux: fix out-of-bounds read  when looking up delta entry by delta_id](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12998)
 - [qsv,d3d11,d3d12: Build fixes on latest msys2 environment](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12757)
 - [rfbsrc: Various fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12972)
 - [tensordecoders: fix leaks in classifiertensordec](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12860)
 - [tsdemux: Check AC-3 descriptor length before reading its fields](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12707)
 - [unixfdsink: Fix race when starting and stopping quickly](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12784)
 - [v4l2codecs: h264, h265: negotiate with the first picture](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12940)
 - [v4l2codecs: vp9: Minimize memory allocation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12922)
 - [va: do not advertise unsupported formats in encoder caps](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12706)
 - [va: {vp8,vp9,av1}enc: check the result of gst_va_encode_picture_new()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12845)
 - [vc1parser: Zero-initialize parsed structures](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12876)
 - [video: fix undefined behaviour on empty unregistered user data meta](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12867)
 - [videoconvertscale: Don't scale in the padding described by GstVideoMeta](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12718)
 - [vmnc: Drop colour cursor on pixel format change and various other crash fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13001)
 - [vmnc: Render the correct cursor part when clipped & don't produce invalid RGB shift masks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12870)
 - [vulkan: fix memory leaks in decoders](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12878)
 - [vulkanh265dec: pass sps_scaling_list_data_present_flag from the SPS](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12732)
 - [wayland: output hotplug fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12821)
 - [wpe2: Fix mouse pointer buttons mismatch](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12731)

#### gst-plugins-ugly

 - No changes

#### GStreamer Rust plugins

 - [aws: Update BehaviorVersion](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3311)
 - [aws: putobjectsink: Fix missing content/header properties on the request](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3376)
 - [awskvssignaller: fix missing Tokio runtime in start()](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3315)
 - [basedepay: fix off-by-one two-byte extension parsing](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3378)
 - [deepgram, spotify, webrtc: update webpki-roots to 1.0.10](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3336)
 - [gtk4paintablesink: Mark EGL display as foreign to not terminate it](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3322)
 - [hlsbasesink: Fix incorrect PDT values with system as PDT reference](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3320)
 - [hlssink3: Fix stream write regression for CMAF and WebVTT sinks](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3345)
 - [isobmff: Fix NTP seconds roll-over past 2036](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3288)
 - [isobmff: elst box must be inside an edts box](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3342)
 - [livesync: Avoid subtle timing problems around repeating buffers](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3343)
 - [rtpbin2: Couple of minor fixes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3367)
 - [rtspsrc2: Fix UDP receive timeouts](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3339)
 - [rtspsrc2: Update mykey](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3314)
 - [rtspsrc2: Various SDP related fixes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3331)
 - [transcriberbin: Support older errorignore element](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3353)
 - [webrtcsink: add support of mpph264enc (rockchip)](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3341)
 - [webrtcsrc: fix deadlock when the ICE connection fails](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3347)
 - [update mp4-atom to 0.17](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3365)
 - [meson build: Enable cross-compilation with sysroot](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3375)

#### gst-libav

 - [avviddec: honor decode-only flag from buffers upstream](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/12879)

#### gst-rtsp-server

 - No changes

#### gstreamer-sharp

 - No changes

#### gst-python

 - No changes

#### gst-editing-services

 - No changes

#### gst-devtools, gst-validate + gst-integration-testsuites

 - No changes

#### gst-examples

 - No changes

#### gstreamer-docs

 - No changes

#### Development build environment

 - No changes

#### Cerbero build tool and packaging changes in 1.28.9

 - [bootstrap: update pip](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2377)
 - [build-tools: fix break for rolling release](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2375)
 - [build: Fix symbolication_options changes applying to class instead of instance](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2381)
 - [ca-certificates: Update to 2026-10-20](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2371)
 - [cerbero: cache: write cerbero-deps-uploader ssh private key file with unix newlines](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2388)
 - [openjpeg: don't copy the MSVC redistributables to the Cerbero dist folder](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2384)

#### Contributors to 1.28.9

Albert Sjölund, Alicia Boya García, Amyspark, Andreas Cord-Landwehr,
Azat Nurgaliev, Ben Ashby, Bartel Wilhelm, Benjamin Gaignard, Daeho Ro,
Daniel Golle, Daniel Morin, David Maseda Neira, Detlev Casanova,
Dominique Leroux, Edward Hervey, Fabien Danieau, François Laignel, Haihua Hu,
Ignacio Casal Quinteiro, Jakub Adam, Jan Schmidt, Jens Kleintje, Kushal Arora,
Leo Zhen, L. E. Segovia, Mark Nauwelaerts, Mathieu Duponchelle, Matthew Waters,
Michael Krasnow, Michael Olbrich, Nicolas Dufresne, Nirbheek Chauhan,
Patrick Gansterer, Philippe Normand, Piotr Brzeziński, Qian Hu (胡骞),
Qi Hou, Robert Mader, Ruben Gonzalez, Sanchayan Maity, Sebastian Dröge,
Seungha Yang, Thibault Saunier, Tim-Philipp Müller, Víctor Manuel Jáquez Leal,
Vincent Legrand, Xavier Claessens, Yannis Güdel,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.9

- [List of Merge Requests applied in 1.28.9](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.9)
- [List of Issues fixed in 1.28.9](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.9)

### 1.28.10 {#1.28.10}

The tenth 1.28 bug-fix release (1.28.10) was released on 10 December 2026.

This release only contains bugfixes and important [security fixes][security].
It *should* be safe to update from 1.28.x and we recommend you do so at your
earliest convenience.

[security]: https://gstreamer.freedesktop.org/security/

#### Highlighted bugfixes in 1.28.10

 - Various [security fixes][security] and playback fixes
 - Fix gapless loop with matroskademux and other QoS enabled demuxers
 - audioconvert: Fix positioned to unpositioned conversion with matching channel count
 - glcolorconvert: fix incorrect alpha with 10-bit WebM/VP9 files
 - matroskademux: Repair empty FLAC metadata blocks at the end of CodecPrivate (fixing regression)
 - qt6/qml6 crash fix and other stability improvements
 - videoflip: Fix passthrough not working by default
 - applemedia fixes for macOS 27.3+
 - av1enc: respect libaom 64 threads limit
 - cuda: fix race conditions in cuda memory handling, plus various cudaconvert fixes and improvements
 - dtlsenc regression fix
 - faac: support build against faac >= 3.0
 - spandsp: support build against spandsp 3
 - Fragmented MP4 muxer fixes
 - rtp: Add H.263+ RTP payloader/depayloader in Rust
 - rtpsmpte291depay: Preserve PTS on all ANC packets from the same RTP packet
 - speechmatics: expose replacements property and fix disconnection issues in transcriber
 - webrtcsink: fix race when a new session is created while shutting down
 - webrtcsink: add support for x265enc and improve H.265 level/tier negotiation
 - Python bindings improvements and a regression fix
 - Various bug fixes, build fixes, memory leak fixes, and other stability and reliability improvements

#### gstreamer

 - [basesink: Fix late buffers being dropped forever with ::prepare()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13147)
 - [input-selector: Clear pad tags under the pad's object lock on reset](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13126)
 - [pad: clean up internal iterator on error](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13353)
 - [task: lock before checking the shared pool](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13381)
 - [typefindhelper: fix peeks at the cache end and caps after EOS](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13134)
 - [netclock: clean up failed thread creation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13383)
 - [gst-launch: Fix hang when an error is posted before the main loop runs](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13076)
 - [cmake: Add Android shared stdlib to the ignored system libraries](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13062)
 - [Use GLib refcounting instead of manual refcounting logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13016)

#### gst-plugins-base

 - [audioconvert: Fix crash when setting mix-matrix property](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13296)
 - [audioconvert: Fix positioned->unpositioned conversion with matching channel count](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13303)
 - [decodebin3, streamsynchronizer: Fix gapless loop with matroskademux and other QoS enabled demuxers](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13420)
 - [glcolorconvert: multiply alpha by in_bitdepth_factor for planar YUVA to planar YUVA](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13046)
 - [gldownload: Allow modifiers for direct RGBA import](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13142)
 - [gldownload: Fix regression causing modifier mismatch](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13339)
 - [riff: prevent chunk-size overflow when skipping junk](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13186)
 - [rtsp: bound default Content-Length allocation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13072)
 - [subparse: Avoid quadratic rescans when stripping escaped tags](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13377)
 - [urisourcebin: Hold parsebin's state lock while unlocking and syncing it](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13267)
 - [urisourcebin: state change deadlock between parsebin and typefind](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/4472)
 - [uvcsink: Honour the filter of CAPS queries](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13144)
 - [video-converter: Fix high bitdepth YUV format border color](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13050)
 - [video-convert: videoconvertscale produces magenta borders with I422_10LE](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5419)
 - [video: convert: Check cropped size to enable resampling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13073)
 - [Use GLib refcounting instead of manual refcounting logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13016)

#### gst-plugins-good

 - [adaptivedemux2: Fix leak of the origin URI for http-headers events](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13220)
 - [adaptivedemux2: fix use-after-free in transfer error handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13386)
 - [imagefreeze: race condition when FLUSH_START or FLUSH_STOP is received](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13240)
 - [imagesequencesrc: fix resource leak on type detection failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13404)
 - [isomp4, rtpjitterbuffer: fix potential integer overflow](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13385)
 - [isomp4: fix resource leak for qtmux and qtdemux](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13396)
 - [matroska: fix resource leak in parse_header on error paths](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13398)
 - [matroskademux: Repair empty FLAC metadata blocks at the end of CodecPrivate (fixing regression)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13234)
 - [mpdparser: states: test: Fix mpdparser null string strdup crash, and repair macOS-specific -good test failures](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13225)
 - [mpg123audiodec: Fix initialization race condition resulting in a crash on ARM](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13241)
 - [pngdec: Fix out-of-bounds write when decoding 16-bit colour images](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13323)
 - [pngenc: fix resource leak on memory allocation failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13402)
 - [qml6: fix crash on the GL thread when a monitor is removed](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13237)
 - [qt6glrenderer: iterate the thread local event loop just before stop](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13286)
 - [rtp: depayloaders: Put limits to frame reconstruction](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13253)
 - [rtp: Unbounded memory growth (DoS) in vp8, vp9, mp4g, jpeg, h263p, j2k, theora, vorbis depayloaders](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5359)
 - [rtpceltpay: error out if anyone tries to use this element](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13195)
 - [rtph265pay: fix uninitialized variable and incorrect bit operation in AP header](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13384)
 - [rtpjitterbuffer: Wake both timer waiters on flush](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13382)
 - [rtpjitterbuffer: fix uninitialized ssrc and double unmap in RTCP handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13387)
 - [rtpvorbisdepay, rtptheoradepay: drop fragments too short for the length field](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13193)
 - [rtspsrc, hls: fix memory leaks](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13405)
 - [rtspsrc, rtphdrext-colorspace: fix uninitialized variables](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13390)
 - [splitmuxsink: Drain all pending GOPs at EOS, fix wrong state after reuse](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13222)
 - [splitmuxsink: Provide a reference duration](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13135)
 - [v4l2videoenc: make output state caps writable before modification](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13140)
 - [videoflip: Fix passthrough not working by default](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13028)
 - [wavparse: apply null-buffer guards to](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13300)
 - [xingmux: Fix seek truncation because of integer overflow with > 8MiB files](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13075)
 - [Use GLib refcounting instead of manual refcounting logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13016)

#### gst-plugins-bad

 - [applemedia: Fix error -6661 when creating a CVPixelBuffer on macOS 27.3+](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13108)
 - [av1enc: respect libaom 64 threads limit](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13077)
 - [av1enc: fails when there's more than 64 cores](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5428)
 - [codecparsers: h26x: Cap the number of parsed SEI messages](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13362)
 - [codecparsers: nalutils: Bound SEI payload size without rescanning the RBSP](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13374)
 - [codecs: h264decoder: Bump without reordering even if the DPB is full](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13273)
 - [cuda: Fix some races when copying/uploading memories](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13324)
 - [cudaconverter: Pop CUDA context in dispose](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13207)
 - [cudaconverter: Release g_kernel_table_lock before CuModuleLoadData](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13181)
 - [cudaconvertscale: Lazily create converter on passthrough](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13201)
 - [cudaconverter: Various small fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13284)
 - [d3d12h264dec: "Couldn't allocate output buffer" after a seek, when downstream wants system-memory NV12](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5459)
 - [dtlsconnection: clear BIO retry flags before writing](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13170)
 - [dtlsenc: endless "Wrote 0 B" loop and unbounded memory growth when a webrtcbin is shut down while SCTP sends (regression from the BIO read retry change)](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5442)
 - [faac: support faac >= 3.0](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13317)
 - [GstPlay: solve crash during dispose](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13024)
 - [h264decoder: Handle incomplete field picture and gap field support](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13182)
 - [h264parser: bound PPS pic_size_in_map_units_minus1](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13191)
 - [h264parse: Derive the end position of a pic_timing SEI ending an AU](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13266)
 - [libde265dec: Various minor fixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13099)
 - [mpdparser: Fix null string strdup crash](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13226)
 - [mxfdemux: Fix seeking near or past the end of a file](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13227)
 - [mxfmpeg: Detect H.264 keyframes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13117)
 - [mxfmux: Minor index related bugfixes](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13173)
 - [nvcodec: Fix SEGV](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13299)
 - [nvcodecs: fix build on devices without nvenc e.g. tegra](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13044)
 - [nvcodec: fails to build with CUDA platform having no dGPU](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/work_items/5420)
 - [nvh264enc: Enable VUI bitstream_restriction_flag](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13256)
 - [onnx: disable onnxruntime telemetry again](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13123)
 - [onnx: fix api calls to disable Telemetry](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13205)
 - [opencv: motioncells: let each element own its MotionCells object](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13203)
 - [play: Correct callback behavior to prevent duplicates](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13375)
 - [qroverlay: fix leaks of the QR code and the overlay pixels buffer](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13082)
 - [spandsp: Build with spandsp 3](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13091)
 - [unixfdsrc: Drop buffers with PTS/DTS before pipeline start time](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13175)
 - [uvcsink: Honour the filter of CAPS queries](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13144)
 - [v4l2codecs: propagate flushing when acquiring the output buffer](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13029)
 - [v4l2codecs: vp9: Keep the pool on downstream renegotiation](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13141)
 - [vc1parser: use checked bit reads in get_unary()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13189)
 - [vkqueue: unlock the device on command pool creation failure](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13197)
 - [vksink: fix queue leak after gst_vulkan_queue_run_context_query](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13329)
 - [vulkan: encoder: fail picture init when the input has no encode view](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13315)
 - [vulkan: encoder: use 30/1 for rate control when the frame rate is unknown](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13326)
 - [vulkan: fix encode feedback query handling](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13188)
 - [vulkan: h264encoder: describe the colour in the VUI](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13346)
 - [vulkan: h264encoder: don't truncate the VUI timing and sample aspect ratio](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13338)
 - [webrtcbin: take ref on webrtcbin while task are queued](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13320)
 - [webrtcdsp: add c++17, c++20 support with meson](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13251)
 - [Use GLib refcounting instead of manual refcounting logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13016)

#### gst-plugins-ugly

 - No changes

#### GStreamer Rust plugins

 - [awstranscriber2: break out of loop when pausing source pad task](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3397)
 - [cdgdec: fix pool negotiation](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3485)
 - [claxondec: fix channel position mapping](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3491)
 - [closedcaption: line_reader: Various cleanups / fixes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3477)
 - [fallbacksrc: Reset should_post_collection when the custom source stops](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3409)
 - [fmp4mux: Fix splitting fragments at EOS and empty chunk drains](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3456)
 - [fmp4mux: Keep chunked fragment starts on keyframes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3489)
 - [gtk4: Pass the stride of tiled dmabufs in bytes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3431)
 - [hlsmultivariantsink: Push more video buffers in tests](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3444)
 - [rtp: Add H.263+ RTP payloader/depayer](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3423)
 - [rtp: basepay: Renegotiate on the next opportunity after SSRC collision / rtpbin2: Send SSRC collision events in the correct direction](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3387)
 - [rtp: minor rtpmpadepay clean-up, and move move chrono to dev-dependencies in Cargo.toml](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3424)
 - [rtpbin2: Couple of minor fixes](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3367)
 - [rtpsmpte291depay: Preserve PTS on all ANC packets from the same RTP packet](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3390)
 - [speechmatics: expose replacements property](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3412)
 - [speechmaticstranscriber: fix disconnection issues](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3411)
 - [webrtc: aws: Update BehaviorVersion](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3450)
 - [webrtcsink: fix race when a new session is created while shutting down](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3481)
 - [webrtcsink: give each codec discovery its own ID](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3415)
 - [webrtcsink: handle the bitrate of x265enc](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3401)
 - [webrtcsink: treat an offer's H.265 level and tier as an upper bound](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3399)
 - [Miscellaneous fixes for fallbacksrc/switch tests](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3393)
 - [meson: docs: add missing requirement for gstcheck when docs=enabled](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3396)
 - [meson: fix the doc option name](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3400)
 - [rtp-types: bump to 0.2](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3428)
 - [raptorq: Update to 2.0.2](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3440)
 - [Fix a couple of new clippy 1.100 warnings](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3454)
 - [Update Cargo.lock](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3408)
 - [Update dependencies](https://gitlab.freedesktop.org/gstreamer/gst-plugins-rs/-/merge_requests/3405)

#### gst-libav

 - [Use GLib refcounting instead of manual refcounting logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13016)

#### gst-rtsp-server

 - No changes

#### gstreamer-sharp

 - No changes

#### gst-python

 - [gst-python: Stop using deprecated Structure.foreach() and GhostPad.construct()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13295)
 - [python: Add ParamArray and ParamFraction aliases](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13212)
 - [python: Don't pass Caps and Structure arguments to Boxed.__init__()](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13304)
 - [python: Fix Gst.Fraction crash on Python < 3.12 and test_plugin override loading](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13361)

#### gst-editing-services

 - [Use GLib refcounting instead of manual refcounting logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13016)

#### gst-devtools, gst-validate + gst-integration-testsuites

 - [Use GLib refcounting instead of manual refcounting logic](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13016)
 - [dots-viewer: Enable meson cross-compilation with a sysroot](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/merge_requests/13121)

#### gst-examples

 - No changes

#### gstreamer-docs

 - No changes

#### Development build environment

 - No changes

#### Cerbero build tool and packaging changes in 1.28.10

 - [dragonfire: migrate to crates.io](https://gitlab.freedesktop.org/gstreamer/cerbero/-/merge_requests/2411)

#### Contributors to 1.28.10

Amyspark, Christian Gmeiner, Clément Péron, Daniel Golle, Daniel Morin,
Darío Clavijo, Dominique Leroux, Edward Hervey, Erik Fröbrant, Filip Boive,
François Laignel, Gerbert Kaandorp, Guillaume Desmottes, Haihua Hu,
Jan Alexander Steffens (heftig), Jian Li, Jurijs Satcs, Knard, Leonid Poliakov,
Mathieu Duponchelle, Matthew Waters, Michael Grzeschik, Michael Krasnow,
Nicolas Dufresne, Nils Schimmelmann, Nirbheek Chauhan, Pavel Guzenfeld,
Piotr Brzeziński, Qi Hou, Ray Tiley, Roman Kuzmenko, Roman Miniailov,
Ruben Gonzalez, Sai Pranav, Saket Kumar Mall, Sanchayan Maity, Sebastian Dröge,
Seungha Yang, Shigeharu Kamiya, Sourav Paul, Stepan Mikhailiuk,
Stéphane Cerveau, Suchir Kavi, Sungjoon Moon, Thibault Saunier, Tomas Granath,
Tim-Philipp Müller, Víctor Manuel Jáquez Leal, Vincent Legrand,
Xabier Rodriguez Calvar, Xavier Claessens, Yannis Güdel,

... and many others who have contributed bug reports, translations, sent
suggestions or helped testing. Thank you all!

#### List of merge requests and issues fixed in 1.28.10

- [List of Merge Requests applied in 1.28.10](https://gitlab.freedesktop.org/groups/gstreamer/-/merge_requests?scope=all&utf8=%E2%9C%93&state=merged&milestone_title=1.28.10)
- [List of Issues fixed in 1.28.10](https://gitlab.freedesktop.org/groups/gstreamer/-/work_items?scope=all&utf8=%E2%9C%93&state=closed&milestone_title=1.28.10)

## Schedule for 1.30

Our next major feature release will be 1.30, and 1.29 will be the unstable
development version leading up to the stable 1.30 release. The development
of 1.29/1.30 will happen in the git `main` branch of the GStreamer mono
repository.

The schedule for 1.30 is still to be determined, but we are now entering the
API freeze period for 1.30, so it will likely be released in early 2027.

1.30 will be backwards-compatible to the stable 1.28, 1.26, 1.24, 1.22, 1.20,
1.18, 1.16, 1.14, 1.12, 1.10, 1.8, 1.6, 1.4, 1.2 and 1.0 release series.

<a id="1.27.1"></a><a id="1.27.2"></a><a id="1.27.50"></a><a id="1.27.90"></a>
## 1.27 pre-releases (superseded by 1.28)

<!-- Add some anchors for the old pre-releases since anchors are handled
     client side so we can't add server side redirects to the 1.27 page.
  -->

- [1.27.1 development snapshot release notes][rn-1.27.1]
- [1.27.2 development snapshot release notes][rn-1.27.2]
- [1.27.50 development snapshot release notes][rn-1.27.50]
- [1.27.90 pre-release release notes][rn-1.27.90]

[rn-1.27.1]: https://gstreamer.freedesktop.org/releases/1.27/#1.27.1
[rn-1.27.2]: https://gstreamer.freedesktop.org/releases/1.27/#1.27.2
[rn-1.27.50]: https://gstreamer.freedesktop.org/releases/1.27/#1.27.50
[rn-1.27.90]: https://gstreamer.freedesktop.org/releases/1.27/#1.27.90


- - -

*These release notes have been prepared by Tim-Philipp Müller with contributions from Daniel Morin, Nirbheek Chauhan, Philippe Normand, Sebastian Dröge, Thibault Saunier, Víctor Manuel Jáquez Leal, and Xavier Claessens*

*License: [CC BY-SA 4.0](http://creativecommons.org/licenses/by-sa/4.0/)*
