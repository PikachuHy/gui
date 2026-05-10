# TextInputView Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the existing TextRenderObject text-editing subsystem accessible from the declarative ViewTree API via a new `TextInputView` variant type.

**Architecture:** Add `TextInputView` value type to the `ViewNode` variant alongside `TextView`. Both map to the same `TextRenderObject` class — the only difference is `TextInputView` wires `onTextChanged` through `ViewTree::onTextChanged` so the app receives text mutations. No new RenderObject subclass needed.

**Tech Stack:** C++23, existing codebase (core types, ViewNode variant, defaultFactory/Updater, TextRenderObject, reconciler).

---

### Task 1: Add TextInputView to ViewNode variant

**Files:**
- Modify: `core/view.hpp`

- [ ] **Step 1: Add TextInputView struct after TextView**

Insert after the `TextView` struct (after the `};` closing TextView):

```cpp
struct TextInputView {
    std::string text;
    float font_size = 14;
    Color color = Color::black();
};
```

- [ ] **Step 2: Add TextInputView to the ViewNode variant**

Add `TextInputView,` after `TextView,` in the `using ViewNode = std::variant<...>` declaration:

```cpp
using ViewNode = std::variant<
    PaddingView,
    AlignView,
    RowView,
    ColumnView,
    StackView,
    FixedSizeView,
    ExpandView,
    TextView,
    TextInputView,
    ScrollView,
    ButtonView,
    CheckboxView,
    SliderView
>;
```

- [ ] **Step 3: Declare make_text_input() factory function**

Add after `make_text()` declaration:

```cpp
ViewTree make_text_input(std::string text, float font_size = 14,
                         Color color = Color::black(),
                         std::function<void(const std::string&)> onTextChanged = {});
```

The `<functional>` header is already included for `Event::EventHandler`, so the `std::function` parameter compiles without new includes.

- [ ] **Step 4: Verify the header compiles**

Run: `bazel build //core`
Expected: PASS (header-only change, core has no .cpp dependencies on view.hpp changes)

- [ ] **Step 5: Commit**

```bash
git add core/view.hpp
git commit -m "feat: add TextInputView to ViewNode variant"
```

---

### Task 2: Implement make_text_input() factory

**Files:**
- Modify: `core/view.cpp`

- [ ] **Step 1: Add make_text_input() implementation**

Insert after `make_text()` implementation:

```cpp
ViewTree make_text_input(std::string text, float font_size, Color color,
                         std::function<void(const std::string&)> onTextChanged) {
    ViewTree tree;
    tree.node = TextInputView{std::move(text), font_size, color};
    tree.onTextChanged = std::move(onTextChanged);
    return tree;
}
```

- [ ] **Step 2: Build core**

Run: `bazel build //core`
Expected: PASS

- [ ] **Step 3: Commit**

```bash
git add core/view.cpp
git commit -m "feat: implement make_text_input() factory"
```

---

### Task 3: Wire TextInputView in defaultFactory/defaultUpdater

**Files:**
- Modify: `layout/factory.cpp`

- [ ] **Step 1: Handle TextInputView in defaultFactory**

In the `defaultFactory` function, add a branch for `TextInputView` after the `TextView` branch:

```cpp
        } else if constexpr (std::is_same_v<T, TextInputView>) {
            return std::make_unique<TextRenderObject>(v.text, v.font_size, v.color);
```

This goes inside the `std::visit` lambda, after the `TextView` branch (which currently creates `TextRenderObject(v.content, v.font_size, v.color)`) and before the `ScrollView` branch.

- [ ] **Step 2: Handle TextInputView in defaultUpdater**

In the `defaultUpdater` function, add a branch for `TextInputView` after the `TextView` branch:

```cpp
        } else if constexpr (std::is_same_v<T, TextInputView>) {
            auto& t = static_cast<TextRenderObject&>(ro);
            t.setText(v.text);
            t.setFontSize(v.font_size);
            t.setColor(v.color);
```

This goes inside the `std::visit` lambda, after the `TextView` updater branch and before the `ScrollView` branch.

- [ ] **Step 3: Build layout**

Run: `bazel build //layout`
Expected: PASS

- [ ] **Step 4: Commit**

```bash
git add layout/factory.cpp
git commit -m "feat: wire TextInputView in defaultFactory/defaultUpdater"
```

---

### Task 4: Add declarative-path test

**Files:**
- Modify: `tests/unit/layout/text_input_test.cpp`

- [ ] **Step 1: Add test for declarative text input path**

Add to the end of `main()`, before the final `std::printf` and `return`:

```cpp
    // ─── Declarative path: make_text_input → factory → type → onTextChanged ──
    {
        std::string captured_text;
        bool callback_fired = false;

        auto tree = make_text_input("initial", 16, Color::blue(),
            [&](const std::string& t) {
                captured_text = t;
                callback_fired = true;
            });

        // Verify ViewTree structure
        assert(std::holds_alternative<TextInputView>(tree.node));
        auto& tiv = std::get<TextInputView>(tree.node);
        assert(tiv.text == "initial");
        assert(tiv.font_size == 16);
        assert(tiv.color == Color::blue());
        assert(tree.onTextChanged != nullptr);

        // Verify factory creates TextRenderObject
        auto ro = defaultFactory(tree.node);
        assert(ro != nullptr);

        // Layout it
        ro->layout(Constraints{0, 400, 0, 100});

        // Wire onTextChanged from ViewTree to TextRenderObject
        auto* host = ro->textInputHost();
        assert(host != nullptr);
        host->onTextChanged = tree.onTextChanged;

        // Simulate typing via editing command
        host->performEditingCommand(EditingCommand::moveToStartOfLine);
        host->insertText("x", std::nullopt);

        assert(callback_fired);
        assert(captured_text == "xinitial");

        // Verify updater updates text on reconcile
        TextInputView updated_view{"updated", 20, Color::red()};
        ViewNode updated_node = updated_view;
        defaultUpdater(*ro, updated_node);

        // After updater sets text, the RenderObject should reflect it
        assert(host->text() == "updated");
    }
```

This test exercises the full declarative path:
1. `make_text_input()` creates correct ViewTree
2. `defaultFactory` produces a `TextRenderObject`
3. `onTextChanged` fires when text is modified via `insertText`
4. `defaultUpdater` updates the RenderObject from a new ViewNode

- [ ] **Step 2: Build and run the test to confirm it fails (or succeeds)**

Run: `bazel test //tests/unit:text_input`
Expected: PASS (all assertions hold)

- [ ] **Step 3: Commit**

```bash
git add tests/unit/layout/text_input_test.cpp
git commit -m "test: add declarative-path test for TextInputView"
```

---

### Task 5: Update text_input_demo to use make_text_input()

**Files:**
- Modify: `examples/text_input_demo.cpp`

- [ ] **Step 1: Replace manual ViewTree construction with make_text_input()**

Replace:
```cpp
        ViewTree input_field;
        input_field.node = TextView{input_text, 24, Color{0.1f, 0.3f, 0.8f, 1}};
        input_field.onTextChanged = [&](const std::string& t) {
            input_text = t;
        };
```

With:
```cpp
        auto input_field = make_text_input(input_text, 24, Color{0.1f, 0.3f, 0.8f, 1},
            [&](const std::string& t) { input_text = t; });
```

And update the `children` list to use `input_field` directly (it's already a `ViewTree`):

```cpp
        return make_padding(EdgeInsets{40, 20, 40, 20}, {
            make_column({
                make_text("TextInput Demo", 16, Color{0.5f, 0.5f, 0.5f, 1}),
                make_fixed_size({0, 12}),
                input_field,
                make_fixed_size({0, 8}),
                make_text("Type, use arrows, backspace, delete, shift+arrows, Cmd+A",
                          12, Color{0.6f, 0.6f, 0.6f, 1}),
            })
        });
```

The `make_text()` lines for headers are unchanged since `make_text()` already exists and works.

- [ ] **Step 2: Build the example**

Run: `bazel build //examples:text_input_demo`
Expected: PASS

- [ ] **Step 3: Commit**

```bash
git add examples/text_input_demo.cpp
git commit -m "refactor: use make_text_input() in text_input_demo"
```

---

### Task 6: Final verification

- [ ] **Step 1: Build all targets**

Run: `bazel build //...`
Expected: All targets compile successfully

- [ ] **Step 2: Run all tests**

Run: `bazel test //...`
Expected: All 22 tests pass, including the new declarative text_input assertion

- [ ] **Step 3: Commit any final cleanup if needed**

No changes expected if all tasks above complete cleanly.
