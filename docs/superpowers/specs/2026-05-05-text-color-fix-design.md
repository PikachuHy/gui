# Text Color Fix Design

Pass `TextRun::color` through both `MetalPainter` and `RasterPainter` so text actually renders in the requested color. Core Text glyph rasterization already works — glyphs are rasterized into an RGBA bitmap via CGBitmapContext+CTLineDraw, uploaded to MTLTexture (Metal) or alpha-blended (Raster). But both painters ignore `TextRun::color`, producing only black text.

## 1. Metal Painter — Shader Uniform

Add a `fillColor` uniform to the textured fragment shader. Set it before each textured draw call.

**Shader change** — Add to the embedded Metal shader source string:

```metal
fragment float4 tex_fragment_main(TexVertexOut in [[stage_in]],
                                   texture2d<float> tex [[texture(0)]],
                                   sampler smp [[sampler(0)]],
                                   constant float4& fillColor [[buffer(1)]]) {
    float4 sample = tex.sample(smp, in.texCoord);
    return sample * fillColor;
}
```

**drawText** — Set fillColor uniform before calling `flushTexturedBatch`:

```cpp
simd::float4 fill = {run.color.r, run.color.g, run.color.b, run.color.a};
[impl_->currentEncoder setFragmentBytes:&fill length:sizeof(fill) atIndex:1];
impl_->flushTexturedBatch(verts, uvs, texture);
```

**drawImage** — Same uniform, set fillColor to `{1,1,1,1}` (no tint, identity multiply).

## 2. Raster Painter — Alpha Modulation

In `drawText()`, multiply the sampled glyph value by `run.color` before alpha-blending into the framebuffer. Currently glyph RGB is used directly from the bitmap (black glyph shape). Instead, use `run.color.r/g/b` as the foreground color and the glyph alpha as coverage:

```
foreground_r = run.color.r * glyph_alpha
foreground_g = run.color.g * glyph_alpha
foreground_b = run.color.b * glyph_alpha
// Then alpha-blend foreground onto destination
```

## 3. Tests

- **text_test** — Add assertion: red text renders with red pixels in RasterPainter output
- **golden_text_color** — New golden test case with colored text, lock in checksum
- Existing golden tests (simple_fixed, padding_fixed) have no text → checksums unchanged

## 4. Files Changed

| File | Change |
|------|--------|
| `metal/metal_painter.mm` | Add `fillColor` uniform to tex shader, set in drawText/drawImage |
| `testing/raster_painter.cpp` | Modulate glyph by run.color in drawText alpha-blend loop |
| `tests/unit/layout/text_test.cpp` | Add color verification assertion |
| `tests/golden/golden_test.cpp` | Add `golden_text_color` test case |
