# Bazel 9 Migration Design

Replace CMake with Bazel 9 as the build system. Full replacement — CMakeLists.txt and CMakePresets.json are deleted.

## Approach

Per-directory BUILD files (one per directory). This maps cleanly onto the existing directory structure and forces resolution of the core↔layout circular dependency.

## Circular Dependency Resolution

The original CMake build had `core` depending on `layout` because `core/factory.cpp` includes layout headers. This is broken by moving `factory.cpp` and `factory.hpp` from `core/` to `layout/`. After the move, `core` has zero deps on `layout`, and `layout` depends on `core`. Bazel enforces this at the package level.

## Root Files

**MODULE.bazel**:
```python
module(name = "gui")
bazel_dep(name = "rules_cc", version = "0.1.0")
bazel_dep(name = "rules_apple", version = "3.0.0")
```

**.bazelversion**: `9.0.0`

**.bazelrc**:
```
build --cxxopt=-std=c++26
build --cxxopt=-stdlib=libc++
build --host_cxxopt=-std=c++26
build --apple_platform_type=macos
build --macos_minimum_os=14.0
build --objccopt=-std=c++26
```

**Deleted**: CMakeLists.txt, CMakePresets.json

**.gitignore** gains `bazel-*` (Bazel output symlinks).

## BUILD Files

### core/BUILD.bazel

```python
load("@rules_cc//cc:defs.bzl", "cc_library")

cc_library(
    name = "core",
    srcs = [
        "render_object.cpp",
        "view.cpp",
        "reconciler.cpp",
        "app.cpp",
        "undo_stack.cpp",
    ],
    hdrs = glob(["*.hpp"]),
    includes = [".."],
    visibility = ["//visibility:public"],
    linkopts = select({
        "@platforms//os:macos": [
            "-framework", "Metal",
            "-framework", "AppKit",
        ],
        "//conditions:default": [],
    }),
)
```

No dep on layout. `factory.cpp`/`factory.hpp` moved to layout/.

### layout/BUILD.bazel

```python
load("@rules_cc//cc:defs.bzl", "cc_library")

cc_library(
    name = "layout",
    srcs = glob(["*.cpp"]),
    hdrs = glob(["*.hpp"]),
    includes = [".."],
    visibility = ["//visibility:public"],
    deps = ["//core"],
    linkopts = select({
        "@platforms//os:macos": ["-framework", "CoreText"],
        "//conditions:default": [],
    }),
)
```

`factory.cpp` lives here now. `glob` covers it along with existing layout .cpp files.

### metal/BUILD.bazel

```python
load("@rules_cc//cc:defs.bzl", "cc_library")

cc_library(
    name = "metal",
    srcs = ["metal_painter.mm"],
    hdrs = glob(["*.hpp"]),
    includes = [".."],
    target_compatible_with = ["@platforms//os:macos"],
    visibility = ["//visibility:public"],
    deps = ["//core"],
    linkopts = ["-framework", "QuartzCore"],
)
```

### platform/mac/BUILD.bazel

```python
load("@rules_cc//cc:defs.bzl", "cc_library")

cc_library(
    name = "mac",
    srcs = glob(["*.mm"]),
    hdrs = glob(["*.hpp"]),
    includes = ["../.."],
    target_compatible_with = ["@platforms//os:macos"],
    visibility = ["//visibility:public"],
    deps = ["//core", "//metal"],
    linkopts = [
        "-framework", "Metal",
        "-framework", "QuartzCore",
        "-framework", "AppKit",
    ],
)
```

### testing/BUILD.bazel

```python
load("@rules_cc//cc:defs.bzl", "cc_library")

cc_library(
    name = "testing",
    srcs = ["raster_painter.cpp"],
    hdrs = glob(["*.hpp"]),
    includes = [".."],
    visibility = ["//visibility:public"],
    deps = ["//core"],
    linkopts = select({
        "@platforms//os:macos": [
            "-framework", "CoreText",
            "-framework", "CoreGraphics",
        ],
        "//conditions:default": [],
    }),
)
```

### tests/unit/BUILD.bazel

Individual `cc_test` per test file:

```python
load("@rules_cc//cc:defs.bzl", "cc_test")

cc_test(name = "fixed_size",       srcs = ["layout/fixed_size_test.cpp"],    deps = ["//core", "//layout", "//testing"])
cc_test(name = "padding",           srcs = ["layout/padding_test.cpp"],       deps = ["//core", "//layout", "//testing"])
cc_test(name = "align",             srcs = ["layout/align_test.cpp"],         deps = ["//core", "//layout", "//testing"])
cc_test(name = "row",               srcs = ["layout/row_test.cpp"],           deps = ["//core", "//layout", "//testing"])
cc_test(name = "column",            srcs = ["layout/column_test.cpp"],        deps = ["//core", "//layout", "//testing"])
cc_test(name = "stack",             srcs = ["layout/stack_test.cpp"],         deps = ["//core", "//layout", "//testing"])
cc_test(name = "text",              srcs = ["layout/text_test.cpp"],          deps = ["//core", "//layout", "//testing"])
cc_test(name = "scroll",            srcs = ["layout/scroll_test.cpp"],        deps = ["//core", "//layout", "//testing"])
cc_test(name = "text_input",        srcs = ["layout/text_input_test.cpp"],    deps = ["//core", "//layout", "//testing"])
cc_test(name = "clip",              srcs = ["layout/clip_test.cpp"],          deps = ["//core", "//layout", "//testing"])
cc_test(name = "image",             srcs = ["layout/image_test.cpp"],         deps = ["//core", "//layout", "//testing"])
cc_test(name = "path",              srcs = ["layout/path_test.cpp"],          deps = ["//core", "//layout", "//testing"])
cc_test(name = "reconciler",        srcs = ["core/reconciler_test.cpp"],      deps = ["//core", "//layout", "//testing"])
cc_test(name = "event_dispatch",    srcs = ["core/event_dispatch_test.cpp"],  deps = ["//core", "//layout", "//testing"])
cc_test(name = "undo_stack",        srcs = ["core/undo_stack_test.cpp"],      deps = ["//core", "//layout", "//testing"])
cc_test(name = "animation",         srcs = ["core/animation_test.cpp"],       deps = ["//core", "//layout", "//testing"])
cc_test(name = "menu_routing",      srcs = ["core/menu_routing_test.cpp"],    deps = ["//core", "//layout", "//testing"])
cc_test(name = "ime",               srcs = ["ime_test.cpp"],                  deps = ["//core", "//layout", "//testing", "//platform/mac:mac"])
```

### tests/golden/BUILD.bazel

```python
load("@rules_cc//cc:defs.bzl", "cc_test")

cc_test(name = "golden", srcs = ["golden_test.cpp"],
    deps = ["//core", "//layout", "//testing"])
```

### examples/BUILD.bazel

```python
load("@rules_cc//cc:defs.bzl", "cc_binary")

cc_binary(name = "hello",            srcs = ["hello.cpp"],            deps = ["//core", "//layout", "//metal", "//platform/mac:mac"])
cc_binary(name = "animation_demo",   srcs = ["animation_demo.cpp"],   deps = ["//core", "//layout", "//metal", "//platform/mac:mac"])
cc_binary(name = "text_input_demo",  srcs = ["text_input_demo.cpp"],  deps = ["//core", "//layout", "//metal", "//platform/mac:mac"])
cc_binary(name = "rendering_demo",   srcs = ["rendering_demo.cpp"],   deps = ["//core", "//layout", "//metal", "//platform/mac:mac"])
cc_binary(name = "scroll_demo",      srcs = ["scroll_demo.cpp"],      deps = ["//core", "//layout", "//metal", "//platform/mac:mac"])
cc_binary(name = "menu_demo",        srcs = ["menu_demo.cpp"],        deps = ["//core", "//layout", "//metal", "//platform/mac:mac"])
cc_binary(name = "ime_hello",        srcs = ["ime_hello.cpp"],        deps = ["//core", "//layout", "//metal", "//platform/mac:mac"])
```

## File Changes Summary

| Action | Path |
|--------|------|
| Create | MODULE.bazel, .bazelversion, .bazelrc |
| Create | core/BUILD.bazel, layout/BUILD.bazel, metal/BUILD.bazel, platform/mac/BUILD.bazel, testing/BUILD.bazel |
| Create | tests/unit/BUILD.bazel, tests/golden/BUILD.bazel, examples/BUILD.bazel |
| Move   | core/factory.cpp → layout/factory.cpp, core/factory.hpp → layout/factory.hpp |
| Delete | CMakeLists.txt, CMakePresets.json |
| Delete | tests/unit/CMakeLists.txt, tests/golden/CMakeLists.txt, examples/CMakeLists.txt |
| Update | .gitignore (add `bazel-*`) |

## Commands

| Task | CMake (before) | Bazel (after) |
|------|---------------|---------------|
| Build all | `cmake --preset debug && ninja` | `bazel build //...` |
| Run all tests | `ctest -V` | `bazel test //...` |
| Run one test | `ctest -R padding_test -V` | `bazel test //tests/unit:padding` |
| Build example | `ninja hello` | `bazel build //examples:hello` |
| Run example | `./build/debug/examples/hello` | `bazel run //examples:hello` |
