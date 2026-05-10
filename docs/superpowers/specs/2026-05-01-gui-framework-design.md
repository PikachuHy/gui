# GUI Framework Design

A cross-platform, declarative/reactive GUI composition and rendering layer written in C++26. macOS-first development, Metal rendering backend, with the architecture designed to accept Vulkan and D3D12 backends later.

## Overview

This is a lower-level composition/rendering framework — not a widget toolkit. Users describe UI as a declarative view tree of value types. The engine reconciles that tree against a retained render-object tree, runs layout, and emits paint commands to a swappable GPU backend. Widgets (buttons, lists, text fields) are built on top by the user.

## Architecture

Four layers:

```
Declarative API (value-type View tree)
        ↓ reconciliation / diffing
RenderObject Tree (retained, geometry-aware)
        ↓ paint phase
Paint Commands (display list: rects, paths, text, clips)
        ↓ backend dispatch
Backend (Metal first; Vulkan, D3D12 later)
```

### Render Object Tree

A lightweight tree of `RenderObject` nodes. Each node handles three responsibilities:

- **Layout:** Parent passes `Constraints` (min/max width, min/max height), child returns its `Size`. Single-pass, inspired by Flutter's protocol. Children may also expose an intrinsic size hint for parents that query before layout.
- **Paint:** Emit draw commands into a `Painter` object. Each node paints within its own coordinate space.
- **Hit Testing:** Given a point, return the deepest node whose painted bounds (accounting for transforms and clips) contain it. Top-down from root; deepest match wins.

Phase ordering per frame: Build (reconcile tree) → Layout (constraints pass) → Paint (display list) → Composite (GPU submit). Dirty tracking ensures only modified subtrees are re-laid-out and re-painted.

### Layout Protocol

```cpp
struct Constraints {
    float min_width, max_width;
    float min_height, max_height;
};

struct Size { float width, height; };

class RenderObject {
public:
    virtual void layout(Constraints c) = 0;
    virtual void paint(Painter& p) = 0;
    virtual bool hitTest(Point pt) = 0;
};
```

Built-in layout primitives live in the `layout/` directory: Row, Column, Stack, Padding, Align, FixedSize, Expand. These are themselves RenderObject subclasses.

## Declarative API & Reactivity

### Value-Type Views

Users describe UI as a tree of `View` structs — stateless, cheap to create/copy/compare, never mutated in place. When state changes, the user re-runs their build function and returns a new tree.

```cpp
struct MyWidget : View {
    std::string label;

    ViewTree build() const {
        return Padding{.insets = {8,8,8,8}},
               Text{.content = label};
    }
};
```

### Reconciliation

The engine diffs the new value tree against the existing render-object tree and applies minimal mutations:

| Change       | Detection                     | Action                                      |
|-------------|------------------------------|---------------------------------------------|
| Node added   | New entry in child list       | Create + attach RenderObject                |
| Node removed | Entry missing from child list | Detach + destroy RenderObject               |
| Node moved   | Same key, different position  | Reparent RenderObject (no state loss)       |
| Property changed | Value field differs       | Mark layout/paint dirty on existing RenderObject |

Optional `Key` field on each view enables stable identity across rebuilds. Without keys, diffs are positional.

### State Ownership

State lives outside the view tree in user-owned objects. The engine does not own, observe, or schedule state — the user triggers rebuilds explicitly. This avoids hidden dependencies and makes the system trivially testable.

## Backend Abstraction

### Painter Interface

A single abstract class that backends implement. RenderObjects call these methods during the paint phase.

```cpp
class Painter {
public:
    virtual ~Painter() = default;

    // Transform & clipping stack
    virtual void save() = 0;
    virtual void restore() = 0;
    virtual void translate(float x, float y) = 0;
    virtual void clipRect(float x, float y, float w, float h) = 0;

    // Drawing
    virtual void fillRect(Rect rect, Color color) = 0;
    virtual void fillPath(const Path& path, Color color) = 0;
    virtual void drawText(const TextRun& run) = 0;
    virtual void drawImage(const Image& img, Rect dst) = 0;
};
```

### Metal Backend

- `MTLDevice → MTLCommandQueue → MTLCommandBuffer` — one buffer per frame, triple-buffered
- `CAMetalLayer` attached to each NSWindow's content view
- Painter calls tessellate into vertex data in a growable buffer
- Commands are batched by pipeline state before encoding to reduce draw calls
- `commitAndWaitUntilScheduled` on frame completion

### Future Backends

- **Vulkan:** vkCmdDraw, pipeline objects, descriptor sets. Linux + Windows native; MoltenVK as macOS fallback.
- **Direct3D 12:** ID3D12CommandList, PSOs, resource barriers. Windows native.
- **Skia:** SkCanvas, GPU-backed via GrDirectContext. Text shaping and CPU raster fallback; useful for validation.

## Platform Integration (macOS First)

### PlatformWindow Abstraction

```cpp
class PlatformWindow {
public:
    virtual ~PlatformWindow() = default;
    virtual void show(const WindowParams& params) = 0;
    virtual void close() = 0;
    virtual void* nativeHandle() const = 0;
    virtual void requestFrame() = 0;
    virtual void setFrameCallback(std::function<void()>) = 0;
};
```

### macOS Wiring

| Concern           | Cocoa Mechanism                         |
|-------------------|-----------------------------------------|
| Window            | NSWindow with metal-backed NSView       |
| Rendering surface | CAMetalLayer attached to NSView         |
| VSync             | CVDisplayLink (fallback: CADisplayLink) |
| Input events      | NSEvent via NSView::acceptsFirstResponder |
| App lifecycle     | NSApplication + NSApplicationDelegate   |

### Event Flow

Native events (NSEvent) are decoded into platform-agnostic `Event` structs (type, position, button, modifiers). Position is in logical pixels. Events are dispatched via hit-test: find the deepest RenderObject at the event position, call its handler, which may trigger a state change and frame request.

### Frame Loop

Frames are VSync-aligned and on-demand — only requested when the tree is dirty (state changed, animation running). No continuous polling.

```
frameTick():
  1. Process pending input events
  2. If dirty: build+reconcile → layout → paint
  3. Submit command buffer to GPU
  4. If still dirty: request next frame
```

## Testing Strategy

Four layers, headless by default:

1. **Layout Unit Tests** (bulk of tests): Pure math. Build a RenderObject subtree, call `layout(constraints)`, assert sizes and positions. No GPU, no platform. Runs in <1ms.
2. **Reconciliation Tests**: Pass old+new view trees, assert the correct set of mutations.
3. **Golden Image Tests**: A `RasterPainter` backend (CPU rasterizer, no GPU) renders a view tree to a pixel buffer. Checksum compared to a known-good hash. Catches paint-ordering bugs, clipping errors, text layout issues.
4. **Integration Tests**: Real NSWindow + Metal, verify actual screen pixels. Small set, slow, manual trigger.

No test requires a window server except the integration suite.

## Project Structure

```
gui/
├── core/              # RenderObject, Constraints, Painter, reconciliation
├── layout/            # Row, Column, Stack, Padding, Align, Expand, FixedSize
├── metal/             # MetalPainter, MTLDevice setup, shader library
├── platform/mac/      # Cocoa window, CVDisplayLink, NSEvent decoding
├── platform/linux/    # (future)
├── platform/win/      # (future)
├── testing/           # RasterPainter, test helpers, golden image utilities
├── tests/
│   ├── unit/          # Per-component tests
│   ├── golden/        # Golden image tests + reference PNGs
│   └── integration/   # Real Metal window tests
├── examples/          # Small self-contained apps
├── shaders/           # .metal GPU shader source files
├── CMakeLists.txt
└── README.md
```

## Build System

- **CMake 4+** with presets (debug, release, ci)
- **C++26** standard
- **Ninja** for local builds (macOS default)
- **Clang 20+ / Apple Clang** compiler
- Metal shaders compiled at build time via `xcrun metal` (CMake custom target)

## Dependencies

Zero external library dependencies for the core library. Uses only C++26 standard library and platform SDKs (Metal.framework, AppKit.framework). Tests may pull in Catch2 or GoogleTest via CMake FetchContent (build-only, not shipped).
