# Bazel 9 Migration Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace CMake with Bazel 9 as the build system — per-directory BUILD files, full replacement, no dual-build phase.

**Architecture:** Move factory.cpp/hpp from core/ to layout/ to break the circular dependency. Create 10 BUILD.bazel files and 3 root config files. Delete 5 CMake files. Zero source code changes beyond factory move + one include fix in app.cpp.

**Tech Stack:** Bazel 9, rules_cc 0.1.0, rules_apple 3.0.0, C++26, Apple Clang, macOS

---

### Task 1: Move factory to layout (break circular dep)

**Files:**
- Move: `core/factory.cpp` → `layout/factory.cpp`
- Move: `core/factory.hpp` → `layout/factory.hpp`
- Modify: `core/app.cpp` — update include of factory

- [ ] **Step 1: Move the factory files**

Run: `git mv core/factory.cpp layout/factory.cpp && git mv core/factory.hpp layout/factory.hpp`

- [ ] **Step 2: Update include in factory.cpp**

Change line 1 of `layout/factory.cpp` from:
```cpp
#include "core/factory.hpp"
```
to:
```cpp
#include "layout/factory.hpp"
```

- [ ] **Step 3: Update include in app.cpp**

In `core/app.cpp`, find:
```cpp
#include "core/factory.hpp"
```
Replace with:
```cpp
#include "layout/factory.hpp"
```

- [ ] **Step 4: Verify CMake build still works**

Run: `cd build/debug && cmake --preset debug -S ../.. -B . && ninja`
Expected: Build succeeds. All targets compile and link.

- [ ] **Step 5: Run tests to confirm nothing broke**

Run: `cd build/debug && ctest -V`
Expected: All tests pass.

- [ ] **Step 6: Commit**

```bash
git add core/app.cpp layout/factory.cpp layout/factory.hpp
git rm core/factory.cpp core/factory.hpp
git commit -m "refactor: move factory to layout/ to break core↔layout circular dep"
```

### Task 2: Create root Bazel config files

**Files:**
- Create: `MODULE.bazel`
- Create: `.bazelversion`
- Create: `.bazelrc`

- [ ] **Step 1: Write MODULE.bazel**

```python
module(name = "gui")

bazel_dep(name = "rules_cc", version = "0.1.0")
bazel_dep(name = "rules_apple", version = "3.0.0")
```

- [ ] **Step 2: Write .bazelversion**

```
9.0.0
```

- [ ] **Step 3: Write .bazelrc**

```
build --cxxopt=-std=c++26
build --cxxopt=-stdlib=libc++
build --host_cxxopt=-std=c++26
build --apple_platform_type=macos
build --macos_minimum_os=14.0
build --objccopt=-std=c++26
```

- [ ] **Step 4: Update .gitignore**

Add `bazel-*` on a new line after the existing entries:
```
.superpowers/
.worktrees/
build/
.claude/
bazel-*
```

- [ ] **Step 5: Commit**

```bash
git add MODULE.bazel .bazelversion .bazelrc .gitignore
git commit -m "feat: add Bazel 9 root config files (MODULE, version, rc)"
```

### Task 3: Create core/BUILD.bazel

**Files:**
- Create: `core/BUILD.bazel`

- [ ] **Step 1: Write core/BUILD.bazel**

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

- [ ] **Step 2: Verify Bazel can resolve the target**

Run: `bazel query //core:core --output=label_kind 2>&1`
Expected: `cc_library rule //core:core`

- [ ] **Step 3: Commit**

```bash
git add core/BUILD.bazel
git commit -m "feat: add core/BUILD.bazel"
```

### Task 4: Create layout/BUILD.bazel

**Files:**
- Create: `layout/BUILD.bazel`

- [ ] **Step 1: Write layout/BUILD.bazel**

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

- [ ] **Step 2: Verify target resolution**

Run: `bazel query //layout:layout --output=label_kind 2>&1`
Expected: `cc_library rule //layout:layout`

- [ ] **Step 3: Commit**

```bash
git add layout/BUILD.bazel
git commit -m "feat: add layout/BUILD.bazel"
```

### Task 5: Create metal/BUILD.bazel and platform/mac/BUILD.bazel

**Files:**
- Create: `metal/BUILD.bazel`
- Create: `platform/mac/BUILD.bazel`

- [ ] **Step 1: Write metal/BUILD.bazel**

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

- [ ] **Step 2: Write platform/mac/BUILD.bazel**

```python
load("@rules_cc//cc:defs.bzl", "cc_library")

cc_library(
    name = "mac",
    srcs = glob(["*.mm"]),
    hdrs = glob(["*.hpp"]),
    includes = ["../.."],
    target_compatible_with = ["@platforms//os:macos"],
    visibility = ["//visibility:public"],
    deps = [
        "//core",
        "//metal",
    ],
    linkopts = [
        "-framework", "Metal",
        "-framework", "QuartzCore",
        "-framework", "AppKit",
    ],
)
```

- [ ] **Step 3: Verify targets resolve**

Run: `bazel query '//metal:all + //platform/mac:all' --output=label_kind 2>&1`
Expected: both targets listed.

- [ ] **Step 4: Commit**

```bash
git add metal/BUILD.bazel platform/mac/BUILD.bazel
git commit -m "feat: add metal/BUILD.bazel and platform/mac/BUILD.bazel"
```

### Task 6: Create testing/BUILD.bazel

**Files:**
- Create: `testing/BUILD.bazel`

- [ ] **Step 1: Write testing/BUILD.bazel**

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

- [ ] **Step 2: Commit**

```bash
git add testing/BUILD.bazel
git commit -m "feat: add testing/BUILD.bazel"
```

### Task 7: Create test BUILD files

**Files:**
- Create: `tests/unit/BUILD.bazel`
- Create: `tests/golden/BUILD.bazel`

- [ ] **Step 1: Write tests/unit/BUILD.bazel**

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

- [ ] **Step 2: Write tests/golden/BUILD.bazel**

```python
load("@rules_cc//cc:defs.bzl", "cc_test")

cc_test(
    name = "golden",
    srcs = ["golden_test.cpp"],
    deps = ["//core", "//layout", "//testing"],
)
```

- [ ] **Step 3: Commit**

```bash
git add tests/unit/BUILD.bazel tests/golden/BUILD.bazel
git commit -m "feat: add test BUILD files (unit + golden)"
```

### Task 8: Create examples/BUILD.bazel

**Files:**
- Create: `examples/BUILD.bazel`

- [ ] **Step 1: Write examples/BUILD.bazel**

```python
load("@rules_cc//cc:defs.bzl", "cc_binary")

cc_binary(
    name = "hello",
    srcs = ["hello.cpp"],
    deps = [
        "//core",
        "//layout",
        "//metal",
        "//platform/mac:mac",
    ],
)

cc_binary(
    name = "animation_demo",
    srcs = ["animation_demo.cpp"],
    deps = [
        "//core",
        "//layout",
        "//metal",
        "//platform/mac:mac",
    ],
)

cc_binary(
    name = "text_input_demo",
    srcs = ["text_input_demo.cpp"],
    deps = [
        "//core",
        "//layout",
        "//metal",
        "//platform/mac:mac",
    ],
)

cc_binary(
    name = "rendering_demo",
    srcs = ["rendering_demo.cpp"],
    deps = [
        "//core",
        "//layout",
        "//metal",
        "//platform/mac:mac",
    ],
)

cc_binary(
    name = "scroll_demo",
    srcs = ["scroll_demo.cpp"],
    deps = [
        "//core",
        "//layout",
        "//metal",
        "//platform/mac:mac",
    ],
)

cc_binary(
    name = "menu_demo",
    srcs = ["menu_demo.cpp"],
    deps = [
        "//core",
        "//layout",
        "//metal",
        "//platform/mac:mac",
    ],
)

cc_binary(
    name = "ime_hello",
    srcs = ["ime_hello.cpp"],
    deps = [
        "//core",
        "//layout",
        "//metal",
        "//platform/mac:mac",
    ],
)
```

- [ ] **Step 2: Commit**

```bash
git add examples/BUILD.bazel
git commit -m "feat: add examples/BUILD.bazel"
```

### Task 9: Delete CMake files and verify Bazel build

**Files:**
- Delete: `CMakeLists.txt`, `CMakePresets.json`
- Delete: `tests/unit/CMakeLists.txt`, `tests/golden/CMakeLists.txt`, `examples/CMakeLists.txt`

- [ ] **Step 1: Delete CMake files**

```bash
git rm CMakeLists.txt CMakePresets.json
git rm tests/unit/CMakeLists.txt tests/golden/CMakeLists.txt examples/CMakeLists.txt
```

- [ ] **Step 2: Build all libraries with Bazel**

Run: `bazel build //...`
Expected: All 6 library targets build successfully.

- [ ] **Step 3: Run all tests with Bazel**

Run: `bazel test //...`
Expected: All 19 tests pass.

- [ ] **Step 4: Build and verify one example**

Run: `bazel run //examples:hello`
Expected: Window opens with "Hello GUI" title. Close window.

- [ ] **Step 5: Commit**

```bash
git commit -m "migrate: delete CMake files, project now builds with Bazel 9"
```

### Task 10: Final verification

- [ ] **Step 1: Clean Bazel output and rebuild from scratch**

```bash
bazel clean
bazel build //...
```
Expected: All targets build from clean state.

- [ ] **Step 2: Run full test suite**

Run: `bazel test //... --test_output=errors`
Expected: All tests pass with no failures.

- [ ] **Step 3: Verify no CMake artifacts remain**

Run: `find . -name "CMakeLists.txt" -not -path './.git/*' -not -path './.claude/*'`
Expected: No results.

- [ ] **Step 4: Remove CMake build directory**

```bash
rm -rf build/
```
Expected: Clean removal.

---

## Verification Checklist

Before considering migration complete:

- [ ] `bazel build //...` succeeds from clean state
- [ ] `bazel test //...` — all 19 tests pass
- [ ] `bazel run //examples:hello` — window appears
- [ ] No CMakeLists.txt files remain in the project
- [ ] `.gitignore` includes `bazel-*`
- [ ] `build/` directory removed
