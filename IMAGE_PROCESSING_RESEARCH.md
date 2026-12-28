# Luma · How a photograph works

[Open the interactive workbook](IMAGE_PROCESSING_RESEARCH.html) · [Current engine](core/engine.cpp) · [Longer-term architecture](RESEARCH.md)

**Studio 0.7** · [Develop a simulated OnePlus 13 sensor patch](IMAGE_PROCESSING_RESEARCH.html#29).

**Studio 0.6** · [Start with noise reduction](IMAGE_PROCESSING_RESEARCH.html#25) or [open the complete detail lab](IMAGE_PROCESSING_RESEARCH.html#28).

**Studio 0.5** · [Start the color lessons](IMAGE_PROCESSING_RESEARCH.html#21) or [open the full color and lighting lab](IMAGE_PROCESSING_RESEARCH.html#24).

**Studio 0.3** · [Jump to Adaptive Lighting](IMAGE_PROCESSING_RESEARCH.html#17) for the implemented algorithms, or [open the combined lab](IMAGE_PROCESSING_RESEARCH.html#20) to trace one pixel through the engine.

Start at the top. Each chapter has a matching experiment in the HTML file. Predict the result, move one control, then explain the change in your own words. Use the built-in test scene first. Later, repeat the photographic exercises on a OnePlus original. No programming background is assumed.

**Reading the equations.** A letter stands for a number. A prime mark in R′ means an encoded value. A subscript like xᵢ means the value at position i. A dot or × means multiply. A slash means divide. A raised ² means multiply the number by itself. A caret in code-like math means a power, so 2^3 is 8. C++ uses pow for powers. Σ means add up the terms, |x| means distance from zero, and clamp(x) means keep x between 0 and 1. An arrow shows a transformation. Round only at the output unless a lesson deliberately demonstrates rounding.

**Scope.** Our real pipeline handles ordinary rendered photos. The lab also simulates future algorithms. An experiment demonstrates a principle and does not establish a OnePlus calibration. All displays in the workbook are standard dynamic range.

## 01 · Seeing contrast

Imagine a white shirt in sunlight and the same shirt under a table. The sunlit cloth sends much more light toward you. Your visual system still recognizes both as white because it uses the surroundings to interpret the light. A camera records measurements. A photograph has to suggest those relationships on a screen with its own brightness limits.

**Contrast is how strongly two regions stand apart.** Brightness asks how light a patch looks. Contrast asks how easily you can distinguish it from its neighbor. You can brighten both and leave their numerical difference unchanged. The perceived difference can still change.

![Two equal central patches against different surrounds](guide-assets/surround.svg)

**Try it.** Compare the centers. Now make the backgrounds match. Both centers have the same stored value throughout. A sampled number and a visual judgment answer different questions.

### Three useful measurements

For alternating light and dark stripes, Michelson contrast is (bright − dark) / (bright + dark). With light levels 0.6 and 0.2 the answer is 0.5. Double both without clipping and the ratio stays 0.5. Add 0.2 to both and the ratio falls to 0.333. A veil of glare does something similar.

For a small mark on a uniform field, Weber contrast is (mark − background) / background. A mark at 0.3 on 0.2 gives +50%. Avoid division by zero. For a textured region, RMS contrast is the standard deviation of its light values. Subtract the average from each value, square, average and take the square root. Noise increases that statistic too.

**In Luma.** Global contrast changes the whole tone scale. Local contrast separates neighboring structures. A crisp photograph can have gentle overall contrast and strong texture in the subject. A pleasing image is a subjective target. Pick one failure to fix before touching a slider.

## 02 · Pixels, RGB and precision

Zoom into a photo until it becomes tiles. One tile is a pixel. A channel is one measurement per tile. A typical screen combines red, green and blue light additively. One RGB triplet describes the amounts to request. At equal channel values a calibrated RGB display gives a neutral gray relative to its white. Red plus green gives yellow, all three at maximum give white. These are screen primaries, distinct from paint mixing.

A bit is a switch with two possibilities. Eight bits give 2^8 = 256 choices, numbered 0 through 255. A byte is eight bits. RGB8 stores three bytes per pixel. RGBA8 adds alpha, a coverage or opacity value. Our engine expects opaque pixels with alpha 255. The Mac adapter flattens transparency on white. Premultiplied alpha means stored colors already include the opacity factor. Grading those directly can create dark fringes.

**Try it.** Make orange with (255,128,0). Lower the bit depth. Smooth gradients break into bands. Try pure yellow, then remove green. Observe that dropping precision leaves the endpoints intact.

### Quantization

Normalize a code by dividing by 255. For b bits let M = 2^b − 1. Quantize x by round(x × M) / M. At 3 bits, 0.5 becomes 4/7 ≈ 0.571. The maximum rounding error is half a step. More bits give finer steps. Dynamic range additionally depends on what physical levels those steps represent. Dithering adds a tiny controlled variation before rounding to trade contour lines for faint grain.

**In Luma.** A 4000 × 3000 RGBA8 buffer uses 48,000,000 bytes before padding. Stride is the byte distance between row starts. In our interleaved layout pixel (x,y) starts at base + y × stride + 4 × x. Some rows contain padding. A planar layout stores channels in separate arrays. Keep intermediate results in floating point, which allows fractions and values outside 0–1. Quantize once at export.

## 03 · sRGB, gamma and linear light

RGB names three channels. A color space tells us what they mean. Think of a map with coordinates, a reference point and a scale. The **primaries** define the actual red, green and blue. The **white point** defines the neutral mixture. D65 is a standard daylight-like white, roughly 6500 kelvin. A **transfer function** translates between a stored number and a light-related value. The set of representable colors is the **gamut**.

sRGB is a specific standard RGB space widely used for photos and web graphics. Its stored numbers devote relatively fine steps to darker light levels. Gamma is often used loosely for this curvature. The actual sRGB curve combines a straight segment near black with a power function.

![Encoded 128 versus a half-light mixture at 188](guide-assets/mix.svg)

**Try it.** Mix equal amounts of black and white. Averaging codes gives 128. Averaging emitted light gives a code near 188. This is why blending or blurring encoded values can produce dark seams.

### Work the calculation

For encoded s in 0–1, decode to linear light L with the following [sRGB equations and conversion matrices](https://www.w3.org/TR/css-color-4/#color-conversion-code).

```
decode(s) = s/12.92                         if s ≤ 0.04045
          = ((s + 0.055)/1.055)^2.4         otherwise

encode(L) = 12.92 × L                       if L ≤ 0.0031308
          = 1.055 × L^(1/2.4) − 0.055       otherwise
```

128/255 ≈ 0.502. Decode gives 0.216 of reference white. To emit half of reference white, encode(0.5) ≈ 0.7354 and multiply by 255. This yields 188. An 18% linear gray encodes near 118. The exact middle of the code range and an 18% photographic reference are different choices.

**Linear** means doubling the number doubles the represented light. Decoding a finished JPEG gives display-relative linear values. The phone already chose exposure, contrast and colors. Inverting sRGB cannot undo those decisions or recover sensor measurements.

**In Luma.** Tables in core/engine.cpp cache 256 decodes and 65,536 encodes. A lookup table or LUT is a precomputed function. A 1D LUT maps one number at a time. A 3D color LUT indexes a cube by all three channels and interpolates between sampled colors. Neither sees neighbors. Use linear values for light mixing and intentional perceptual coordinates for appearance edits.

## 04 · Rec.709 and brightness

Two pure colors with the same maximum channel can look dramatically different. Green contributes much more to standard photometric luminance than blue. **Luminance** measures light weighted by a standard human visual response. Absolute display luminance uses candelas per square metre, also called nits. Here Y is relative to reference white. Perceived lightness also depends on adaptation and context.

[Rec.709 or BT.709](https://www.itu.int/rec/R-REC-BT.709/en) is a television recommendation. sRGB and Rec.709 share primaries and D65 white. Their standard transfer conventions differ. **Linear Rec.709 RGB** means linear values expressed using those primaries. It does not tell you whether the values describe the original scene or a rendered display.

### A matrix is a set of recipes

Take a vector, an ordered list (R,G,B). Each matrix row says how much of each input goes into one output. The following rounded matrix converts linear sRGB into CIE XYZ, a standardized three-number description of a color stimulus. Y is the luminance row. X and Z help specify color.

```
X = 0.4124 R + 0.3576 G + 0.1805 B
Y = 0.2126 R + 0.7152 G + 0.0722 B
Z = 0.0193 R + 0.1192 G + 0.9505 B
```

**Try it.** Switch between pure red, green and blue. Pure green has Y ≈ 0.7152. The equally luminous gray is encode(0.7152) ≈ 0.862 or code 220. A simple RGB average would give 85 for all three primaries. The standard row sums to 1 so neutral values remain neutral.

**Luma versus luma.** The project name is Luma. In imaging, luma Y′ is a weighted combination of nonlinear R′G′B′. Linear luminance Y combines decoded values. For pure red, 709 Y′ = 0.2126 while encode(Y) ≈ 0.498 in sRGB. The order of weighting and encoding matters. Our engine uses Y.

**In Luma.** An ICC profile is a color description embedded in or associated with an image. Display P3 uses different primaries and can express colors outside sRGB. Convert using the source profile before applying our weights. Simply relabeling a P3 file changes its meaning. The current Mac adapter requests an sRGB drawing space. Early conversion sacrifices some wide-gamut colors.

## 05 · YUV and the declared matrix

Think of a detailed monochrome drawing plus two color overlays. Many camera and codec interfaces call this family YUV. The digital representation usually meant is Y′CbCr. Historical analog YUV uses related but differently scaled quantities. Y′ carries luma. Cb describes a blue difference and Cr a red difference. Gray has zero color differences. Green can be recovered because it already contributed to luma.

**Declared matrix** means the conversion coefficients specified for the source by its metadata or interface contract. A decoder has to know which recipe the encoder used. BT.601 and BT.709 have different weights. The matrix, primaries, transfer curve and numeric range are four separate facts. See the [Linux color encoding reference](https://docs.kernel.org/userspace-api/media/v4l/colorspaces-details.html).

### Encode and decode a real triplet

Use normalized nonlinear RGB values. For 709, Kr = 0.2126, Kb = 0.0722 and Kg = 1 − Kr − Kb. For the common 601 matrix use 0.299 and 0.114.

```
Y′ = Kr R′ + Kg G′ + Kb B′
Cb = (B′ − Y′) / (2 × (1 − Kb))
Cr = (R′ − Y′) / (2 × (1 − Kr))

R′ = Y′ + 2 × (1 − Kr) Cr
B′ = Y′ + 2 × (1 − Kb) Cb
G′ = (Y′ − Kr R′ − Kb B′) / Kg
```

For red (1,0,0), Y′ = 0.2126, Cb ≈ −0.1146 and Cr = 0.5. In nominal 8-bit limited range, round (16 + 219 Y′, 128 + 224 Cb, 128 + 224 Cr) to get (63,102,240). Subtract offsets and divide by the same scales before decoding. Full range commonly uses Y′ × 255 and chroma centered around 128 with a scale of 255, rounded and bounded to a byte.

**Try it.** The lab encodes with 709 limited range. Decode as 601 to see a color error. Decode as full range to see lifted blacks and dull whites. Black at code 16 becomes 16/255 and white at 235 becomes 235/255. Stretching full as limited causes the opposite problem, crushing extremes.

### What 4:2:0 throws away

4:4:4 has a color pair per pixel. 4:2:2 halves horizontal chroma resolution. In common progressive 4:2:0, four luma samples in a 2 × 2 block share one Cb and one Cr. That is six samples instead of twelve. Chroma siting tells you where a color sample lies relative to luma. Thin red lettering can bleed even with sharp luma. A plane is an array of samples. Pixel stride tells you how far apart neighboring samples are in memory.

**In Luma.** A decoder should resolve range → chroma upsampling → inverse matrix → transfer decoding → primary conversion. Preserve precision and flag missing metadata. The lab uses already encoded sRGB channels as a teaching signal to isolate the matrix. The current image adapter already supplies RGB. Applying another YUV conversion there would introduce an error.

## 06 · Exposure and the histogram

A histogram counts how many pixels fall into each interval. Left means dark, right means bright. It discards location. Shuffle all pixels and the histogram stays identical. A dark concert and an underexposed room can both lean left.

**Try it.** Increase exposure one stop at a time. Watch the rightmost bin and the count of pixels with any channel at the ceiling. A clipped red channel can damage a sunset before overall luminance looks white. The lab plots encoded gray equivalents of linear luminance to make shadow detail visible. The vertical axis uses square-root counts so small populations remain visible.

### Stops and dynamic range

A stop is a factor of two in light. Exposure compensation in EV here means multiplying linear values by 2^EV. One stop moves 0.18 to 0.36, two stops to 0.72. A value of 0.7 goes to 1.4 after one stop. If we clamp to 1, all higher values collapse into the same white. A later darkening step cannot separate them.

Dynamic range in stops = log₂(brightest usable signal / darkest usable signal). log₂ asks how many doublings get you there. A ratio of 1024 gives 10 stops. Usable shadows depend on noise. At capture, a longer shutter collects more light but can blur movement. Aperture controls the opening. ISO describes sensitivity settings associated with gain and rendering. Increasing gain alone collects no additional photons.

### An automatic starting point

Sort linear Y values. P50 is the median. P99 is the value at or below which about 99% of observations fall. A first heuristic is EV = log₂(0.18 / max(P50,0.001)). A median of 0.09 suggests +1 stop. If P99 is 0.8, a straight gain capped to keep it under 0.95 permits only log₂(0.95/0.8) ≈ 0.25 stops. A shoulder can make room.

**In Luma.** Studio now reports percentiles, the fraction with any channel at 255 and the applied auto bias. Chapter 17 gives the exact rule. Make the target optional. A snowy field should usually remain bright and a silhouette dark. Test a constant black image and a single bright lamp. The present engine uses a shoulder even for its EV control. This lesson deliberately shows hard clipping for comparison.

## 07 · Contrast and tone curves

A tone curve is a graph of input light along the bottom and output light up the side. A diagonal means unchanged. Above it means brighter. The slope measures how far apart nearby inputs end up. A slope of 2 takes two shades separated by 0.01 and spreads them roughly 0.02 apart. Flat sections erase differences. Negative slope reverses their order.

![Tone curves and reference diagonal](guide-assets/curves.svg)

**Try it.** Move contrast from −0.5 to +0.5. The middle of the curve steepens while the ends flatten. Find a pair of nearby midtones and then check bright clouds. Increasing contrast everywhere at once is impossible if black and white are fixed and the range is already full.

### Derive Luma's S curve

Start with z. We want no change at 0, 0.5 and 1. Multiply three factors that vanish at those points. Use 2z − 1 so the sign flips halfway. The engine uses f(z) = z + c × z × (1 − z) × (2z − 1).

With c = 0.5, inputs 0.25 and 0.75 become 0.203125 and 0.796875. Their difference rises from 0.5 to 0.59375. The derivative, the slope at one point, is 1 + c × (−6z² + 6z − 1). For the allowed c from −0.5 to 0.5 it stays positive, so ordering survives.

**In Luma.** The pivot is 0.5 linear, code 188. Many ordinary photo midtones lie below it. Raising contrast can make a face darker than expected. Test an adjustable pivot around a measured subject level. A simpler alternative is clamp(p + gain × (z − p)), with pivot p. It readily clips both ends. A toe shapes the dark end, and a shoulder tapers bright highlights. Filmic usually refers to such a family of rendering decisions. It is not a single standard equation.

## 08 · Tone mapping and HDR

Picture a room and a sunlit window. A real window may be many times brighter than a white wall. If your screen can only display a fraction of that ratio, you must choose which differences to preserve. **Tone mapping** redistributes that range. Exposure moves levels. A compressive curve gives large values progressively less space.

**Try it.** Raise scene gain by two stops. Compare hard clipping, simple Reinhard, and Luma's white-anchored curve. The synthetic gain creates numbers above one from the same SDR source. Watch the graph. Simple Reinhard leaves room for even brighter values, so an ordinary white at input 1 maps to 0.5.

### Three families

A hard clip maps x to min(1,x). [Reinhard and colleagues](https://web.tecgraf.puc-rio.br/~scuri/inf1378/pub/reinhard.pdf) use a photographic key and a compression function. The key sets the overall rendering brightness. Let δ be a tiny positive value to avoid log(0), N the pixel count, ln the natural logarithm and exp its inverse.

```
geometric mean m = exp(Σ ln(δ + Yᵢ) / N)
scaled x = key × Y / m
simple output = x / (1 + x)
white-point version = x × (1 + x / W²) / (1 + x)
```

For x = 0, 1, 3 and 9 the simple results are 0, 0.5, 0.75 and 0.9. The white-point variant maps positive W to 1. Values above W require an output policy. The lab uses a manual scale to isolate the simple curve. A geometric mean averages in logarithmic space, reducing the influence of extreme highlights compared with an arithmetic mean.

Luma's current curve uses g = 2^EV and z = gY / (1 + (g − 1)Y). At +1 stop and Y = 0.5, z = 2/3. Near zero it behaves like gain g. At Y = 1 it always yields 1. It was designed for normalized SDR input. Reusing it on arbitrary HDR values can even lead to division by zero for negative EV. The input contract matters.

### What HDR means in practice

High dynamic range can describe capture, intermediate scene values or a display format. SDR means standard dynamic range. A floating-point buffer can retain values above reference white. A display still needs a mapping. PQ means Perceptual Quantizer and describes an absolute display luminance relationship. HLG means Hybrid Log-Gamma and uses a relative scene signal with a display-dependent rendering step. See [ITU BT.2100](https://www.itu.int/rec/R-REC-BT.2100/en). BT.2020 primaries cover a wider gamut than 709. Wider color and greater brightness are independent.

An Ultra HDR photo may include an SDR base plus a gain map describing how to reconstruct a brighter rendition. Editing the base can invalidate that relationship. See [Android gain-map editing guidance](https://developer.android.com/media/grow/ultra-hdr/edit). Luma's current PNG path discards this extra information. The HTML canvas demonstrates SDR output. Neither can prove actual HDR display behavior.

## 09 · Local light and edges

A global curve maps equal inputs to equal outputs. A local algorithm can treat a dark coat against a window differently from the same code in a shadowy street. This helps when lifting a whole image washes out bright areas.

**Try it.** Raise compression. Compare a plain spatial average with an edge-aware average near the mountain ridge or a window frame. A bright or dark outline is a halo. A narrow filter can miss broad lighting gradients. Too broad a filter can mix unrelated objects.

### Separate illumination from texture

An approximate model says image light equals illumination × reflectance. Logs turn multiplication into addition. Let ℓ = log₂(max(Y,0.0001)). Estimate a smooth base B. Detail D = ℓ − B. Compress the base about anchor a, then restore detail.

```
Bnew = a + k × (B − a)
ℓnew = Bnew + d × D
Ynew = 2^ℓnew
```

If a = −2, B = −6, D = 0.25, k = 0.5 and d = 1, the new log value is −3.75 instead of −5.75. The patch gains two stops while its detail offset stays 0.25. Setting k and d to 1 is identity. This is a teaching variant of [Durand and Dorsey's bilateral tone mapping](https://people.csail.mit.edu/fredo/PUBLI/Siggraph2002/DurandBilateral.pdf).

### How the filter knows about edges

At center p, give each neighbor q a vote. Distance suppresses far votes. A large brightness disagreement suppresses votes across an edge. Divide by the total weight so a constant patch stays constant. σ means a scale controlling how fast weights fall off.

```
space = exp(−distance(p,q)² / (2 σspace²))
range = exp(−(ℓp − ℓq)² / (2 σrange²))
weight = space × range
Bp = Σ(weight × ℓq) / Σweight
```

The lab samples a sparse grid to keep interaction fast. A guided filter is another approach. Within a window, approximate output as a × guide + b. For self-guidance a = variance / (variance + ε) and b = mean × (1 − a). Average coefficients over overlapping windows. Flat patches get smoothed, strong transitions retain more structure. [He, Sun and Tang](https://pubmed.ncbi.nlm.nih.gov/23599054/) describe an efficient version.

**Another choice.** Histogram equalization maps each value to the fraction of pixels below or equal to it. This can exaggerate noise. CLAHE means contrast-limited adaptive histogram equalization. It clips histogram peaks within tiles, redistributes excess counts and interpolates neighboring mappings. [OpenCV's tutorial](https://docs.opencv.org/3.4.3/d5/daf/tutorial_py_histogram_equalization.html) illustrates the trade-off. Test it separately from base compression.

**In Luma.** Studio 0.3 uses a guided filter on log luminance, detailed in chapter 19. This earlier bilateral experiment illustrates a different approach. For black pixels retain black. For the rest reconstruct color around the new Y. Scale radii with the image dimensions so a preview and export agree. Inspect thin poles against sky for halos and large walls for blotches.

## 10 · White balance and color correction

A white sheet under a warm lamp sends more red light than under open shade. Your eyes partially adapt. **White balance** estimates what should count as neutral under that light. A creative warm grade deliberately leaves or adds warmth.

**Try it.** Warm the scene, then move tint toward green. Watch neutral grays before judging skin. The controls are relative channel gains. They are not calibrated temperature measurements.

### Neutral patch worked example

Suppose a known gray patch measures linear (0.30,0.20,0.10). Choose green as the target 0.20. Divide the target by each measurement to get gains (0.667,1,2). The corrected patch is (0.20,0.20,0.20). Blue noise doubles too. Avoid clipped patches and very dark samples. A global correction cannot neutralize two different light sources independently.

Color temperature in kelvin describes the chromaticity of an ideal heated radiator. Correlated color temperature is the nearest such description for a real illuminant. A low-temperature lamp looks orange, a high-temperature sky bluer. A camera slider specifying a warmer assumed light often compensates with a cooler result. Tint describes an additional green–magenta direction. Negative tint adds green, positive tint adds magenta. This introductory demonstration shows unnormalized gains. Chapters 21–24 add the luminance preservation used in Studio 0.5.

### Beyond channel gains

Gray-world automatic white balance assumes scene averages should be neutral. A forest violates it. A gray card gives a known target. In a chromatic adaptation transform, convert XYZ into approximate cone responses, scale by destination white divided by source white, then transform back. Cones are the eye's color-sensitive receptors. See [von Kries adaptation](https://www.colour-science.org/api/0.3.5/html/colour.adaptation.vonkries.html).

A camera color correction matrix mixes channels. With measured sensor vectors xᵢ and target vectors tᵢ find M minimizing Σ ||Mxᵢ − tᵢ||². This means choosing nine coefficients that make the summed squared color errors small. Use a least-squares solver, controlled illumination, multiple physical chart patches and separate validation captures. Do not fit to clipped samples. A single neutral patch cannot determine nine unknowns.

**In Luma.** The JPEG already has a white balance and camera rendering. Offer restrained residual correction. Keep raw sensor calibration separate. Protect varied skin tones by checking multiple complexions under multiple lights and limiting large hue changes. A fixed orange mask also catches wood and misses skin in colored light.

## 11 · Hue, saturation and gamut

Hue describes the color family. Lightness describes how light a surface appears. Chroma describes distance from neutral at a given lightness. Saturation describes colorfulness relative to brightness. Software sliders implement several approximations.

**Try it.** Boost saturation and exposure. Switch between channel clipping and the shared limit. Watch strong reds and bright yellow. A clipped channel stops moving while the other two continue, changing the color direction.

### The actual Luma reconstruction

Given linear color C, its luminance Y and the mapped luminance z, define a neutral point (z,z,z). The color direction for each channel is v = C − Y. Its weighted sum is zero. Move along that direction with scale s.

```
s = saturation × z / Y                for Y > 0
for each component v of C − Y
    if v > 0, limit s to (1 − z) / v
    if v < 0, limit s to z / (−v)
output = z + s × (C − Y)
```

Why these limits? We need 0 ≤ z + s v ≤ 1. Solve for the largest legal s in each channel and take the smallest. For z = 0.8 and a positive red offset of 0.4, the red limit is 0.5. Saturation zero produces neutral gray. Keeping one scale preserves the direction in linear RGB and the target Y before rounding. Perceived hue can still shift.

**Perceptual color.** CIELAB and Oklab aim to make numerical distances correspond better to visual differences. Oklab uses L for lightness and two opponent-color coordinates a and b. In polar form, chroma = √(a² + b²) and hue angle = atan2(b,a). A gray has no meaningful hue. A perceptual gamut mapper can reduce chroma at fixed lightness and hue until converted RGB fits. [CSS Color 4](https://www.w3.org/TR/css-color-4/#ok-lab) supplies conversion details.

**In Luma.** Chapter 23 covers the implemented vibrance curve. Vibrance is a selective saturation idea. One possible rule gives less gain as existing chroma approaches its maximum. Validate against neutrals, flowers and skin. Keep artistic profiles separate from camera corrections. A style change and a calibration change have different success criteria.

## 12 · Noise and denoising

Light arrives in countable packets called photons. Even steady light produces fluctuations. If the expected count is N, shot noise has standard deviation about √N in an ideal counting model. At 100 counts the typical fluctuation is 10%. At 10,000 it is 1%. Read noise adds electronics-related uncertainty.

**Try it.** Add repeatable noise. Compare an ordinary Gaussian blur with bilateral smoothing. The left pane here shows the noisy input. Look at smooth sky and fine lines separately. If the filter cannot tell texture from noise it removes both.

### Measuring and reducing noise

A simple linear sensor model is variance = a × signal + b. Variance is the average squared deviation. The first term models shot noise and the second a noise floor. Estimate them from repeated flat-field captures at different brightness levels. JPEG sharpening, gamma and compression break the simple model. The lab injects synthetic monochrome noise in encoded values, keeping the pattern fixed while controls move.

A Gaussian blur gives nearby pixels more weight. In one dimension a simple approximation uses weights [1,2,1]/4. The row [10,90,10] becomes 50 at the center. If 90 was a speck, helpful. If it was a star, harmful. A convolution slides a fixed weighted pattern across the image. A bilateral filter changes its weights with the observed data. A median filter replaces a sample by the middle sorted value, useful for isolated specks.

[Non-local means](https://www.ipol.im/pub/art/2011/bcm_nlm/) compares little patches to find similar structures farther away. Patch differences control averaging weights. It can retain repeating detail but consumes more time and may copy textures. Chroma noise appears as colored speckles. Luminance noise appears as brightness variation. Treat them separately when possible.

**In Luma.** See chapter 25 for the implemented filter. Use a clean reference and a fixed random seed to measure error. On real samples compare flat walls and hair at full resolution. Excessive denoising produces waxy skin. Under-denoising makes shadow lift reveal grain. Denoise before sharpening and keep an identity bypass.

## 13 · Sharpness and detail

Resolution is how finely we sample. Sharpness is how distinct transitions appear. A blurred edge can look sharper after increasing its contrast, even though missing letters remain unreadable.

**Try it.** Increase the amount and then radius. Inspect the dark ridge against the bright sky. A thin bright rim and a dark echo are sharpening overshoot. Raise threshold to avoid amplifying small fluctuations.

### Unsharp masking

Make a soft copy B. Subtract it from the original I to find a high-frequency residual D. High frequency means changes over short distances. Add some residual back. The historical name comes from using an unsharp copy as the mask. See the [Cambridge in Colour tutorial](https://cdn.cambridgeincolour.com/tutorials/unsharp-mask.htm).

```
B = blur(I, radius)
D = I − B
output = I + amount × sign(D) × max(|D| − threshold, 0)
```

For I = 0.60, B = 0.50, threshold = 0.02 and amount = 0.5, output is 0.64. The subtraction of the threshold makes the transition gentle. A hard threshold would keep the entire residual once it passes the cutoff. Small radii emphasize fine texture. Larger radii affect broader local contrast, often called clarity. The lab uses a separable box average, horizontal then vertical, to make the scale easy to inspect.

**Sampling.** Fine stripes near or beyond half the sample rate can masquerade as coarser patterns, called aliasing. Moiré is a visible interference pattern. Low-pass filtering before reducing dimensions suppresses these artifacts. JPEG compression can leave blocks and ringing. Sharpening can amplify them. Deconvolution estimates a sharper source given a blur model and needs regularization to avoid exploding noise.

**In Luma.** See chapters 26–28 for the implemented multiscale approach. Sharpen luminance after noise control and final resizing. Limit overshoot near contrast boundaries. Inspect a slanted edge, eyelashes, text and woven fabric. The current Studio preview is downscaled before processing. Its zoom enlarges that preview. Validate exported pixels separately.

## 14 · RAW, bursts and computational photography

RAW stores measurements closer to the sensor. DNG is a container often used for such data. Many sensors use a color filter mosaic. In a common Bayer block there are two green samples, one red and one blue. Demosaicing estimates missing channel values using neighbors. Other layouts exist. The ISP, or image signal processor, turns measurements into a rendered image.

A first raw path reads metadata, subtracts the black offset, normalizes by the usable white level, corrects lens shading, handles defects, applies appropriate gains, demosaics and converts sensor colors into a working space. Example with black 64, white 4095 and sample 1088 gives (1088 − 64) / (4095 − 64) ≈ 0.254. Real systems may vary these operations by channel and stage. Repeating them on a JPEG can severely distort it.

**Try it.** Average 1, 4 and 16 synthetic noisy observations. The expected random noise magnitude falls to 1, 1/2 and 1/4. Enable movement and inspect double edges. The scene is shifted without alignment to illustrate a failure.

### Why merging works

For N independent equal-variance observations of the same signal, variance of their average is σ²/N. Standard deviation is σ/√N. Four frames gain a factor of two in signal-to-noise ratio. Correlated artifacts remain. [Google's burst photography paper](https://research.google/pubs/burst-photography-for-high-dynamic-range-and-low-light-imaging-on-mobile-cameras/) describes alignment and merging of raw frames. A burst is a valid still-photo technique.

Bracketed HDR instead uses multiple exposures. For aligned linear samples xᵢ and exposure times tᵢ at fixed gain and aperture, estimate light as Σ(wᵢ × xᵢ/tᵢ) / Σwᵢ. Downweight saturated, noisy or misaligned samples. If all weights vanish, use a trusted reference or flag missing data. An exposure of 1/100 second reading 0.4 and one of 1/50 reading 0.8 both imply 40 relative units per second. A clipped reading of 1.0 at 1/25 would underestimate it.

**In Luma.** Keep separate entry paths for rendered files, raw captures and aligned groups. Before a real merger, test static scenes, leaves and moving hands. Ghosting happens where the samples describe different objects. If every source clipped the same region, reconstruction is uncertain. Generating plausible texture is a different task from recovering measured detail.

## 15 · Rebuild Luma and judge the result

**Try it.** Click Soft, then change one control. Click Reset to compare with identity. Use a local photo to test whether the settings transfer. This chapter mirrors the four original controls with adaptive stages disabled. Chapter 20 combines all eight controls. Its profile download uses v1 order. Web and Mac decoders, preview sizes and color management can differ. For numerical comparisons use identical input bytes.

### Trace one pixel by hand

Start with (128,128,128). Decode to Y ≈ 0.216. The Soft settings are EV 0.10, lift 0.38, contrast 0.12, saturation 1.04. Gain is about 1.0718. The shoulder gives z ≈ 0.228. Shadow lift adds about 0.020. Contrast removes about 0.011. The resulting gray is around 0.237, or code 134. Saturation has no effect on neutral gray.

```
inspect and validate buffer dimensions and profile
if neutral, return original bytes
for each opaque pixel
    C = decode_sRGB(pixel)
    Y = dot(C, [0.2126, 0.7152, 0.0722])
    if Y == 0, keep black
    g = 2^EV
    z = g × Y / (1 + (g − 1) × Y)
    z = z + lift × z × (1 − z) / (1 + 10 × z)
    z = clamp(z + contrast × z × (1 − z) × (2 × z − 1))
    reconstruct with shared chroma limit from chapter 11
    encode once, leave alpha and row padding alone
```

The dot product multiplies each pair and adds the results. The lift term is zero at black and white. Its denominator reduces the effect at higher light levels. It cannot distinguish a dark eye from a noisy shadow. This is why a single preset can help one image and harm another.

### Implementation sequence for the next experiments

1. Studio 0.3 now has analyze(frame) with a 256-bin histogram, percentiles and a clipping fraction. Preserve the existing neutral bypass. Compare an all-black image, a grayscale ramp and a single bright pixel.
2. The current exposure suggestion lives in analyze. A future refinement could separate analysis from policy. Let suggest(stats, intent) return a bounded exposure suggestion and confidence. Keep manual override. Compare to unedited and Soft before adopting it.
3. Introduce float intermediate tiles. For a radius r filter, read an extra r pixels around each output tile. Choose a consistent boundary rule like reflection. Check that tiled output matches whole-image output. A 12 MP four-channel float32 frame uses 192 MB in decimal units. Avoid keeping many full copies.
4. Studio 0.6 adds an output-detail pass. A possible future design moves noise control earlier. Suggested rendered pipeline is profile conversion → linear decoding where required → residual white balance → noise control → global and local tone → color and gamut management → resize → output sharpening → encoding. Recheck gamut after sharpening. Preserve existing v1 behavior and version any changed semantics.
5. Keep device calibration, artistic look and scene estimates separate. Log the effective parameters beside an export. Benchmark small previews and large originals separately. Treat learned models as candidates when a measured failure justifies them.

### A repeatable photo study

Start with two different examples each of backlit portraits, sky through branches, warm interiors, night signs, skin in shade and already excellent daylight photos. Tune on one from each pair. Reserve the other for a blind comparison. Keep originals, lens information, lighting notes and any RAW companions. View matched SDR exports at constant display brightness. Alternate left and right positions. Ask which preserves the intent, what got worse and whether the difference is worth it. Include a tie option.

Measure the fraction of pixels at channel limits, flat-patch noise and edge overshoot. Count clipping in the source separately. For synthetic denoising with a known reference, MSE = average of squared sample errors and PSNR = 10 log₁₀(1/MSE) for normalized data. Zero error means infinite PSNR. [Structural similarity or SSIM](https://ece.uwaterloo.ca/~z70wang/research/ssim/) compares local luminance, contrast and structure. Both assume a meaningful reference and registration. Neither determines which creative grade is more attractive. For charts use a color-difference measure such as ΔE in a specified space under known conditions. Different cameras' preferred renderings are not ground truth.

**Ready to implement?** Explain why half-light is code 188, why a range mistake raises black, why lift exposes noise, why a bilateral filter can protect an edge and why a clipped channel cannot be reconstructed uniquely. Each answer gives you a test to write.

## 16 · Field guide to the architecture

**Try it.** Break the simulated decoder by changing its range and matrix. Restore both, then remove color resolution. These are three independent failure modes. Use this chapter as a quick lookup while reading the original architecture document.

### Color vocabulary

- **RGB / R′G′B′** — color channels. A prime explicitly marks a nonlinear signal. Unmarked RGB alone is ambiguous.
- **sRGB / linear 709** — common photo encoding and the shared linear primary basis explained in chapters 3–4.
- **Y / Y′ / YUV** — luminance, encoded luma, and an informal family label for luma plus color differences. See chapter 5.
- **OETF / EOTF** — functions from scene light to signal and signal to display light. A complete camera-to-display system can include intentional contrast changes. Its two ends need not be exact inverses.
- **Range / bit depth / gamut** — legal numeric interval, number of steps, and set of attainable colors. These answer different questions.
- **LUT / ICC / EXIF** — a table of outputs, a color-management profile, and image metadata such as exposure or orientation. A Luma .look file holds creative parameters.
- **RAW / ISP / HDR / SDR** — sensor-oriented data, camera processing hardware or pipeline, high dynamic range and standard dynamic range. A JPEG may be a fully rendered result of a multi-exposure capture.

### Software vocabulary

- **API / SDK / NDK / JNI** — an interface callable by software, a development toolkit, Android's native toolkit, and the bridge connecting Java or Kotlin to C++.
- **CPU / GPU / SIMD** — general processor, parallel graphics processor, and one instruction operating on several values. A shader is a program run on the GPU. OpenGL ES and Vulkan are ways to command it.
- **Texture / RGBA16F / buffer** — a grid available to graphics operations, four half-precision floating-point channels with 16 bits each, and a block of storage. Four 16-bit channels need eight bytes per pixel.
- **Backend / adapter / zero copy** — an implementation of the computation, a translator between interfaces, and sharing storage without an extra memory copy. A fence signals when asynchronous work is complete.
- **Calibration / preset / policy** — measured correction, chosen appearance and rules deciding which settings to apply.
- **Frame descriptor / lease** — data describing pixels and a way to keep their memory alive during use. One photograph can be treated as one frame.

### Capture and video vocabulary for later

- **AE / AWB / AF** — automatic exposure, white balance and focus. A camera session connects capture settings to outputs. Camera2 is Android's lower-level camera interface. OEM means device manufacturer.
- **OIS / EIS** — optical stabilization moves hardware. Electronic stabilization changes image alignment and often crops the edges. Rolling shutter means sensor rows are sampled at different times.
- **FPS / latency / throughput / p95** — frames per second, delay for one result, results per second and a value that about 95% of observations do not exceed. At 30 fps new frames arrive every 33.3 ms.
- **Codec / bitrate / container** — a method of encoding and decoding media, bits per second and a file structure holding streams. MediaCodec is an Android codec interface. Presentation timestamps indicate when to show samples.
- **Temporal / spatial** — using information across time versus across positions in an image. A temporal algorithm can introduce flicker or trails. Those concerns can wait while we develop still-image tests.

**Where to go next.** Read chapters 3, 4, 7 and 11 beside core/engine.cpp. Repeat chapter 15 with a neutral gray and a saturated color. Continue to chapters 17–20 for the actual Studio 0.3 implementation.

## 17 · How Auto exposure reads a photo

**Try it.** Choose Dark card. Then choose Bright window. Most pixels stay exactly the same shade of gray. Only a small strip becomes white. Watch the suggested EV fall and the gray area darken slightly. This is a global decision. The window influences the entire photograph.

![Auto exposure ceiling falls as the brightest regions approach white](guide-assets/headroom.svg)

Imagine making the same photograph twice, once with the curtains closed and once with the sky visible. The median tells us about the middle of the distribution. P99 warns us about the bright end. The engine uses these two clues to decide how far it is willing to brighten the photo. It has no knowledge of which object is a face, snow or a lamp.

### From millions of measurements to two numbers

Read [analyze in engine.cpp](core/engine.cpp). Decode each sRGB channel to linear light and combine them into Y using the weights in chapter 4. Studio then counts pixels in 256 bins. The horizontal axis is the sRGB code of a gray with that luminance. This gives finer spacing in dark regions. The implementation rounds Y to one of 65,536 levels before looking up its gray code.

```
bin = round(255 × encode(round(65535 × clamp(Y)) / 65535))
histogram[bin] += 1
P(f) = decode(first bin whose cumulative count ≥ f × pixelCount, divided by 255)
M = P(0.50)       Q = P(0.99)
```

Cumulative means keep adding counts from left to right. With 100 pixels, 98 at gray code 64 and two at white, pixel 50 falls in bin 64 and pixel 99 in bin 255. M ≈ 0.05127 and Q = 1. With only one white pixel, pixel 99 is still gray. This abrupt switch is one limitation of using a percentile. Even-sized sets use the first bin reaching halfway, with no averaging of the two middle values.

Studio's two plots use square-root heights normalized to each peak. Compare locations and shapes. Matching bar heights across panels need not mean matching pixel counts. **Clip** counts pixels with at least one byte at 255. Pure red counts even though its Y is only 0.2126. Clip is a diagnostic. It does not enter the exposure formula.

### How the suggestion becomes a gain

Here clamp(x, low, high) means stop at either bound. A clamp without bounds means 0 through 1. Headroom h is a control value that estimates space to brighten.

```
h = clamp((0.99 − Q) / 0.25)
maximum boost = 0.45 + 0.80 × h
if 0.002 < M < 0.98
    suggested EV = clamp(log₂(0.18 / M), −0.75, maximum boost)
otherwise suggested EV = 0
auto EV = Auto strength × suggested EV
global gain = 2^(manual EV + auto EV)
```

For the dark card, the raw request is about +1.81 stops. Q is below 0.74, so the cap is +1.25. At the preset strength of 0.60 that becomes +0.75 EV. Add the bright strip and Q reaches 1. The cap becomes +0.45, yielding +0.27 EV. Even at zero headroom, the policy allows some lift. For a bright median of 0.50 the request is about −1.47, capped at −0.75 before strength. The extreme-median guard disables only Auto.

**Why 18%?** It is a practical photographic anchor for this heuristic. The camera has already rendered the scene, and a median need not be a gray card. Nor does the shoulder force the result to equal 18%. Use a smaller strength for deliberately dark scenes. These bounds are engineering choices that still need validation on paired photos.

## 18 · What Highlights actually changes

**Try it.** Choose Gray ramp. Compare strength zero, the preset 0.35 and maximum 1. Watch the near-white steps and click the white endpoint. The plot shows linear light before and after this stage. A straight diagonal is identity.

![Original and compressed highlight swatches with an unchanged white endpoint](guide-assets/highlights.svg)

Start with z, the brightness after the exposure shoulder. Let H be the Highlights slider. The code calculates a deduction and subtracts it.

```
deduction = 1.4 × H × z³ × (1 − z)
output = z − deduction
```

The cube suppresses the effect in shadows. The last factor shrinks it again as z approaches 1. That leaves pure black and white fixed. At z = 0.1 and H = 1, the change is only 0.00126. At z = 0.75, it is about 0.14766. The largest deduction happens three quarters of the way through linear light, roughly sRGB code 225.

### Does darkening highlights increase contrast?

It depends on which two tones you compare. At full strength, 0.80 and 0.90 become 0.65664 and 0.79794. The gap grows from 0.10 to 0.14130. In contrast, 0.50 and 0.75 become 0.41250 and 0.60234. Their gap shrinks from 0.25 to about 0.19. We redistributed contrast.

To see why, the slope of the output curve is 1 − 1.4 H z²(3 − 4z). Below 0.75 the curve generally flattens. Above 0.75 it gets steeper. Its smallest possible slope is 0.65 at z = 0.5 and H = 1. The curve stays increasing, so neighboring brightness levels keep their order before rounding. An 8-bit export can still merge close values.

**What to inspect.** Look for texture in pale fabric and clouds, and watch for a dull face or gray-looking whites. Two pixels already equal to white remain identical. No algorithm here can infer their original texture. The lab isolates Highlights with no exposure or local shift. In the full pipeline the preceding stages decide which pixels enter this part of the curve.

## 19 · Inside the guided lighting filter

**Try it.** Choose Twin patches. The centers have identical RGB codes. Change Radius from 1% to 15% and click each center. Switch the result menu to Guided base and then Local EV. Amber shows a positive local adjustment, blue a negative one, black zero. The output readout always refers to the rendered photo. These diagnostic views exist in the workbook.

![Twin patch center codes at three radii](guide-assets/twins.svg)

**Check your prediction.** Each center in the lab is a 27 × 27 square at code 110, surrounded by code 65 or 175 on a 396 × 280 canvas. With Local light at 1.00 and Radius at 1%, both output centers read 113. At 5% they read 124 and 103. At 15% they read 132 and 97. The drawing enlarges the centers and keeps the surrounds fixed to isolate these measured values. In the interactive image the surrounds also change.

![Guided filter weighting across progressively higher local variances](guide-assets/guidance.svg)

The problem is deciding which pixels belong together. A plain average around a roof mixes dark tiles with bright sky. The guided filter uses local variation to decide how much to trust the center pixel. In a flat region it leans toward the neighborhood average. Near a strong edge it follows more of the source. The method builds on [guided image filtering](https://pubmed.ncbi.nlm.nih.gov/23599054/). The grid and constants below come from [Luma's GuidedBase](core/guided.h).

### Step 1 · Describe light in stops

Compute v = log₂(max(Y, 0.001)). Thus Y = 0.25 becomes −2 and 0.125 becomes −3. Both are one doubling apart. The floor prevents log₂(0) and limits the influence of very dark samples. Black still participates in estimating the neighborhood. An exactly black output pixel bypasses grading.

### Step 2 · Shrink the statistics

The engine builds a grid whose long edge is at most 320 cells. The short edge is rounded in proportion, with at least one cell. Each cell covers a rectangular group of source pixels. Store the average v and the average v² separately. For samples −4 and −2, these are −3 and 10. Squaring the average instead gives 9 and loses the evidence of variation inside that cell.

Radius r = max(1, round(radiusPercent × longerGridEdge / 100)). A 1440 × 960 image gives a 320 × 213 grid. At 5% the radius is 16 cells, so the interior window is 33 × 33. One pass averages horizontally and another vertically. Edge windows shrink to the available cells. Each cell has one vote even if source pixel counts differ slightly. The code slides a running sum, adding the incoming cell and subtracting the outgoing one.

### Step 3 · Decide how much of an edge to retain

Average the two cell statistics over each window. Call those means μ and m₂. The variance measures spread in squared stops.

```
variance = max(0, m₂ − μ²)
a = variance / (variance + 1)
b = (1 − a) × μ
window estimate = a × v + b
```

That 1 is regularization in squared stops. At zero variance the estimate is the mean. At variance 1 the pixel and the mean have equal weight. At variance 9 the pixel gets 90%. For μ = −3, variance 1 and v = −2, we get a = 0.5, b = −1.5 and an estimate of −2.5. This is one window's estimate.

Average a and b over another window of the same radius so adjacent windows blend together. At each source pixel, interpolate those coefficients from the four surrounding grid cells. This is bilinear interpolation, a weighted blend in the horizontal and vertical directions. Use the original pixel's v to compute B = averaged a × v + averaged b. This second averaging pass means a pixel's neighborhood can extend beyond one radius.

### Step 4 · Convert the base into a local adjustment

```
requested shift = 0.5 × (log₂(0.18) − B)
bounded shift = clamp(requested shift, −0.85, +1.35)
shadow weight = Y / (Y + 0.008)
local EV = Local light strength × bounded shift × shadow weight
```

A base below the anchor receives a boost. A brighter base receives a reduction. Suppose B = −5, Y = 0.032 and strength = 0.45. The requested shift is about +1.263 stops and the weight is 0.8, so the applied adjustment is +0.455 EV. At Y = 0.008 the weight is half. This reduces the risk of lifting noise. It does not remove noise.

**Why Radius sometimes seems idle.** A uniform card has the same statistics in every window. A hard edge with large variance makes the guide follow the source closely. Nearby slider values can also round to the same grid radius. Use a soft shadow crossing a textured surface and inspect the Local EV map. Check for bright rims, dark outlines and loss of natural shading.

## 20 · Trace the Adaptive preset

**Try it.** Start with Dark card and click the center. Choose the individual stages, then Adaptive. Try the same sequence on an actual photo. Leave one pixel selected while changing the sliders. The trace below the image follows that pixel. Save v2 exports settings for Studio.

![Gray code 64 progressing through the Adaptive preset](guide-assets/trace.svg)

### One pixel, all stages

Use a uniform gray card with RGB (64,64,64). Its linear Y is approximately 0.051269. On a flat field the guide returns log₂(Y) at every point. The default [Adaptive profile](Adaptive.look) has manual EV 0, lift 0, contrast 0, saturation 1, Auto 0.60, Highlights 0.35, Local 0.45 and Radius 5%.

1. Auto supplies +0.750 EV by the calculation in chapter 17. Local supplies about +0.353 EV using chapter 19. Both read the original image. Local does not analyze an already brightened picture.
2. Combine the gains. The C++ code computes g = 2^(manual EV + auto EV) × 2^(local EV). Here g ≈ 2.1475. Applying a gain twice with two separate shoulder passes would complicate the trace. Studio combines the gains first.
3. Apply the shoulder once. z = gY / (1 + (g − 1)Y) ≈ 0.103982. A straight multiplication would give about 0.1101. The denominator keeps white anchored.
4. Highlights subtracts 1.4 × 0.35 × z³ × (1 − z), leaving about 0.103489. Lift and contrast are zero. A neutral has no color offset to amplify.
5. Use the shared chroma limit from chapter 11, round each channel to the 65,536-entry encoding table and write sRGB bytes. The output is **(91,91,91)**. Decoding the rounded code gives Y ≈ 0.105. That explains why the pixel inspector can show a slightly different number from the intermediate Highlights value. Exported values are rounded, so very small slider changes can leave the code unchanged.

### What the profile remembers

```
v2 0 0 0 1 0.6 0.35 0.45 5
   EV lift contrast saturation auto highlights local radiusPercent
```

Only the first line belongs in a file. The second shows field order. Studio retains an unchecked slider's value while editing but saves its effective strength as zero. It may save v1 if all adaptive strengths are zero and radius is 5. The workbook always writes v2 in this lesson. Auto EV and the local map are recalculated for each photo. Neither is frozen into the file.

### From lesson to Studio

The workbook uses a small browser preview. Studio reads a preview up to 1600 pixels on the long edge and reprocesses the source up to 8192 pixels on export. Resizing, color handling and histogram rounding can change the suggestion or local map. Compare identical decoded input bytes when testing the math. The strongest test for an artistic preset is a different photograph.

**A practical sequence.** Start with Reset in Studio. Enable Auto and check intent. Enable Local light and vary Radius while watching edges. Bring in Highlights to separate pale tones. Finally adjust manual EV, lift, contrast and saturation. Use the checkboxes to compare with and without each stage. Inspect skin, shadow noise and clipped channels alongside the histogram. The controls can also work against each other, especially when a positive exposure is followed by strong highlight darkening.

## 21 · White balance from a gray card

**Try it.** Choose Warm card. Its RGB codes are (150, 140, 130). Click Auto only. All three channels become 142. Now choose Swatches and click the first gray patch, then Set gray. Try the same operation on a colored patch. The correction changes the whole image. Which patch you trust matters more than how precise the calculation is.

A gray card is useful because it supplies missing information. The camera sees red, green and blue, but a warm measurement could come from orange light on gray paint or neutral light on orange paint. Auto WB makes a guess. Set gray lets you supply the answer for one area. Both operate on a rendered SDR photo whose camera has already chosen a white balance.

### How Luma chooses samples

The [engine](core/engine.cpp) decodes sRGB to linear light. For each pixel, call its weakest channel lo and strongest channel hi. Skip samples with lo below 0.01 or hi above 0.92. This rejects very dark channels and near-clipped channels. Auto WB also requires lo ≥ 0.5 × hi. For example, (0.30, 0.26, 0.22) passes. A vivid red (0.80, 0.10, 0.05) fails. The units here are linear light.

Auto WB scans the input. If fewer than 1% of pixels qualify, its suggestion is zero. Otherwise it takes channel averages over accepted pixels, a restricted version of the gray-world assumption from chapter 10. Strongly colored light can fail this test. A pale green wall can pass and bias the result. The support count in the lab is the number of samples used after this check. It is not a confidence score.

Set gray samples a 5 × 5 square around the clicked original preview coordinate, cropping it at image edges. It skips the same dark and bright extremes but trusts your choice of color. If nothing qualifies it keeps the previous settings. Otherwise it switches off Auto WB and writes a fixed Temperature and Tint. Avoid boundaries, reflections and colored paper. Studio users should pin the patch first, then press Set gray in Color.

### Solve the two unknowns

Call the accepted linear averages R, G and B. For a single patch, the aim is to make all three corrected values equal. The engine uses the following gains, with T representing temperature adjustment and I representing tint.

```
R × 2^T = G × 2^(−I) = B × 2^(−T)
2^(2T) = B / R
T = 0.5 × log₂(B / R)
R × 2^T = √(R × B)
I = log₂(G / √(R × B))
```

The second line comes from dividing the red–blue equality by R and multiplying both sides by 2^T. Taking log₂ changes the exponent into an ordinary number. The common red and blue level is their geometric mean. Green then needs to land at that same level. Sums give identical ratios to averages because all channels have the same sample count.

For the warm card, decoded RGB is approximately (0.30499, 0.26225, 0.22323). This yields T ≈ −0.22512 and I ≈ +0.00731. Red initially dominates, so a negative temperature adjustment is sensible. The luminance-preserving step in chapter 22 brings all three channels to about 0.26852, encoded as 142.

**Limits.** The automatic estimate clamps each axis to ±0.35. The picker clamps to ±1. A clamped estimate may leave a visible cast. The slider values are rounded for display. A single global correction cannot independently balance a subject under a lamp and a background lit by daylight.

## 22 · Temperature and tint without brightness drift

**Try it.** Choose Swatches and click the first gray block. Alternate Warm, Cool, Green and Magenta. Watch the gain numbers and the Y readout. Then try a colored patch. The same three gains affect each pixel differently because its original mixture differs.

![Five simulations of the same gray under temperature and tint adjustments](guide-assets/wb-direction.svg)

Temperature and tint are two directions for adjusting white balance. In Studio, Temperature moves between blue and warm amber. Tint moves between green and magenta. They are relative channel adjustments in stops. A JPEG usually cannot tell us how much camera processing has already been applied. A claim that a slider position corresponds to a precise light-source temperature in kelvin would require additional calibration.

### Combine automatic and creative adjustments

Let A be Auto WB strength, from 0 to 1. Let Tₐ and Iₐ be the bounded estimates from chapter 21. The manual controls range from −1 to +1 each.

```
T = manual temperature + A × Tₐ
I = manual tint + A × Iₐ
gains = (2^T, 2^(−I), 2^(−T))
D = (R × gainR, G × gainG, B × gainB)
```

For T = +0.5, I = 0, the gains are (1.4142, 1, 0.7071). Red doubles relative to blue. Positive tint reduces green relative to red and blue, producing magenta on neutral objects. The two axes add in stops. Manual settings can push the combined value past the automatic cap. Auto WB at half strength takes the square root of the automatic gain because 2^(0.5 × x) = √(2^x).

### Preserve the light measurement

Unequal multipliers change luminance. The automatic exposure and guided lighting algorithms already have a brightness target, so Luma rescales all three adjusted channels by the same factor.

```
Y(C) = 0.2126 R + 0.7152 G + 0.0722 B
k = Y(original) / Y(D)
balanced color C* = k × D
Y(C*) = k × Y(D) = Y(original)
```

For neutral code 140 with T = +0.5, the red and blue gains change the weighted sum by a factor of about 1.067. Dividing by this factor gives the warm swatch (159, 136, 116) after encoding. Positive tint +0.5 alone produces (156, 133, 156). Pure black bypasses the division. The engine keeps intermediate values in floating point and limits the final color together with saturation.

**Check the result.** Y is preserved mathematically before the lighting curve. Final 8-bit rounding can shift it a little. Constant Y also does not guarantee identical perceived brightness. In Studio the Guided base and Local EV maps remain based on the original Y. Switch back to Result to see color changes. Inspect the RGB gains in the Color panel. They precede the common per-pixel normalization.

## 23 · Vibrance and saturation

**Try it.** Select Swatches. Switch between Vibrance +1 and Saturation ×2. The second patch is muted terracotta. The fourth is a much stronger red. Click each and compare the vibrance multiplier. A saturated primary on the fifth patch provides a useful control.

![Original, vibrance and saturation compared across six swatches](guide-assets/vibrance.svg)

Saturation scales every color's distance from gray by the same requested amount. Vibrance gives muted colors a larger share of the adjustment. The name does not imply one universal formula. Studio uses the following deliberately simple rule, so you can reason about its behavior without a trained model.

### A measure of how muted a color is

Work on the white-balanced linear RGB triplet C*. The ratio of weakest to strongest channel equals 1 for a gray, and 0 when one channel is zero. Multiplying all three channels by the same positive number leaves this ratio unchanged.

```
m = min(C*) / max(C*)
relative chroma shown in Studio = 1 − m
vibrance multiplier F = 1 + V × m²
requested color multiplier = saturation × F
```

V ranges from −1 to +1. The square fades the adjustment as the channels diverge. This relative chroma is an engineering proxy, distinct from perceptual chroma in Oklab. Black has no meaningful ratio and bypasses the operation.

- **Muted RGB (155, 135, 130).** Decode first. The ratio is about 0.681. With V = +1, F ≈ 1.464. With V = −1, F ≈ 0.536.
- **Vivid RGB (230, 90, 70).** The ratio falls to about 0.077. With V = +1, F ≈ 1.006.
- **Exact gray.** The factor can reach 2. Its distance from gray is already zero, so the result remains gray unless white balance introduces a cast.
- **Pure red.** The minimum is zero, so vibrance alone leaves it alone. Negative vibrance does not create a monochrome picture. Use Saturation zero for that.

### Bring the color back into the image

Let z be the target linear luminance from the lighting pipeline. Start at the gray point (z,z,z). Move along the direction C* − Y, where Y is the original linear luminance.

```
s = saturation × F × z / Y
candidate channel = z + s × (balanced channel − Y)
```

Chapter 11 derives the shared cap on s that keeps all three outputs in 0–1. This cap can reduce a requested boost. The inspector displays F before that cap. A big multiplier can have a tiny visible effect near white, where there is little room for extra color.

**Where it can fail.** Lightly colored skin, noise in shadows and subtle casts may all be amplified. There is no face detection or skin mask here. Compare a portrait and a painted wall in addition to colorful scenery. Judge whether the extra color belongs there.

## 24 · Color and lighting together

**Try it.** Open a photo and choose Color study. Use Reset color to compare at the same lighting settings. Click a neutral surface and press Set gray. Adjust Temperature and Tint, then compare Vibrance with Saturation. Save v3 downloads a profile you can load in Studio 0.5. Reset at the top of this lesson restores the initial lighting preset and neutral color.

### Two calculations that meet at the output

The engine decodes the original sRGB pixels once per processing pass. Exposure analysis and the guided filter read original luminance. Auto WB estimates gains independently from eligible original colors. The tone calculation produces z. The color calculation produces a direction away from gray. The final step combines them and applies the gamut limit from chapter 11.

```
Original RGB → linear Y → Auto exposure + Local EV → shoulder
             → Highlights → Lift → Contrast → target z

Original RGB → linear color → white balance → preserve Y
             → relative chroma → vibrance multiplier

target z + bounded color offset → encode sRGB → PNG
```

This design lets us compare colors while keeping lighting decisions fixed. The global Auto WB estimate may vary after resizing or cropping. A picked patch stores fixed adjustments, so the picker is a useful way to hold the same correction across several shots under the same light. The workbook analyzes a smaller browser preview. Numeric parity depends on identical decoded pixels, crop and resolution.

### Read a Studio profile

```
v3 0 0 0 1 0.6 0.35 0.45 5 0.35 0 0 0.4
```

The first four numbers are manual EV, lift, contrast and saturation. Next come automatic exposure, highlights, local strength and radius as a percentage. The last four are Auto WB strength, temperature, tint and vibrance. [Color-study.look](Color-study.look) uses this example. It adds a 35% automatic correction and +0.40 vibrance to Adaptive. Treat it as an experiment, with no device-specific calibration.

Studio reads v1, v2 and v3. It writes the earliest format that preserves the current settings. The chapter 24 workbook always writes v3. Versions before Studio 0.5 cannot read v3. In Studio, Light and Color switch which controls are visible. Reset color also restores saturation to 1. Reset clears the entire grade.

**Field test.** Shoot the same gray object in shade and under a warm indoor lamp. Keep lighting adjustments at zero for the first comparison. Record the three original RGB values, the suggested gains and the corrected triplet. Then compare Auto WB, a selected patch and an intentional warm grade on a face. A neutral reference tells you whether the arithmetic works. Your preference tells you whether the photo should actually look neutral.

## 25 · Noise reduction that respects edges

**Try it.** Choose Noisy edge. Switch between Full and Off. Inspect the sky-like fluctuations on either side of the vertical edge. Click a different row. The gray line plots original brightness across that row, mint shows the result, and yellow marks the selected column. The vertical scale fits both traces, so compare their heights within the same plot.

![One row of noisy gray pixels before and after full denoising](guide-assets/noise-row.svg)

The graph comes from the C++ engine on row 140 of the built-in pattern. The jagged line becomes smoother but does not flatten completely. A camera cannot label a small change as a freckle, weave or noise just from its size. Our first model uses two clues. Nearby pixels are more likely to be related, and neighbors that look like the center are safer to average.

### Which samples get a vote?

Studio 0.6 adds a finishing pass in [core/detail.h](core/detail.h). It sees the already graded sRGB bytes, after the color and lighting operations. The thresholds below are in 8-bit code values. Chapter 12 explores Gaussian and bilateral filters. This implementation uses a compact weighting rule with an explicit cutoff. It is designed for small residual noise in rendered photos.

For each center p, consider the valid part of a 3 × 3 square. Give the center spatial weight 4, the four side neighbors 2 and the diagonals 1. The maximum difference across the three color channels determines how much each neighbor q is allowed to contribute.

```
spatial weights      1  2  1
                     2  4  2
                     1  2  1

d = max(|Rq − Rp|, |Gq − Gp|, |Bq − Bp|)
weight = spatial × max(0, 32 − d)²
mean = Σ(weight × neighbor channel) / Σweight
clean = round(center + N × (mean − center))
```

N is Noise reduction, from 0 to 1. Use the same weights for all three channels, and compute each channel mean separately. A red–green boundary can have almost constant brightness. Looking at all three differences helps protect it. A side neighbor differing by 4 gets weight 2 × 28² = 1568. At 24 it gets 128. At 32 it drops to zero. The center always contributes 4096, so the denominator stays positive.

### Work a complete patch

Consider gray code 110 surrounded by eight copies of 100. The neighbors together have spatial weight 12 and color weight 22². The weighted mean is (4096 × 110 + 5808 × 100) / 9904 ≈ 104.14. Full strength writes 104. Half strength writes 107. At the image boundary, missing samples are left out and the remaining weights are renormalized.

In a separate reproducible [flat-patch test](tests/detail.cpp), RMS deviation from the target 128 fell from 4.37 to 2.20 codes at full strength. A separate 50-to-200 step stayed unchanged. The workbook's noisy boundary combines both effects. Its edge still varies because neighbors on the same side can vote.

**Watch for failure.** A bright isolated speck may differ by more than 32 from every neighbor. The filter preserves it. Heavy color noise can also survive. A low-contrast fabric can look too smooth. Pin an eye or a hairline before turning the control up. Denoising is the first detail operation because sharpening noise makes it harder to separate later.

## 26 · Sharpening and the price of a crisp edge

**Try it.** Choose Fine lines, click the middle of a bright vertical line and press Full. Inspect the neighboring columns as well as the center. The dark dips are the beginnings of a halo.

![Measured impulse response, showing a taller peak and new dark neighbors](guide-assets/sharp-row.svg)

The camera stores finitely many samples. A local contrast boost can make an existing edge easier to see. It cannot establish which letters were on a sign that the camera never resolved.

### Find the smallest detail

For this pass, compute a brightness proxy L from the denoised sRGB codes. The integer weights sum to 256. A neutral gray therefore keeps its code. This is an approximation of encoded luma Y′. The earlier exposure calculation uses linear Y. The units differ, which is why the detail inspector reports codes.

```
L = floor((54 R′ + 183 G′ + 19 B′ + 128) / 256)
M₁ = mean of L in a radius-1 square
fine detail d = L − M₁
```

Floor discards the fractional part. Adding 128 before division rounds the weighted average to the nearest code. A radius of 1 reaches one pixel in each direction, so the interior square contains nine samples.

### Ignore faint differences and ease off strong edges

All three contrast controls share a function F. The threshold t suppresses tiny fluctuations. The knee k sets the residual magnitude where the response peaks. Sign returns +1 for positive input, −1 for negative input and zero at zero.

```
v = sign(d) × max(0, |d| − t)
F(d,t,k) = v / (1 + (v/k)²)
sharp contribution = 1.6 × Sharpening × F(L − M₁, 1.5, 12)
```

For v near zero the denominator is close to 1. At v = 12, F = 6. At v = 24, F = 4.8. The response tapers for large edges. Its slope with respect to v is (1 − (v/k)²) / (1 + (v/k)²)². The slope changes sign at |v| = k. The largest possible absolute sharpening contribution is 1.6 × 12 / 2 = 9.6 codes before rounding.

### Why the line gets a dark outline

On the middle row of Fine lines, the input across five columns is [128, 128, 150, 128, 128]. The line continues vertically, so the center's 3 × 3 mean is (128 + 150 + 128) / 3 ≈ 135.33. The residual is +14.67. After the threshold, v ≈ 13.17. At full strength this adds about 9.56 codes. The adjacent pixel also has mean 135.33 but starts at 128. Its residual becomes a negative contribution of about −7.55.

The measured result is **[128, 120, 160, 120, 128]**. The line looks crisper partly because its neighbors became darker. A taper limits this effect without eliminating it. If text starts glowing or eyelashes acquire outlines, reduce Sharpening. Chapter 13's adjustable unsharp mask remains a separate teaching experiment.

## 27 · Texture and clarity at different scales

**Try it.** Choose Three scales. Each strip has the same starting contrast, with a different stripe spacing. The upper strip repeats every 2 pixels, the middle every 8 and the lower every 32. Compare Texture only with Clarity only. Click the center of each strip to plot the same horizontal position at different scales.

![Eight-pixel stripes. Texture produces a stronger change than clarity](guide-assets/texture-row.svg)

![Thirty-two-pixel stripes. Clarity produces a stronger change than texture](guide-assets/clarity-row.svg)

### Compare two softened copies

A larger neighborhood average removes more small variations. Subtract a very soft copy from a moderately soft copy. The difference emphasizes structures visible at the first scale that are less visible at the second. This is a band-pass idea. All three bands use the same denoised luma data. Sharpening does not feed into Texture or Clarity.

```
M₁  = mean over 3 × 3 pixels
M₄  = mean over 9 × 9 pixels
M₁₆ = mean over 33 × 33 pixels

fine   = L − M₁
medium = M₁ − M₄
broad  = M₄ − M₁₆
```

Adding these differences cancels intermediate terms, leaving L − M₁₆. In other words, these are three ways of separating what the broad average discarded. Studio shapes each difference independently using chapter 26's F.

```
texture contribution = Texture × F(medium, 1, 18)
clarity contribution = 0.8 × Clarity × F(broad, 0, 26)
```

Both controls range from −1 to +1. Negative settings reduce the corresponding contrast. If M₁ = 135, M₄ = 125 and M₁₆ = 120, medium is 10 and broad is 5. Texture at +0.5 contributes 0.5 × 9 / (1 + (9/18)²) = 3.6. Clarity at −0.5 contributes about −1.93. Their sum is about +1.67 before sharpening, rounding and the final safety limit.

### What the chart actually measured

At column 198, all three original stripe peaks equal 144. In the middle strip at row 140, full Texture gives 153 and full Clarity gives 142. In the bottom strip at row 220 the same controls give 145 and 153. In the top strip, full Texture actually reduces the peak to 139. A square average can reverse the sign of a fast alternating pattern. These controls have overlapping responses and imperfect frequency separation.

**Texture versus Clarity versus Local light.** Try Texture on knitted fabric or stone. Try Clarity on folds, clouds and architectural surfaces. Local light works on larger lighting relationships with an edge-aware guide in log light. Clarity uses fixed square averages of rendered luma. It can introduce a wide glow across a roofline. The Radius slider on the Light tab controls only Local light.

### How Luma avoids 1,089 reads per broad average

A summed-area table stores cumulative totals above and to the left of each grid corner. For a rectangle whose top-left corner is (l,t) and exclusive bottom-right corner is (r,b), its sum is S(r,b) − S(l,b) − S(r,t) + S(l,t). Divide by the actual included pixel count. At the edges, shrink the rectangle to fit. The C++ engine processes 16 output rows per block with enough extra source rows above and below for the largest active radius. The browser uses one full table. Both compute the same rectangle sums.

## 28 · Finish a photo in Studio 0.6

**Try it.** Click Use photo and open a local photo, or choose Noisy edge. Compare Detail study with Detail off. The other controls remain available so you can see how lifting shadows exposes noise. Click through a flat patch, an edge and a textured area. Save v4 writes all sixteen controls for Studio. The gray plot is the original input and the mint plot is the result, so use neutral lighting and color to isolate the detail pass.

### Follow the complete pipeline

```
Source → lighting and color from chapter 24 → graded sRGB bytes
       → edge-aware RGB denoise → integer luma
       → fine, medium and broad contributions in parallel
       → one bounded offset → displayed or exported RGB
```

Studio processes a rendered SDR image. Detail runs after the existing eight-bit grade, with another rounding step after denoising. This keeps legacy grades reproducible and expresses thresholds in visible code units. The trade-off is that fine differences lost during earlier rounding cannot be recovered. This is an output-detail pass, separate from future RAW sensor denoising.

### Combine the adjustments without clipping individual channels

Let C be the three cleaned channel codes. The noise readout is the change in integer luma from graded to cleaned. The cleaned pixel already includes this adjustment. Do not add the noise readout again.

```
request = floor(sharp + texture + clarity + 0.5)
minimum safe shift = −min(C)
maximum safe shift = 255 − max(C)
shift = clamp(request, minimum safe shift, maximum safe shift)
output = (R′ + shift, G′ + shift, B′ + shift)
```

For cleaned RGB (250, 180, 80) and a requested +12, red has room for only 5. The output becomes (255, 185, 85). Using the same offset preserves channel differences in encoded units, though it can still affect perceived saturation. The inspector shows the three requested contributions before rounding and limiting. Small changes can cancel. The computed output RGB is the final check.

### Try a controlled edit

1. Choose Result and open the Detail tab. Click Reset detail. Zoom into a dark wall and a textured surface. The pinned inspector follows a single preview pixel.
2. Add Noise reduction until random variation falls. Stop before texture starts to disappear. Compare a fabric seam with the weave.
3. Raise Sharpening slowly on a thin edge. Lower it if a dark border forms. Then test positive and negative Texture. Add Clarity last and check broad boundaries at Fit.
4. Click Bypass detail to compare while retaining the four slider positions. Click it again before saving or exporting if you want the effects included. Moving a detail slider also restores processing. Reset detail clears only these four values.
5. Inspect a full-size export. The radii use pixels of the image currently being processed. The lab uses a small browser preview, Studio previews up to 1600 pixels on the long edge, and export reopens the original up to 8192. Zooming enlarges the preview. Fine features can change scale or disappear when downsampled, so the three views can differ.

### Profile format

```
v4 0 0 0 1 0 0 0 5 0 0 0 0 0.45 0.30 0.20 0.15
```

[Detail-study.look](Detail-study.look) keeps the first twelve fields from v3 neutral. The final four are Noise reduction, Sharpening, Texture and Clarity. The first two accept 0 to 1. The last two accept −1 to +1. Studio uses an earlier compatible format when all four are zero. The browser's chapter 28 always saves v4. In that lab Detail study changes only those four fields, so Reset first to reproduce the file exactly.

**Evaluate on real scenes.** Record separate judgments for noise in a flat patch, retention of repeating patterns, thin edge halos, broad halos and overall preference. A cleaner sky does not justify losing hair or fabric. The default study settings are an example for comparisons and have not been calibrated for a OnePlus camera.

## 29 · Developing a OnePlus 13 DNG

**Try it.** The four numbers in this lab are simulated sensor readings for one red, two green and one blue site. Try Black level, then Warm neutral. Raise the blue reading slightly. A small change near black can become visible after white balance. The right patch shows a simplified neutral-axis rendering. Use the exposure gain slider to see how the rendering keeps its white shoulder.

### A file can contain two photographs

The sample DNG holds a full-size JPEG and a different, uncompressed 4096 × 3072 Bayer mosaic. Its first image directory is only 1 × 1. [The portable decoder](core/dng.cpp) follows the TIFF subdirectories and selects the full-resolution color-filter-array image. A strip is a group of stored rows. There are 3,072 one-row strips in this sample. The decoder checks byte ranges and reads samples in the file's byte order. The [Adobe DNG specification](https://www.adobe.com/support/downloads/dng/dng_sdk.html) describes the container and color metadata.

The file stores each site in a 16-bit word. Its stated white level is 1023, and black is about 64.06. For a code of 256, usable normalized light is (256 − 64.06) / (1023 − 64.06) ≈ 0.2002. The decoder clamps this fraction to 0–1 and stores it as a floating-point number. White balance and camera color conversion can then produce values above 1 before tone mapping.

### What is missing at each site?

In this file the mosaic repeats red, green, green, blue. A site records one component. Instant estimates the two missing components from same-color neighbors. At a red site, average the four diagonal blue sites and four adjacent green sites. Balanced gives more weight to the direction with a smaller green difference. If H and V are horizontal and vertical green averages and dH and dV are the absolute pair differences, the green estimate is ((dV + 0.002) × H + (dH + 0.002) × V) / (dV + dH + 0.004). A large vertical jump makes the horizontal estimate more influential.

For the simplified lab, average the two greens within the 2 × 2 block. The file's AsShotNeutral is about (0.710938, 1, 0.401367). Divide the three normalized components by those values. A neutral surface produces less blue signal under the recorded light. Its blue gain is therefore about 2.49, which amplifies blue noise too. The lab omits spatial interpolation, the camera color matrix and denoising to isolate these effects.

### What the actual engine adds

[The C++ developer](core/raw.cpp) uses one reference camera matrix plus calibration, maps the measured neutral to D65, and converts to linear sRGB using an approximate single-illuminant transform. It samples the green plane's 99.5th percentile Q and chooses gain g = clamp(1.6 / Q, 1.6, 4.2) with a small floor for Q. With x = g × linear luminance, the current curve is:

```
z = x × (x + 0.07) / ((x + 0.13) × (x + 0.79))
```

The curve holds zero at zero and approaches white for very large x. In the toe, small changes stay subdued. The developer recombines the color direction at the new luminance, limits it to the display gamut, applies the file orientation and outputs ordinary sRGB bytes. For ISO 400 and above a brightness-weighted neighborhood smooths color differences. The existing Studio grade then runs on those rendered bytes. The lab uses the same luminance curve and gamut bound on its simplified camera triplet.

The RAW front end uses floating-point arithmetic. Later manual edits are still display-referred. This version does not interpret every lens correction, dual-illuminant calibration, distortion or DNG opcode. Inspect color and edge geometry against a chart before treating this as calibrated.

### What a second capture contributes

For a compatible bracket, start with the shortest effective exposure. With fixed aperture, estimate the second frame's ratio r using (shutter time × ISO) relative to the reference. A second measurement of 0.8 at r = 2 predicts 0.4 on the reference scale. Reject a saturated long measurement. Where two measurements agree, add the normalized sample to a weighted average. This can reduce shadow noise while the short frame retains highlights.

Studio's experimental merger searches even translations between −16 and +16 pixels to keep the Bayer phase aligned. It uses sampled green error, rejects poor matches and downweights disagreement per site. It cannot track rotation, parallax, complex motion or subpixel shifts. Its output is SDR. Chapter 14 demonstrates why motion matters. This is an early burst experiment, not a reproduction of Google's HDR+ pipeline.
