# From OnePlus photos to consistent video

## Decision

Build a portable C++17 library inside a thin Android app. Keep a desktop client for fast experiments. Ship one process and pass buffers by reference. Design the first test around the rear main lens at 1×, SDR, 1920 × 1080, 30 fps. Start with imported stills, including frames decoded from stock video. Test recorded clips offline before building a replacement camera. The most useful early discovery may be that the stock app already captures a better master than a third-party app can obtain.

### What can actually improve?

The visual target combines highlight retention, believable skin, neutral whites, shadow texture, smooth motion, low noise and stable exposure. There is no evidence yet that the sensor, compression, rendering or display dominates this particular comparison.

[OnePlus India](https://www.oneplus.in/13/specs) lists Dolby Vision at 1080p and 4K, both 30 and 60 fps. [Apple's HDR metadata note](https://developer.apple.com/documentation/technotes/tn3145-hdr-video-metadata) describes Dolby Vision capture and display considerations on iPhones. A shared format says little about the artistic rendering. Compare SDR against SDR first. A player that maps HDR into SDR differently can change the verdict even on identical footage. A phone photo can also include an [Ultra HDR gain map](https://developer.android.com/media/grow/ultra-hdr/display) that a simple PNG export loses.

[Google's HDR+ research](https://research.google/pubs/burst-photography-for-high-dynamic-range-and-low-light-imaging-on-mobile-cameras/) illustrates why still photos are a misleading sole input. Several aligned raw exposures can provide cleaner shadows before the ISP renders a photo. This is an example of a technique, not a statement about OnePlus internals. Ordinary video frames already include demosaicing, denoising, sharpening and compression. A tone curve can reveal encoded texture but cannot recover a region clipped to uniform white. Lifting crushed shadows can expose codec blocks. Motion blur often looks natural during playback. Forcing every frame to freeze motion can increase noise and stutter.

### First experiment on the OnePlus 13

1. Record the exact model, firmware, camera app, lens, zoom, HDR mode, stabilization, frame rate and light source. Clean the lens. Use the same framing and a tripod for static comparisons. Record the iPhone model and settings if available.
2. Shoot a still and a 10-second stock SDR clip at 1080p30 in each scene below. Repeat in stock Dolby Vision if available. Capture the same scenes on the reference phone close together in time. Keep original files off messaging apps.
3. Decode SDR video frames using a range-aware decoder into tagged sRGB. Take early, middle and late frames with timestamps. Do not judge using screenshots of HDR playback. Preserve the HDR master separately for an HDR-capable workflow. The current tool takes image files only.
4. Process the still and each SDR video frame with neutral and soft. Randomize presentation. Compare at matched size, then inspect faces, hair, leaves, edges and gradients at 100%. Assess playback separately when the clip processor exists.

| Scene | Measure | If it fails |
|---|---|---|
| Face near bright window | Clipped sky area and face brightness | Check whether source still has sky texture. If video channels are saturated, change capture or use HDR |
| Gray card and skin under mixed LEDs | Neutral patch RGB ratios, skin preference and banding | Inspect AWB and mains flicker before adding a color matrix |
| Dark room with moving hands | Static patch noise, ghost trails and moving detail | Lower shadow lift. Test motion-masked temporal denoise |
| Foliage, fabric and slow pan | Halos, aliasing and block breakup | Compare stock and higher bitrate encode. Avoid extra sharpening |
| Walk from shade into sunlight | Exposure settling, hue jumps and stabilization crop | Examine AE/AWB history, lens switches and motion |
| Sunset or gradient wall | Banding and hue shifts | Audit range conversions and bit depth at every boundary |

If the grade helps video frames as well as photos, proceed to offline rendering. If it helps photos alone, inspect what the video lost. If only a particular player looks flat, fix color interpretation first. If still frames look good but clips look poor, prioritize temporal stability, motion and pacing.

## Architecture and responsibilities

| Boundary | Owns | Reason |
|---|---|---|
| Android host | Picker, lifecycle, Camera2 sessions, codecs, storage, job progress | OEM and OS APIs change independently of rendering |
| Input adapters | Decode, rotation, plane strides, color metadata, hardware buffer lifetime | Protect algorithms from camera layout assumptions |
| Portable engine | Analysis, transforms, state, validation, reference output | Repeatable tests on desktop and phone |
| Execution backends | Scalar reference, then GPU texture passes, optional accelerated kernels | Hardware changes should preserve the intended look |
| Policy | Capabilities, measured performance, device corrections, user preferences | A model name cannot establish sustainable throughput |

Only the still-image subset exists today. Java keeps this small Android client free of additional UI dependencies. Kotlin is a good choice as sessions and jobs grow. Keep JNI at one call per image or submitted frame. Avoid per-pixel crossings. C++ alone does not unlock the ISP. Prototype with GPU shaders via OpenGL ES for preview and export. Consider Vulkan compute only if profiling shows a benefit. Defer neural models until specific failure cases justify their memory, power and training costs.

### Processing contract

Current path is opaque sRGB RGBA8 → inverse sRGB transfer lookup → linear Rec.709 luminance → exposure shoulder, shadow lift and contrast → hue-preserving chroma limit → sRGB lookup → PNG. Neutral bypasses arithmetic. This is display-referred grading. It does not estimate lighting or perform denoising. A global curve gives a stable baseline and makes changes easy to isolate.

Next introduce a FrameDescriptor with dimensions, crop, orientation, per-plane address or texture, row and pixel strides, bit depth, range, chroma siting, YUV matrix, primaries, transfer, timestamp, exposure, ISO, lens and optional white balance metadata. Mark unknown fields explicitly. Keep separately owned FrameLease objects alive until GPU fences signal completion. Model a stream as prepare → submit → drain → reset. Still images use a fresh context. Allocate scratch buffers at preparation and bound the queue.

- Convert YUV with the declared matrix and range. Test limited and full range ramps. Do not assume adjacent YUV planes, fixed strides or sRGB transfer for video.
- Use float reference math and RGBA16F working textures where supported. Normalize inputs to a declared working space. Treat scene raw, rendered SDR, HLG and PQ as different inputs. RAW requires black level, lens shading, demosaicing and camera color transforms. Avoid applying those sensor corrections to already rendered JPEG.
- After the global baseline, test noise-aware shadow lift and edge-aware local contrast separately. Watch for halos around faces and trees. [Deep bilateral learning](https://research.google/pubs/deep-bilateral-learning-for-real-time-image-enhancement/) motivates estimating a low-resolution adjustment field and applying it at full resolution. Start with a deterministic approximation. Published timing is not a device benchmark.
- Encode SDR video with correct BT.709 metadata and range. For HDR, preserve precision end to end. Validate 10-bit capture, effects, encoder, file metadata and playback before offering it. Prefer HLG10 as the first HDR target where available. [Android HDR capture](https://developer.android.com/media/camera/camera2/hdr-video-capture) documents the conditional HLG10 requirement on Android 13+ cameras advertising ten-bit dynamic range. Do not copy dynamic Dolby Vision metadata after changing pixel values.

### What changes when images become video

A fixed grade can be applied independently. Adaptive estimates need history. Estimate robust percentiles and neutral patches on a small image. Smooth log exposure and color gains using alpha = 1 − exp(−elapsedSeconds / timeConstant). Tune separate brightening and darkening constants and bound the rate of change. Reset on cuts, camera changes, seeks or timestamp discontinuities. Track the effect of camera AE so the renderer does not repeatedly counteract it.

Use motion confidence to combine aligned neighboring frames on static areas only. Reject occlusions and moving boundaries. Offline processing can look ahead. Live mode should begin with causal history. Disable denoise if it leaves trails. Treat stabilization as a separate feature. [Google's stabilization study](https://research.google/blog/fused-video-stabilization-on-the-pixel-2-and-pixel-2-xl/) shows the importance of sensor timing and rolling shutter. Start with a supported device stabilization mode and avoid double stabilization.

## Device discovery and recommendations

[Camera extensions](https://developer.android.com/media/camera/camera-extensions) expose preview and still effects without providing equivalent video capture. [Android stream combinations](https://developer.android.com/media/camera/camera2/multiple-camera-streams-simultaneously) constrain simultaneous capture. An advertised size on a single output does not guarantee preview plus recording plus analysis. The included probe is an inventory, not a recommendation system.

1. Enumerate logical and accessible physical cameras, focal lengths, hardware level, stream formats, durations, AE ranges, stabilization, ten-bit profiles and constraints. Identify the main lens by field of view and observed routing. Never assume camera ID 0. Query PRIVATE encoder surfaces separately from CPU YUV. Treat 2K as an ambiguous label and show exact dimensions, including 2560 × 1440 or 2048 × 1080 only when actually supported.
2. Intersect candidate modes with encoder MIME, profile, bit depth, alignment, bitrate and size/rate support. Inspect hardware acceleration and performance points when present. [MediaCodec capabilities](https://developer.android.com/reference/android/media/MediaCodecInfo.VideoCapabilities) distinguishes standard limits from performance measurements. Check GPU texture size, render formats, memory and import support.
3. Validate the exact session where supported, then start a real session. Measure timestamps, actual delivered fps, encoder backlog, frame losses, GPU completion, memory and thermal behavior. Run a short qualification first and a 10-minute sustained recording before promoting a tested profile. Use [Android thermal signals](https://developer.android.com/games/optimize/adpf/thermal) when available. Missing readings mean unknown.
4. Rank valid candidates by user intent. Start with 1080p30 SDR. Prefer stable pacing over optional local detail. Offer higher resolutions and HDR independently when verified. Fall back to lighter preview, original recording plus offline export, a lower supported capture mode with user consent, or import-only. Do not silently switch file format mid-recording.
5. Cache results per build fingerprint, camera, exact stream combination, codec, backend and engine version. Revalidate after updates. Keep reports local by default.

### Configuration strategy

Keep three separate layers. A look describes artistic intent. Calibration describes measured color and noise per source, lens and mode. A performance policy selects stages and quality levels. Resolve generic defaults → validated device family → firmware and lens override → mode override, then intersect with live capability checks. User look strength is independent. Never let a configuration force unsupported capture.

For OnePlus 13, initially use no calibration correction. Fit a matrix only after chart captures under daylight and indoor lighting. Hold out other scenes for evaluation. Keep stock JPEG, stock video and Camera2 YUV profiles separate. Imported media may have been captured on another phone, so never infer its camera from the editing device. New devices normally need data. A new module is justified for a different input format, a reproducible driver issue or a truly different backend.

## Performance and delayed export

| Mode | Time per frame | Pixels per second | Relative load |
|---|---:|---:|---:|
| 1920 × 1080 at 30 | 33.33 ms | 62.2 M | 1× |
| 2560 × 1440 at 30 | 33.33 ms | 110.6 M | 1.78× |
| 3840 × 2160 at 30 | 33.33 ms | 248.8 M | 4× |
| 3840 × 2160 at 60 | 16.67 ms | 497.7 M | 8× |

A single RGBA16F read and write at UHD60 moves about 7.96 GB/s before extra passes, preview or encoding. One such frame is 63.3 MiB. Fuse operations, reuse textures and avoid CPU readback. Evaluate [AHardwareBuffer](https://developer.android.com/ndk/reference/group/a-hardware-buffer) for compatible imports. Validate actual sharing and synchronization on hardware.

Suggested initial gates, subject to field testing, are p95 effect time below 70% of the frame interval, no sustained queue growth, no unexplained timestamp gaps or audio drift and no thermal collapse over 10 minutes. Pipeline latency can exceed one interval if stages overlap. Throughput and latency must be measured separately. The Mac scalar benchmark does not qualify any phone.

**Offline first.** Import the stock master. For a fixed GPU effect, assess [Media3 Transformer](https://developer.android.com/media/implement/editing-app) for decode, effects, audio and export. Test its HDR behavior explicitly. Use MediaCodec directly if precise frame history or surface control requires it. Preserve presentation timestamps and pass through compatible audio. Render to a separate temporary file, validate decode, duration, rotation, colors and A/V sync, then publish. Re-encoding can lose detail. Keep the master.

**Record now, finish later.** Record a clean hardware-encoded master and show a lightweight preview. Persist source access, look version, processing settings and job state. Show measured ETA, space requirements, pause and cancellation. At 15 processed fps a 60-second 30 fps clip takes roughly two minutes before overhead. At 50 Mb/s each minute needs about 375 MB per file. Account for master, output and scratch. For long jobs checkpoint segments with overlap to rebuild temporal history. Android 15+ for apps targeting 35+ imposes [background foreground-service time limits](https://developer.android.com/develop/background-work/services/fgs/timeout), including a shared six-hour mediaProcessing budget per 24 hours. Design for interruption and recovery.

## Release sequence and evidence required

| Stage | Exit requirement |
|---|---|
| 0.1 imported SDR photos | Host path complete. Verify Android native build, picker, EXIF rotation, odd sizes, export, memory and permission denial on phone |
| 0.2 OnePlus still tuning | Collect paired stills and decoded frames across the six scenes. Blind compare against neutral and stock on unseen scenes. Reject skin shifts and meaningful clipping regressions |
| 0.3 offline SDR clips | Match reference grade on decoded frames before encoding, test variable frame timing, cuts, cancellation and audio sync. Measure temporal brightness variance in static regions |
| 0.4 camera recording | Compare public Camera2 master with stock. Verify mode selection, sustained 1080p30 and recoverable delayed export on the OnePlus |
| 0.5 live and HDR | GPU parity on ramps and color patches, measured sustained budgets, verified HDR display and SDR fallback. Qualify 4K and 60 fps independently |
| Broader rollout | Test multiple GPU families and low-memory devices. Retain generic import and conservative fallback. Publish capabilities per tested combination |

Record source and output hashes, firmware, look version, build, timing percentiles, dropped frames and reviewer preferences. Use color-chart error only against a known target. Pixel similarity to another brand's rendering is a poor standalone quality metric.
