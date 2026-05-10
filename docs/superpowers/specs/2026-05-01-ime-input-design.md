# IME Input Design

Full inline IME text composition with marked text and candidate window, rendered directly in Metal via `NSTextInputClient` protocol.

## Architecture

```
Key event → Metal NSView (NSTextInputClient)
  → interpretKeyEvents → protocol methods
  → TextInputHost (core/) → RenderTree read/modify
  → Marked text + cursor rendered via MetalPainter
```

The Metal-backed NSView conforms to `NSTextInputClient`. It delegates all text operations to a `TextInputHost` pointer on the active `TextRenderObject`. Focus is managed via hitTest + `onFocus()`/`onBlur()` on `RenderObject`.

## TextInputHost Protocol (core/)

Interface between Cocoa text input system and the render tree:

```cpp
class TextInputHost {
public:
    virtual std::string text() const = 0;
    virtual std::pair<size_t, size_t> selectionRange() const = 0;
    virtual Rect characterRect(size_t byte_offset) const = 0;
    virtual void insertText(const std::string& utf8,
                            std::optional<std::pair<size_t, size_t>> replacement_range) = 0;
    virtual void setMarkedText(const std::string& utf8,
                               std::pair<size_t, size_t> selected_range,
                               std::optional<std::pair<size_t, size_t>> replacement_range) = 0;
    virtual void unmarkText() = 0;
    virtual bool hasMarkedText() const = 0;
    virtual std::string markedText() const = 0;
    virtual std::pair<size_t, size_t> markedRange() const = 0;
};
```

`TextRenderObject` implements `TextInputHost`. It stores `originalText_` (committed) and `markedText_` (composition in progress). `text()` returns the combined string. `characterRect()` uses `CTLineGetOffsetForStringIndex` to compute screen-space rect for candidate window placement.

## NSTextInputClient Protocol

The Metal NSView (subclass) conforms to `NSTextInputClient`. Key methods:

| Method | Behavior |
|--------|----------|
| `insertText:replacementRange:` | Commits finalized text via `TextInputHost::insertText` |
| `setMarkedText:selectedRange:replacementRange:` | Sets preedit text via `TextInputHost::setMarkedText`, triggers repaint |
| `unmarkText` | Cancels composition via `TextInputHost::unmarkText` |
| `attributedSubstringForProposedRange:actualRange:` | Returns existing text (for inline conversion) |
| `firstRectForCharacterRange:actualRange:` | Returns screen rect via `TextInputHost::characterRect` for candidate window |
| `hasMarkedText` / `markedRange` / `selectedRange` | Delegates to `TextInputHost` |

The view does not store text — it asks TextInputHost for everything.

## Focus Management

- `RenderObject` gets optional `textInputHost()` returning `nullptr` by default. `TextRenderObject` overrides to return `this`.
- Mouse-down hits a text field → `onFocus()` (sets `activeInputHost_`). Click elsewhere → `onBlur()` (clears it).
- `App` exposes `activeTextInputHost()` for the NSView to read.
- `keyDown:` calls `[self interpretKeyEvents:@[event]]` — IME intercepts keystrokes for composition.

## Marked Text Rendering

- `Painter::drawMarkedTextUnderline(Rect, Color)` — renders a 2px-thick rect via batched Metal pipeline.
- `TextRenderObject::paint()` draws a 1px cursor rect at insertion point (from `CTLineGetOffsetForStringIndex`), blinking at 500ms via frame callback.
- Marked text is rendered as standard `drawText` with an additional underline overlay.

## Non-IME Keyboard Events

The NSView forwards non-composition keys (arrows, escape, backspace when not composing) to the app event handler via `keyDown:` → existing event pipeline. `acceptsFirstResponder` returns YES.
