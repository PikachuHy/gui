# TextInputView — Declarative Editable Text

> **Goal:** Make the existing text editing subsystem (TextRenderObject, IME, undo, clipboard, editing commands) accessible from the declarative ViewTree API.

**Architecture:** Add a `TextInputView` value type to the `ViewNode` variant alongside `TextView`. Both map to `TextRenderObject` — the only difference is that `TextInputView` carries an `onTextChanged` callback, wired through `ViewTree::onTextChanged`, so the app receives text mutations.

**Tech Stack:** Existing codebase — core types, ViewNode variant, defaultFactory/Updater, TextRenderObject, reconciler.

---

## Background

`TextRenderObject` (in `layout/text.hpp`) already implements a full editable text field:
- Cursor movement (arrows, start/end of line)
- Selection (shift+arrow, select all)
- Deletion (backspace, delete, delete selection)
- IME composition (marked text, candidate windows, insert/replace)
- Undo/redo via UndoStack
- Cut/copy/paste via Clipboard
- Menu-driven editing commands
- Blinking cursor paint, selection highlight, marked-text underline

But there is no `TextInputView` in the `ViewNode` variant. The only text node is `TextView`:
```cpp
struct TextView {
    std::string content;   // read-only display text
    float font_size = 14;
    Color color = Color::black();
};
```

The `text_input_demo.cpp` works around this by manually constructing a `ViewTree` with a `TextView` node and hand-wiring `onTextChanged`. This is fragile — no type-level distinction between display text and editable text, and `setText` guards against IME clobbering but the intent is implicit.

## Design

### 1. TextInputView value type (`core/view.hpp`)

```cpp
struct TextInputView {
    std::string text;
    float font_size = 14;
    Color color = Color::black();
};
```

Added to the `ViewNode` variant immediately after `TextView`:

```cpp
using ViewNode = std::variant<
    PaddingView, AlignView, RowView, ColumnView, StackView,
    FixedSizeView, ExpandView, TextView, TextInputView, ScrollView,
    ButtonView, CheckboxView, SliderView
>;
```

### 2. Factory function (`core/view.hpp` + `core/view.cpp`)

```cpp
ViewTree make_text_input(std::string text, float font_size = 14,
                         Color color = Color::black(),
                         std::function<void(const std::string&)> onTextChanged = {});
```

Implementation:
```cpp
ViewTree make_text_input(std::string text, float font_size, Color color,
                         std::function<void(const std::string&)> onTextChanged) {
    ViewTree tree;
    tree.node = TextInputView{std::move(text), font_size, color};
    tree.onTextChanged = std::move(onTextChanged);
    return tree;
}
```

### 3. Factory/Updater (`layout/factory.cpp`)

`defaultFactory`: create `TextRenderObject(text, font_size, color)` — identical to `TextView` handling.

`defaultUpdater`: update `text`, `font_size`, `color` — identical to `TextView` handling.

Both use the same `TextRenderObject` constructor and setters. No new RenderObject class.

### 4. Reconciler behavior (no changes needed)

`TextRenderObject::setText()` already has the correct guards:
- Text unchanged and no selection/marked text → no-op
- Marked text (IME composition) in progress → skip overwrite
- Text genuinely changed → update, clamp cursor, clear selection

The reconciler does not need to know about `onTextChanged` — it's set on the `ViewTree` and copied to the new `ViewTree` by the reconciler during reconciliation (it reuses the `onTextChanged` from the new tree).

## API Usage

Before (manual workaround):
```cpp
ViewTree input_field;
input_field.node = TextView{input_text, 24, Color{0.1f, 0.3f, 0.8f, 1}};
input_field.onTextChanged = [&](const std::string& t) {
    input_text = t;
};
```

After:
```cpp
auto input_field = make_text_input(input_text, 24, Color{0.1f, 0.3f, 0.8f, 1},
    [&](const std::string& t) { input_text = t; });
```

## Files Changed

| File | Change |
|------|--------|
| `core/view.hpp` | Add `TextInputView` struct, add to `ViewNode` variant, declare `make_text_input()` |
| `core/view.cpp` | Implement `make_text_input()` |
| `layout/factory.cpp` | Handle `TextInputView` in `defaultFactory` and `defaultUpdater` |
| `tests/unit/layout/text_input_test.cpp` | Add test for declarative path: `make_text_input` → reconcile → type → onTextChanged fires |
| `examples/text_input_demo.cpp` | Replace manual ViewTree construction with `make_text_input()` |

## Test Plan

1. `make_text_input("hello")` creates ViewTree with `TextInputView` node and `onTextChanged` set
2. `defaultFactory` creates `TextRenderObject` from `TextInputView`
3. `defaultUpdater` updates text/font_size/color on reconcile
4. After typing into a factory-created `TextRenderObject`, `onTextChanged` fires with new text
5. Existing unit tests (cursor, selection, UTF-8, delete, IME) continue to pass
6. Existing golden test continues to pass
