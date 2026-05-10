# Rendering Fixes Design — Round 1

Implement the remaining Painter methods (fillPath, clipRect, drawImage), window resize handling, and on-demand frame scheduling.

## 1. fillPath — Convex Polygon Fan Triangulation

**Painter interface:** `fillPath(const Path&, Color)` — path is a list of points with a `closed` flag.

**MetalPainter:** Convert first N path points to triangle fan (v0, v1, v2), (v0, v2, v3), ..., (v0, vN-2, vN-1). Flush and render through the existing batched pipeline. If `closed` is true, also close the fan with final edge back to v1. Only supports convex paths — non-convex paths are future work.

**RasterPainter:** Scanline fill with even-odd winding for convex paths. Same triangle fan approach as Metal, using pixel-level fillRects or edge-table rasterization.

**Test:** Reconcile + layout + paint a simple triangular path, verify checksum is non-zero.

## 2. clipRect — Scissor Rect

**MetalPainter:** Convert logical Rect to pixel coordinates (accounting for scale factor). Set `MTLScissorRect` on the encoder. Stack with save/restore. Union of current scissor and new clip rect.

**RasterPainter:** Already has partial clip rect logic in `setPixel`. Extend to intersect the current clip rect with new clip rect rather than just storing one clip. The `has_clip` tracking is already present.

**Test:** Paint a filled rect with clip rect applied; verify only the clipped region has non-zero pixels.

## 3. drawImage — Textured Quad

**Painter:** Add a method to load pixel data into an Image handle. Existing `Image` struct has an `id` and `Size`. Add `loadImage(Image&, const void* rgba_pixels)` to Painter.

**MetalPainter:** Create MTLTexture from RGBA data, render as textured quad via existing `flushTexturedBatch`.

**RasterPainter:** Nearest-neighbor blit from source pixels to destination rect.

**Test:** Load a small checkerboard pattern, render to a region, verify pixel checksum.

## 4. Window Resize Handling

**MacWindow:** Register for `NSViewFrameDidChangeNotification` on the metal view. On resize, update `CAMetalLayer` drawable size and invoke a user-provided resize callback. Expose current logical size via `Size contentSize() const`.

**App:** Pass current window size (`window->contentSize()`) to layout rather than hardcoded `config.width/height`. On resize callback, mark tree dirty and request frame.

## 5. On-Demand Frame Scheduling

**Current:** CVDisplayLink fires 60fps continuously, even when UI is static (`frameTick` returns early when not dirty).

**New:** MacWindow exposes `startAnimating()` / `stopAnimating()`. On `requestFrame()`: if CVDisplayLink is stopped, start it. After `endFrame()`: if tree is clean (not dirty), stop the CVDisplayLink. `App::requestFrame()` calls `window->startAnimating()`.

**Test:** Verify CVDisplayLink stops after a single paint cycle and restarts on requestFrame.
