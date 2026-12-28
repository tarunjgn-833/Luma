# Luma • image laboratory

## Studio 0.7 · offline RAW development

Open **build-studio/Luma.app**, choose a DNG or a rendered image and press Export. The defaults are Natural, Instant and JPEG. The left pane shows the decoded base render. For RAW this already includes demosaicing, camera white balance, the initial tone curve and any quality-dependent noise processing. Reset clears the creative edits. Natural restores the automatic starting look. Load profile switches to any previous .look style. No network calls, generative processing, extra model weights or bundled camera SDKs.

### Four quality settings

| Mode | Portable Bayer processing | JPEG/HEIC encoder quality parameter |
|---|---|---|
| Instant | Bilinear demosaicing | 0.90 |
| Balanced | Direction-aware green interpolation | 0.93 |
| High | Balanced plus one noise-aware same-color sensor pass | 0.96 |
| Max | Two sensor passes and wider chroma smoothing at elevated ISO | 0.98 |

All four retain the same resolution for this sample. For a rendered JPEG or HEIC input, the mode controls lossy export quality. PNG is retained for debugging. For other supported RAW types, macOS may use draft decoding in Instant. A quality setting requests a processing path, without guaranteeing any time budget or always improving the picture.

### Inputs and limits

- The portable decoder in core/dng.cpp handles a restricted TIFF/DNG layout with 16-bit uncompressed strips, an even-sized full active Bayer area, a 2 × 2 RGB color filter pattern, black/white levels, a camera matrix and AsShotNeutral. It supports at most 64 million sites and 16,384 pixels on an axis. Tested on a OnePlus 13 DNG. Color is an approximate single-matrix rendering. Lens, profile, distortion and opcode processing are incomplete.
- Single-file RAW formats outside this subset can fall back to the OS Core Image RAW filter when supported. Studio reports Luma RAW or macOS RAW. Generic decoder failure returns an error.
- Use **File → Add DNGs to burst** after opening the shortest effective exposure. Select up to seven more DNGs from the same framing, sensor mode, lens and aperture. Use different captures, not copies. Keep shutter × ISO within 16× of the anchor and shoot a static scene. **File → Use first image only** returns to the reference. The experimental merger handles equal exposures or brackets with a global even-pixel shift within ±16 pixels. It rejects poor matches and inconsistent or saturated samples. It does not provide subpixel, local motion, lens switching or rotation compensation. Use a tripod. A successful merge is not proof that every subject aligned.
- Output is 8-bit SDR sRGB. The portable decoder uses float sensor data before rendering to the existing 8-bit edit pipeline. Full HDR output, raw-domain manual reprocessing, camera control, semantic skin recognition and trained models remain future work. No source EXIF or GPS is copied.
- **Style → Learn from current settings** explicitly adds the active slider values to a local running average. **Apply personal style** loads it. **Forget personal style** clears it. Only averages and a count are stored in local app preferences. This is simple preference averaging, without a trained photo model. It never changes the Natural default.

### Command line and sample verification

From the project folder after building, with a new destination filename:

```sh
DNG="$HOME/Downloads/IMG20261219221114.dng"
build-studio/raw_check "$DNG"
build-studio/grade "$DNG" Natural.look My-photo.jpg instant
build-studio/grade short.dng Natural.look merged.jpg max medium.dng long.dng
```

The CLI accepts jpg, jpeg, heic or png by extension. Modes are instant, balanced, high and max. The two optional arguments above illustrate additional DNG captures for a burst. Use the first command to check this particular sample's sensor metadata. The last example requires actual matching exposures.

The OnePlus 13 sample has ISO 1000, 0.03 s shutter, f/1.6 and orientation 6. The sensor measures 4096 × 3072, yielding 3072 × 4096 portrait JPEGs. Zeroing the embedded preview in a temporary copy gave byte-identical Instant output. One Mac CLI run per mode, including JPEG save but excluding process startup, measured 459, 437, 497 and 612 ms respectively. Peak resident memory was about 233, 234, 280 and 327 MiB. Additional burst frames increase memory use. Measure again before targeting Android. The bundle itself used about 232 KiB of disk with system frameworks external.

If HEIC encoding is unavailable, use JPEG. See [the RAW workbook](IMAGE_PROCESSING_RESEARCH.html#29) and [the longer-term design](RESEARCH.md).

## Desktop comparison lab

Open build-studio/Luma.app in Finder. To rebuild on macOS with Apple command line tools and CMake 3.22+ use the following commands from the project directory.

```sh
cmake -S . -B build-studio -DCMAKE_BUILD_TYPE=Release
cmake --build build-studio --parallel
ctest --test-dir build-studio --output-on-failure
open build-studio/Luma.app
```

Open photo (⌘O) or drop a DNG, JPEG, HEIC or PNG into either pane. Both panes use the same oriented sRGB preview capped at 1600 pixels on the long edge. The left shows the base render. Start with Natural, adjust sliders, and use Fit, 2× or 4× with drag to pan both panes together. Zoom enlarges the preview. For fine texture inspect the exported file separately. Reset returns all controls to identity. Open another photo to keep testing the current look.

Save profile (⌘S) writes a portable .look file anywhere you choose. Load profile restores it. Export reopens the original and applies the current settings at up to 8192 pixels on the long edge. Keep the source file in place. Processing is local and SDR only. Preview downsampling before grading can cause small differences from a reduced export. The desktop app shares Photo.mm with the CLI and core/engine.cpp with Android.

### Detail controls · Studio 0.6

Open [Detail-study.look](Detail-study.look) with Load profile or select Detail beside Light and Color. Use the Result view. Noise reduction smooths similar 3 × 3 RGB neighbors. Sharpening emphasizes fine transitions. Texture and Clarity adjust progressively broader contrast with signed strengths. The inspector reports the denoising change and the three contrast contributions in code values before rounding and limiting. See [the interactive lessons](IMAGE_PROCESSING_RESEARCH.html#25).

Bypass detail retains the slider positions and disables all four effects for the preview, saved settings and export. Toggle again or move a detail slider to restore them. Reset detail clears only this panel. The v4 profile appends noise and sharpening (0–1), then texture and clarity (−1 to +1) to the twelve v3 fields. Existing profiles keep their original behavior.

The engine operates on graded SDR bytes. Its radii are fixed in pixels at the processing resolution. Zooming the preview does not replace a full-resolution check of the exported file. For reproducible results compare identical input dimensions and decoded RGB.

### Color controls · Studio 0.5

Switch **Light → Color** beside the sliders. The shared Exposure, Shadow lift, Contrast and Saturation row stays visible. Both panels affect the result. Select Result to see the grade, since the two lighting maps deliberately show the unchanged source lighting model.

- Raise **Auto WB** from 0 to 1 for automatic correction from eligible original pixels. The slider controls the strength of a bounded gray-world estimate. If fewer than 1% qualify, automatic correction is neutral.
- For a measured alternative, click an unclipped gray area in either pane, then press **Set gray**. This averages suitable original pixels in a 5 × 5 preview patch, turns off Auto WB and sets Temperature and Tint. Pin another area to resample.
- **Temperature** goes from blue to warm amber. **Tint** goes from green to magenta. Values are relative stops. **Vibrance** changes muted colors most. Use Saturation for a global change.
- The Color inspector shows channel gains before luminance normalization, relative chroma and the vibrance multiplier before gamut limiting. Reset color keeps lighting and restores saturation to 1. Reset clears all controls. Adaptive retains your color values while Soft loads a complete legacy profile.

Try [Color-study.look](Color-study.look) or [the interactive color lab](IMAGE_PROCESSING_RESEARCH.html#24). New v3 profiles append Auto WB (0–1), Temperature, Tint and Vibrance (each −1 to 1) to the v2 fields. Earlier profiles remain supported. See [the math](IMAGE_PROCESSING_RESEARCH.md) in chapters 21–24.

### Inspect lighting · Studio 0.4

Open a photo and choose **Adaptive**. The left pane stays on the original. Above the right pane, choose one of three views.

- **Result** shows the graded photo.
- **Guided base** shows the grayscale lighting estimate before adjustments. Vary Radius to see neighborhood size change. This view stays available with Local light off.
- **Local EV** shows only the local adjustment. Amber means brightening, blue means darkening, and black means no local change. Intensity scales with absolute EV up to 1.35 stops. Enable Local light for a nonzero map. Auto exposure and manual EV deliberately do not appear here.

Hover either pane to sample a preview pixel. Click to pin it, then move sliders or switch views. Click elsewhere to move the pin or choose Unpin to resume tracking. Drag to pan at 2× or 4×. Matching rings mark the pixel in both panes. Coordinates start at (0,0) in the top-left of the oriented preview.

The first row reports original and graded RGB codes, linear luminance Y, the guided base in log₂ stops relative to white and the local EV correction. The second gives the auto exposure contribution and linear Y after each tone operation. RGB includes saturation and rounding, so final Y may differ slightly from the pre-encoding contrast value. The right histogram and pixel results always describe the grade. Maps and selection markers never enter PNGs or profiles.

### Adaptive lighting · Studio 0.3

Open baseline.png and press Adaptive. The original stays on the left. Turn each checkbox off and on to compare the same settings with one stage bypassed. Dragging a strength slider activates it above zero. Reset followed by one checkbox isolates that algorithm at 50%. Radius has an effect only when Local light is active. The line below the controls explains the last stage touched.

| Control | Experiment | What the engine does |
|---|---|---|
| Auto exposure | Compare a dim interior with a bright sky | Estimates log₂(0.18 / median) in stops, bounds it between −0.75 and an upper limit from +0.45 to +1.25 based on the 99th percentile, then multiplies by strength. Near-black or near-white medians skip automatic correction. Manual EV adds to this bias. |
| Highlights | Check texture in clouds and light-colored fabric | Subtracts 1.4 × strength × z³ × (1 − z) after exposure. This darkens upper tones with black and white fixed. Fully clipped texture stays lost. |
| Local light | Inspect shaded areas beside bright objects | Applies a guided filter to log₂ luminance. The local exposure pulls the estimated base toward 18% gray by half the difference in stops, bounded to −0.85 through +1.35 and tapered in deep shadows. |
| Radius | Compare 1% and 15% at fixed strength | Sets the window radius relative to the long edge. The filter pools local averages and second moments on a grid up to 320 samples wide or tall, then interpolates coefficients at pixel resolution. Inspect edges for halos. |

The histograms show encoded luminance from black to white. Heights use square-root counts scaled to each peak. Median and P99 report relative linear light. Clip counts pixels with any RGB channel at 255, including naturally saturated colors. Auto EV is the applied automatic component only. Preview and export run the same pipeline, recomputing statistics at their respective resolutions. Small differences are expected.

Adaptive.look stores v2 followed by manual EV, shadow lift, contrast, saturation, auto exposure strength, highlight strength, local strength and radius in percent. Strengths range from 0 to 1, radius from 1 to 20. A bypassed stage saves with zero strength. Profiles with default adaptive settings still serialize as v1. Both formats load in Studio and the rebuilt CLI. The preset is an experimental starting point for rendered SDR images.

```sh
build-studio/grade baseline.png Adaptive.look my-adaptive.png
```

## Try a photo on macOS from the terminal

Open Terminal in this folder. Requirements are Apple command line tools, CMake 3.22+ and a C++17 compiler. The core and tests also build on other desktop systems with CMake and a C++17 compiler. Image I/O uses Apple frameworks on Mac.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build -V
photo="/absolute/path/to/photo.jpg"
build/grade "$photo" app/src/main/assets/neutral.look baseline.png
build/grade "$photo" app/src/main/assets/soft.look graded.png
open baseline.png graded.png
```

Use a new output path each time. The Mac tool reads the first ImageIO image, applies orientation, caps the long edge at 8192 and writes an SDR JPEG, HEIC or PNG. Large images may require hundreds of MB. Use opaque SDR photos. Transparency is flattened onto white. Neither client preserves source EXIF, HDR gain maps or wide gamut. Always keep your original. Compare the two exports on the same display, at the same brightness and zoom.

## Tune the look

Copy soft.look and change its single line. The fields in order are version, exposure bias in stops (−2 to 2), shadow lift (0 to 1), contrast (−0.5 to 0.5), saturation (0 to 2). Example below.

```
v1 0.10 0.38 0.12 1.04
```

The exposure parameter sets near-black gain with a smooth shoulder that retains white. It is a creative bias, not a camera exposure setting. Set all adjustments to zero and saturation to 1 for exact identity. Android loads soft.look from packaged assets. Rebuild after editing. The same look runs for every device. Device calibration is future work.

## Android Studio

Open the Luma directory. Install SDK platform 35, build tools 36.0.0, NDK (Side by side) 28.2.13676358 and SDK CMake 3.22.1 from SDK Manager. Use JDK 17 or a compatible Studio JBR. Set ANDROID_HOME to the SDK location or let Studio write local.properties. The project uses AGP 9.1.1 and Gradle 9.3.1. Initial sync may require internet. See [Google's compatibility table](https://developer.android.com/build/releases/agp-9-1-0-release-notes).

Run app on an API 28+ device from Studio or use the included Unix launcher.

```sh
./gradlew :app:assembleDebug
"$ANDROID_HOME/platform-tools/adb" install -r app/build/outputs/apk/debug/app-debug.apk
```

Open photo → Show original → Show grade → Save graded PNG. The Android prototype limits exports and previews to 2048 px on the long edge. Save always exports the grade. Choose a fresh document. Finish saving before rotating or leaving the activity. State is not persisted through recreation. Camera permission is optional for photos. Inspect cameras → Copy gives a local report. Facing 0 means front and 1 means back. Zero minimum duration means unknown. The list selects 16:9 sizes starting at 1280 pixels wide. It cannot certify video modes or sustained performance.

## Implementation and verification

- core/engine.h defines a synchronous in-place operation on caller-owned, opaque sRGB RGBA8 rows. No Android dependencies. Inputs require a full stride for every row. Use separate buffers for concurrent calls.
- mac.mm and app/bridge.cpp adapt native buffers. Java handles Android lifecycle, decoding, storage and Camera2 metadata. No network or storage permission.
- tests/check.cpp checks neutral identity, padded rows, grayscale monotonicity and endpoints, malformed looks and short buffers. The benchmark times 10 synthetic 1080p grades with a buffer copy, excluding I/O.
