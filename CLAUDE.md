# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

A declarative GUI composition and rendering framework written in C++. macOS-first with Metal backend, architected for cross-platform (Vulkan, D3D12 later).

## Build

Bazel 9 with `rules_cc` (bzlmod). C++23 (downgraded from C++26 for Apple SDK compatibility).

```bash
bazel build //...          # 37 targets
bazel test //...           # 22 tests
bazel run //examples:hello  # run an example
```

`.bazelrc` sets `-std=c++23`, `-stdlib=libc++`, macOS 14.0 minimum.

## Architecture

Four layers, strict DAG of packages (no cycles):

```
widget/          ← Button, Checkbox, Slider (newest)
layout/          ← Row, Column, Padding, Text, Scroll, Align, FixedSize, Expand, Stack, Factory
metal/           ← MetalPainter (GPU backend)
platform/mac/    ← NSWindow, CVDisplayLink, NSEvent decoding, App lifecycle
core/            ← RenderObject, Reconciler, ViewNode variant, types, Painter interface, Animation, Menu
testing/         ← RasterPainter (CPU backend for golden tests)
```

**Package dependencies:** `core` (leaf) ← `layout`, `metal`, `testing` ← `platform/mac`, `widget`

## Key Patterns

- **ViewNode variant**: Declarative value types in `core/view.hpp`. Add new types to the variant + factory.
- **Factory/Updater**: `widgetFactory`/`widgetUpdater` in `widget/`, `defaultFactory`/`defaultUpdater` in `layout/`. Compose via fallthrough.
- **RenderObject protocol**: `layout(Constraints)`, `paint(Painter&)`, `hitTest(Point)`, `onEvent(Event&)` (virtual, called before user handler).
- **Objective-C++**: `.mm.cpp` extension + `-x objective-c++` copts for Bazel 9 `cc_library` compatibility.
- **Headers via `includes`**: `rules_cc` doesn't propagate dep headers with `-iquote`. Each BUILD.bazel uses `includes = ["../other_pkg"]`.

## Tests

22 `cc_test` targets. Layout tests verify constraint behavior headlessly. Golden test uses `RasterPainter` checksums. No GPU or window server needed for most tests.
