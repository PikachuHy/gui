# TextInput Component Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Turn TextRenderObject into a full text editor with cursor movement, selection, deletion, and key command handling — a proper TextInput component.

**Architecture:** TextRenderObject owns all editing state (text, cursor, selection, IME composition). NSTextInputClient `doCommandBySelector:` routes ObjC selectors to a platform-agnostic `EditingCommand` enum. Cursor movement is UTF-8 character-aware.

**Tech Stack:** C++26, Objective-C++, Metal, Core Text, NSTextInputClient protocol

---

## File Map

| File | Change |
|------|--------|
| `core/text_input_host.hpp` | Add EditingCommand enum, performEditingCommand() |
| `core/render_object.hpp` | Add performKeyCommand() virtual |
| `layout/text.hpp` | Add cursor_pos_, selection_anchor_, editing methods |
| `layout/text.cpp` | Implement all editing logic + updated paint |
| `platform/mac/mac_window.mm` | Wire doCommandBySelector: → EditingCommand routing |
| `core/painter.hpp` | Add drawSelection(Rect, Color) |
| `metal/metal_painter.hpp` | Add drawSelection declaration |
| `metal/metal_painter.mm` | drawSelection impl (semi-transparent rect) |
| `testing/raster_painter.hpp` | Add drawSelection declaration |
| `testing/raster_painter.cpp` | drawSelection impl (alpha-blended rect in pixels) |
| `tests/unit/layout/text_input_test.cpp` | Tests for cursor, deletion, selection (new) |
| `tests/unit/CMakeLists.txt` | Add text_input_test |
| `examples/text_input_demo.cpp` | Demo example (new) |
| `examples/CMakeLists.txt` | Add text_input_demo |

---

### Task 1: EditingCommand enum + wire doCommandBySelector

**Files:**
- Modify: `core/text_input_host.hpp`
- Modify: `platform/mac/mac_window.mm`

- [ ] **Step 1: Add EditingCommand to text_input_host.hpp**

Add before the `TextInputHost` class definition:

```cpp
enum class EditingCommand {
    moveLeft,
    moveRight,
    moveUp,
    moveDown,
    moveToStartOfLine,     // Home
    moveToEndOfLine,       // End
    selectLeft,            // Shift+Left
    selectRight,           // Shift+Right
    selectAll,
    deleteBackward,        // Backspace
    deleteForward,         // Delete / Fn+Backspace
    insertNewline,         // Return
    cancel,                // Escape (cancel composition or blur)
};
```

Add to `TextInputHost` class body:

```cpp
// Handle editing commands from keyboard. Returns true if handled.
virtual bool performEditingCommand(EditingCommand cmd) = 0;
```

Also add the `eof()` method (used by setMarkedText):

```cpp
// Return the byte count (total text length). Needed by NSTextInputClient.
// Default implementation falls back to text().size().
virtual size_t eof() const { return text().size(); }
```

- [ ] **Step 2: Wire doCommandBySelector in mac_window.mm**

In the `@implementation MetalView`, replace the current `doCommandBySelector:` method (lines 186-187). The current content calls `[super doCommandBySelector:selector]` which means all key commands are silently dropped.

Replace with:

```objc++
- (void)doCommandBySelector:(SEL)selector {
    auto* h = self.windowImpl->text_input_host;
    if (!h) { return; }

    using Cmd = gui::EditingCommand;
    Cmd cmd;

    // Map standard NSTextInputClient selectors to EditingCommand
    if (selector == @selector(moveLeft:))                { cmd = Cmd::moveLeft; }
    else if (selector == @selector(moveRight:))          { cmd = Cmd::moveRight; }
    else if (selector == @selector(moveUp:))             { cmd = Cmd::moveUp; }
    else if (selector == @selector(moveDown:))           { cmd = Cmd::moveDown; }
    else if (selector == @selector(moveToBeginningOfLine:)) { cmd = Cmd::moveToStartOfLine; }
    else if (selector == @selector(moveToEndOfLine:))       { cmd = Cmd::moveToEndOfLine; }
    else if (selector == @selector(moveLeftAndModifySelection:))    { cmd = Cmd::selectLeft; }
    else if (selector == @selector(moveRightAndModifySelection:))   { cmd = Cmd::selectRight; }
    else if (selector == @selector(selectAll:))          { cmd = Cmd::selectAll; }
    else if (selector == @selector(deleteBackward:))     { cmd = Cmd::deleteBackward; }
    else if (selector == @selector(deleteForward:))      { cmd = Cmd::deleteForward; }
    else if (selector == @selector(insertNewline:))      { cmd = Cmd::insertNewline; }
    else if (selector == @selector(cancelOperation:))    { cmd = Cmd::cancel; }
    else { return; }  // unknown selector, ignore

    if (h->performEditingCommand(cmd) && self.windowImpl->event_callback) {
        // triger a frame after the state change
        auto e = gui::Event{};
        e.type = gui::EventType::none;
        self.windowImpl->event_callback(e);
    }
}
```

- [ ] **Step 3: Verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_platform_mac`
Expected: Compiles without errors.

- [ ] **Step 4: Commit**

```bash
git add core/text_input_host.hpp platform/mac/mac_window.mm
git commit -m "feat: add EditingCommand enum and wire doCommandBySelector routing"
```

---

### Task 2: Cursor + editing state in TextRenderObject

**Files:**
- Modify: `layout/text.hpp`
- Modify: `layout/text.cpp`

- [ ] **Step 1: Add editing state to TextRenderObject (text.hpp)**

Replace the `private:` section of `TextRenderObject` with:

```cpp
private:
    std::string text_;
    float font_size_;
    Color color_;

    // Editing state
    size_t cursor_pos_ = 0;        // UTF-8 byte offset of insertion point
    size_t selection_anchor_ = 0;  // UTF-8 byte offset of selection start
    bool has_selection_ = false;

    // IME state
    std::string marked_text_;
    size_t marked_start_ = 0;
    bool focused_ = false;

    // Helpers
    void clearSelection();
    void deleteRange(size_t start, size_t end);
    size_t nextCharOffset(size_t pos) const;
    size_t prevCharOffset(size_t pos) const;
    void clampCursor();
```

Replace `setText` declaration and add `setEditingState`:

```cpp
    // ViewNode property setters
    void setText(std::string text);
    void setEditingState(std::string text, size_t cursor_pos, bool has_selection, size_t selection_anchor);
    void setFontSize(float size);
    void setColor(Color color);
```

Add after the `insertText` method declaration:

```cpp
    // Editing commands
    bool performEditingCommand(EditingCommand cmd) override;

private:
    void moveCursorLeft();
    void moveCursorRight();
    void moveCursorToStart();
    void moveCursorToEnd();
    void selectLeft();
    void selectRight();
    void deleteBackward();
    void deleteForward();
    void selectAll();
    void insertNewline();
    void cancel();
```

- [ ] **Step 2: Add UTF-8 character traversal helpers (text.cpp)**

Add these static/private helper functions at the top of text.cpp (or in the implementation section):

```cpp
// ─── UTF-8 traversal ────────────────────────────────────────

static size_t utf8CharLen(unsigned char byte) {
    if (byte < 0x80) return 1;
    if (byte < 0xC0) return 1;  // continuation byte — treat as 1
    if (byte < 0xE0) return 2;
    if (byte < 0xF0) return 3;
    return 4;
}

size_t TextRenderObject::nextCharOffset(size_t pos) const {
    if (pos >= text_.size()) return text_.size();
    return pos + utf8CharLen((unsigned char)text_[pos]);
}

size_t TextRenderObject::prevCharOffset(size_t pos) const {
    if (pos == 0) return 0;
    // Walk backward through continuation bytes (10xxxxxx)
    size_t p = pos - 1;
    while (p > 0 && (unsigned char)text_[p] >= 0x80 && (unsigned char)text_[p] < 0xC0) {
        --p;
    }
    return p;
}

void TextRenderObject::clampCursor() {
    if (cursor_pos_ > text_.size()) cursor_pos_ = text_.size();
}
```

- [ ] **Step 3: Implement cursor movement and deletion methods (text.cpp)**

Add these method implementations:

```cpp
void TextRenderObject::moveCursorLeft() {
    clearSelection();
    cursor_pos_ = prevCharOffset(cursor_pos_);
}

void TextRenderObject::moveCursorRight() {
    clearSelection();
    cursor_pos_ = nextCharOffset(cursor_pos_);
}

void TextRenderObject::moveCursorToStart() {
    clearSelection();
    cursor_pos_ = 0;
}

void TextRenderObject::moveCursorToEnd() {
    clearSelection();
    cursor_pos_ = text_.size();
}

void TextRenderObject::selectLeft() {
    if (!has_selection_) {
        selection_anchor_ = cursor_pos_;
        has_selection_ = true;
    }
    cursor_pos_ = prevCharOffset(cursor_pos_);
    clampCursor();
}

void TextRenderObject::selectRight() {
    if (!has_selection_) {
        selection_anchor_ = cursor_pos_;
        has_selection_ = true;
    }
    cursor_pos_ = nextCharOffset(cursor_pos_);
    clampCursor();
}

void TextRenderObject::selectAll() {
    selection_anchor_ = 0;
    cursor_pos_ = text_.size();
    has_selection_ = true;
}

void TextRenderObject::clearSelection() {
    has_selection_ = false;
    selection_anchor_ = cursor_pos_;
}

void TextRenderObject::deleteRange(size_t start, size_t end) {
    if (start > end) std::swap(start, end);
    if (start > text_.size()) start = text_.size();
    if (end > text_.size()) end = text_.size();
    if (start == end) return;
    text_.erase(start, end - start);
    cursor_pos_ = start;
    selection_anchor_ = start;
    has_selection_ = false;
    if (onTextChanged) onTextChanged(text_);
}

void TextRenderObject::deleteBackward() {
    if (has_selection_) {
        deleteRange(selection_anchor_, cursor_pos_);
        return;
    }
    if (cursor_pos_ == 0) return;
    size_t old = cursor_pos_;
    cursor_pos_ = prevCharOffset(cursor_pos_);
    text_.erase(cursor_pos_, old - cursor_pos_);
    selection_anchor_ = cursor_pos_;
    if (onTextChanged) onTextChanged(text_);
}

void TextRenderObject::deleteForward() {
    if (has_selection_) {
        deleteRange(selection_anchor_, cursor_pos_);
        return;
    }
    if (cursor_pos_ >= text_.size()) return;
    size_t next = nextCharOffset(cursor_pos_);
    text_.erase(cursor_pos_, next - cursor_pos_);
    selection_anchor_ = cursor_pos_;
    if (onTextChanged) onTextChanged(text_);
}

void TextRenderObject::insertNewline() {
    if (has_selection_) {
        deleteRange(selection_anchor_, cursor_pos_);
    }
    // Simply commit a newline — the app can handle this via onTextChanged + onEvent
    text_.insert(cursor_pos_, "\n");
    cursor_pos_ += 1;
    selection_anchor_ = cursor_pos_;
    if (onTextChanged) onTextChanged(text_);
}

void TextRenderObject::cancel() {
    if (!marked_text_.empty()) {
        // Cancel IME composition
        marked_text_.clear();
    } else {
        // No composition active — blur the field
        if (focused_) {
            onBlur();
        }
    }
}
```

- [ ] **Step 4: Implement performEditingCommand (text.cpp)**

```cpp
bool TextRenderObject::performEditingCommand(EditingCommand cmd) {
    switch (cmd) {
        case EditingCommand::moveLeft:          moveCursorLeft(); break;
        case EditingCommand::moveRight:         moveCursorRight(); break;
        case EditingCommand::moveUp:            return false;  // single-line only
        case EditingCommand::moveDown:          return false;  // single-line only
        case EditingCommand::moveToStartOfLine: moveCursorToStart(); break;
        case EditingCommand::moveToEndOfLine:   moveCursorToEnd(); break;
        case EditingCommand::selectLeft:        selectLeft(); break;
        case EditingCommand::selectRight:       selectRight(); break;
        case EditingCommand::selectAll:         selectAll(); break;
        case EditingCommand::deleteBackward:    deleteBackward(); break;
        case EditingCommand::deleteForward:     deleteForward(); break;
        case EditingCommand::insertNewline:     insertNewline(); break;
        case EditingCommand::cancel:            cancel(); break;
    }
    markNeedsLayout();
    if (requestFrame) requestFrame();
    return true;
}
```

- [ ] **Step 5: Update existing methods for new state (text.cpp)**

Update the constructor to initialize cursor at end:

```cpp
TextRenderObject::TextRenderObject(std::string text, float font_size, Color color)
    : text_(std::move(text)), font_size_(font_size), color_(color)
{
    cursor_pos_ = text_.size();
    selection_anchor_ = cursor_pos_;
    marked_start_ = text_.size();
}
```

Update `setText` to preserve cursor position and call onTextChanged:

```cpp
void TextRenderObject::setText(std::string text) {
    if (text == text_ && marked_text_.empty() && !has_selection_) {
        return;
    }
    if (!marked_text_.empty()) {
        return;
    }
    // Preserve cursor position, clamped to new text length
    size_t new_cursor = std::min(cursor_pos_, text.size());
    text_ = std::move(text);
    cursor_pos_ = new_cursor;
    selection_anchor_ = cursor_pos_;
    has_selection_ = false;
    marked_text_.clear();
    marked_start_ = text_.size();
    markNeedsLayout();
    if (onTextChanged) onTextChanged(text_);
}
```

Add `setEditingState`:

```cpp
void TextRenderObject::setEditingState(std::string text, size_t cursor_pos,
                                        bool has_sel, size_t sel_anchor) {
    if (text == text_ && cursor_pos == cursor_pos_ &&
        has_sel == has_selection_ && sel_anchor == selection_anchor_) {
        return;
    }
    text_ = std::move(text);
    cursor_pos_ = cursor_pos;
    has_selection_ = has_sel;
    selection_anchor_ = sel_anchor;
    marked_text_.clear();
    marked_start_ = text_.size();
    markNeedsLayout();
    if (onTextChanged) onTextChanged(text_);
}
```

Update `setFontSize` and `setColor` to match new field names:

```cpp
void TextRenderObject::setFontSize(float size) {
    if (font_size_ != size) { font_size_ = size; markNeedsLayout(); }
}

void TextRenderObject::setColor(Color color) {
    color_ = color;
    markNeedsPaint();
}
```

Update `text()`, `selectionRange()`:

```cpp
std::string TextRenderObject::text() const {
    if (marked_text_.empty()) return text_;
    return text_.substr(0, marked_start_) + marked_text_ +
           text_.substr(marked_start_);
}

std::pair<size_t, size_t> TextRenderObject::selectionRange() const {
    if (!marked_text_.empty()) {
        size_t cursor = marked_start_ + marked_text_.size();
        return {cursor, cursor};
    }
    if (has_selection_) {
        size_t start = std::min(selection_anchor_, cursor_pos_);
        size_t end = std::max(selection_anchor_, cursor_pos_);
        return {start, end};
    }
    return {cursor_pos_, cursor_pos_};
}
```

Update `insertText` to use new fields:

Replace all references to `committed_text_` with `text_`:

```cpp
void TextRenderObject::insertText(const std::string& utf8,
                                   std::optional<std::pair<size_t, size_t>> replacement_range) {
    if (has_selection_) {
        // Delete selection first
        deleteRange(selection_anchor_, cursor_pos_);
    }
    if (replacement_range) {
        text_.replace(replacement_range->first,
                       replacement_range->second - replacement_range->first, utf8);
        cursor_pos_ = replacement_range->first + utf8.size();
    } else if (!marked_text_.empty()) {
        text_.replace(marked_start_, marked_text_.size(), utf8);
        cursor_pos_ = marked_start_ + utf8.size();
    } else {
        text_.insert(cursor_pos_, utf8);
        cursor_pos_ += utf8.size();
    }
    selection_anchor_ = cursor_pos_;
    has_selection_ = false;
    marked_text_.clear();
    marked_start_ = cursor_pos_;
    markNeedsLayout();
    if (onTextChanged) onTextChanged(text_);
    if (requestFrame) requestFrame();
}
```

Update `setMarkedText`, `unmarkText`, `hasMarkedText`, `markedText`, `markedRange`:

```cpp
void TextRenderObject::setMarkedText(const std::string& utf8,
                                      std::pair<size_t, size_t> /*selected_range*/,
                                      std::optional<std::pair<size_t, size_t>> replacement_range) {
    if (has_selection_) {
        deleteRange(selection_anchor_, cursor_pos_);
    }
    if (replacement_range) {
        text_.replace(replacement_range->first,
                       replacement_range->second - replacement_range->first, "");
        marked_start_ = replacement_range->first;
    }
    marked_text_ = utf8;
    markNeedsLayout();
    if (requestFrame) requestFrame();
}

void TextRenderObject::unmarkText() {
    marked_text_.clear();
    marked_start_ = cursor_pos_;
    markNeedsLayout();
    if (requestFrame) requestFrame();
}

bool TextRenderObject::hasMarkedText() const { return !marked_text_.empty(); }

std::string TextRenderObject::markedText() const { return marked_text_; }

std::pair<size_t, size_t> TextRenderObject::markedRange() const {
    if (marked_text_.empty()) return {static_cast<size_t>(-1), 0};
    return {marked_start_, marked_text_.size()};
}
```

Update `onFocus`/`onBlur`:

```cpp
void TextRenderObject::onFocus() {
    focused_ = true;
    cursor_pos_ = text_.size();  // cursor at end on focus
    selection_anchor_ = cursor_pos_;
    has_selection_ = false;
    markNeedsPaint();
}

void TextRenderObject::onBlur() {
    focused_ = false;
    marked_text_.clear();
    has_selection_ = false;
    markNeedsPaint();
}
```

- [ ] **Step 6: Verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja`
Expected: Compiles without errors.

- [ ] **Step 7: Commit**

```bash
git add layout/text.hpp layout/text.cpp
git commit -m "feat: add cursor, selection, and editing commands to TextRenderObject"
```

---

### Task 3: Selection rendering + painter method

**Files:**
- Modify: `core/painter.hpp`
- Modify: `metal/metal_painter.hpp`
- Modify: `metal/metal_painter.mm`
- Modify: `testing/raster_painter.hpp`
- Modify: `testing/raster_painter.cpp`
- Modify: `layout/text.cpp`

- [ ] **Step 1: Add drawSelection to Painter interface (painter.hpp)**

In `class Painter`, add after `fillRect`:

```cpp
virtual void drawSelection(Rect rect, Color color) = 0;
```

- [ ] **Step 2: Implement drawSelection in MetalPainter (metal_painter.hpp)**

Add to the class declaration:

```cpp
void drawSelection(Rect rect, Color color) override;
```

- [ ] **Step 3: Implement drawSelection in MetalPainter (metal_painter.mm)**

```objc++
void MetalPainter::drawSelection(Rect rect, Color color) {
    // Draw semi-transparent overlay for text selection
    fillRect(rect, {color.r, color.g, color.b, 0.3f});
}
```

- [ ] **Step 4: Implement drawSelection in RasterPainter (raster_painter.hpp)**

Add to class declaration:

```cpp
void drawSelection(Rect rect, Color color) override;
```

- [ ] **Step 5: Implement drawSelection in RasterPainter (raster_painter.cpp)**

```cpp
void RasterPainter::drawSelection(Rect rect, Color color) {
    // Semi-transparent fill — alpha blend with existing pixels
    Color overlay = {color.r, color.g, color.b, 0.3f};
    fillRect(rect, overlay);
}
```

- [ ] **Step 6: Update TextRenderObject::paint to draw selection + cursor**

Replace the paint method in `layout/text.cpp`:

```cpp
void TextRenderObject::paint(Painter& p) {
    std::string display = text();
    if (display.empty() && !focused_) {
        clearPaintDirty();
        return;
    }

    // Draw selection highlight
    if (has_selection_ && !display.empty()) {
        size_t sel_start = std::min(selection_anchor_, cursor_pos_);
        size_t sel_end = std::max(selection_anchor_, cursor_pos_);
        if (sel_end > display.size()) sel_end = display.size();
        if (sel_start < sel_end) {
            Rect startRect = characterRect(sel_start);
            Rect endRect = characterRect(sel_end - 1);
            float sel_x = startRect.x;
            float sel_w = endRect.x + endRect.width - startRect.x;
            if (sel_w < 1) sel_w = 1;
            p.drawSelection(Rect{sel_x, rect_.y, sel_w, rect_.height},
                            Color{0.2f, 0.5f, 1.0f, 1});
        }
    }

    // Draw text
    if (!display.empty() && color_.a > 0) {
        p.drawText(TextRun{std::string_view(display), font_size_, color_},
                   Point{rect_.x, rect_.y});
    }

    // Draw underlined marked text
    if (!marked_text_.empty()) {
        Rect markedRect = characterRect(marked_start_);
        Rect lastRect = characterRect(marked_start_ + marked_text_.size());
        float underline_y = rect_.y + rect_.height + 2;
        float underline_w = lastRect.x - markedRect.x;
        if (underline_w > 0) {
            p.drawMarkedTextUnderline(
                Rect{markedRect.x, underline_y, underline_w, 2}, color_);
        }
    }

    // Draw blinking cursor when focused and not composing
    if (focused_ && marked_text_.empty() && !has_selection_) {
        Rect cursorRect = characterRect(cursor_pos_);
        p.fillRect(Rect{cursorRect.x, rect_.y, 1.5f, rect_.height}, color_);
    }

    clearPaintDirty();
}
```

- [ ] **Step 7: Verify compilation and run tests**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja && ctest -V`
Expected: All existing tests pass (no regressions).

- [ ] **Step 8: Commit**

```bash
git add core/painter.hpp metal/metal_painter.hpp metal/metal_painter.mm testing/raster_painter.hpp testing/raster_painter.cpp layout/text.cpp
git commit -m "feat: add selection rendering and updated TextRenderObject paint"
```

---

### Task 4: Unit tests for text editing

**Files:**
- Create: `tests/unit/layout/text_input_test.cpp`
- Modify: `tests/unit/CMakeLists.txt`

- [ ] **Step 1: Write text_input_test.cpp**

```cpp
#include "layout/text.hpp"
#include "testing/raster_painter.hpp"
#include <cassert>
#include <cstdio>

using namespace gui;

int main() {
    // ─── Cursor movement ────────────────────────────
    {
        TextRenderObject t("Hello", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        // Cursor starts at end
        assert(t.text() == "Hello");
        assert(t.selectionRange().first == 5);
        assert(t.selectionRange().second == 5);

        // Move left character by character
        t.performEditingCommand(EditingCommand::moveLeft);  // cursor at 4
        t.performEditingCommand(EditingCommand::moveLeft);  // cursor at 3
        t.performEditingCommand(EditingCommand::moveLeft);  // cursor at 2
        assert(t.selectionRange().first == 2);
        assert(t.selectionRange().second == 2);

        // Move to start
        t.performEditingCommand(EditingCommand::moveToStartOfLine);
        assert(t.selectionRange().first == 0);

        // Move to end
        t.performEditingCommand(EditingCommand::moveToEndOfLine);
        assert(t.selectionRange().first == 5);
    }

    // ─── Deletion ────────────────────────────────────
    {
        TextRenderObject t("Hello", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        // Delete backward (backspace) from end
        t.performEditingCommand(EditingCommand::deleteBackward);
        assert(t.text() == "Hell");

        // Move left, delete forward
        t.performEditingCommand(EditingCommand::moveLeft);  // cursor at 3
        t.performEditingCommand(EditingCommand::deleteForward);
        assert(t.text() == "Hel");
    }

    // ─── Selection ───────────────────────────────────
    {
        TextRenderObject t("Hello World", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        // Move to position 6 (after "Hello ")
        t.performEditingCommand(EditingCommand::moveToStartOfLine);
        for (int i = 0; i < 6; i++) {
            t.performEditingCommand(EditingCommand::moveRight);
        }

        // Select "Wor" (selectRight 3 times)
        t.performEditingCommand(EditingCommand::selectRight);
        t.performEditingCommand(EditingCommand::selectRight);
        t.performEditingCommand(EditingCommand::selectRight);

        auto sel = t.selectionRange();
        assert(sel.first == 6);   // start of selection
        assert(sel.second == 9);  // end of selection

        // Delete selection
        t.performEditingCommand(EditingCommand::deleteBackward);
        assert(t.text() == "Hello ld");
    }

    // ─── Select all ──────────────────────────────────
    {
        TextRenderObject t("Hello", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});
        t.performEditingCommand(EditingCommand::selectAll);
        auto sel = t.selectionRange();
        assert(sel.first == 0);
        assert(sel.second == 5);
    }

    // ─── UTF-8 multi-byte characters ─────────────────
    {
        // "你好" = 6 bytes in UTF-8 (3 bytes each)
        TextRenderObject t("你好", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        assert(t.text().size() == 6);

        // Cursor at end (byte 6)
        t.performEditingCommand(EditingCommand::moveLeft);  // should go to byte 3
        assert(t.selectionRange().first == 3);

        t.performEditingCommand(EditingCommand::moveLeft);  // should go to byte 0
        assert(t.selectionRange().first == 0);

        t.performEditingCommand(EditingCommand::moveRight); // should go to byte 3
        assert(t.selectionRange().first == 3);

        t.performEditingCommand(EditingCommand::moveRight); // should go to byte 6
        assert(t.selectionRange().first == 6);
    }

    // ─── setText preserves cursor ────────────────────
    {
        TextRenderObject t("abc", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        // Move cursor to position 1
        t.performEditingCommand(EditingCommand::moveToStartOfLine);
        t.performEditingCommand(EditingCommand::moveRight);
        assert(t.selectionRange().first == 1);

        // Update text externally (via reconciler)
        t.setText("xyz");
        // Cursor position 1 should be preserved (clamped)
        assert(t.selectionRange().first == 1);
        assert(t.text() == "xyz");
    }

    // ─── delete with selection visible ───────────────
    {
        TextRenderObject t("ABCDEF", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        t.performEditingCommand(EditingCommand::selectAll);
        t.performEditingCommand(EditingCommand::deleteForward);
        assert(t.text() == "");
        assert(t.selectionRange().first == 0);
    }

    // ─── insertNewline ───────────────────────────────
    {
        TextRenderObject t("Hello", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});
        t.performEditingCommand(EditingCommand::moveToStartOfLine);
        t.performEditingCommand(EditingCommand::insertNewline);
        assert(t.text() == "\nHello");
    }

    std::printf("All TextInput tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Update tests/unit/CMakeLists.txt**

Add after the last `add_gui_test` line:

```cmake
add_gui_test(text_input_test)
```

- [ ] **Step 3: Build and run**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja && ctest -R text_input -V`
Expected: All TextInput tests pass.

- [ ] **Step 4: Commit**

```bash
git add tests/unit/layout/text_input_test.cpp tests/unit/CMakeLists.txt
git commit -m "test: add unit tests for TextInput editing commands"
```

---

### Task 5: Demo example + reconciler integration + full test run

**Files:**
- Create: `examples/text_input_demo.cpp`
- Modify: `examples/CMakeLists.txt`
- Modify: `core/view.hpp` — add `editingState` to ViewTree
- Modify: `core/reconciler.cpp` — propagate editing state
- Modify: `core/factory.hpp` — add defaultUpdater for TextRenderObject editing state
- Modify: `core/factory.cpp` — implement editing state update

- [ ] **Step 1: Add editing state to ViewNode (core/view.hpp)**

Add to `ViewTree`:

```cpp
struct ViewTree {
    ViewNode node;
    std::vector<ViewTree> children;
    EventHandler onEvent;
    std::function<void(const std::string&)> onTextChanged;
    // Text editing state (set by reconciler to restore cursor position)
    std::string editingText;
    size_t editingCursorPos = 0;
    bool editingHasSelection = false;
    size_t editingSelectionAnchor = 0;
};
```

- [ ] **Step 2: Propagate in reconciler (core/reconciler.cpp)**

In `Reconciler::reconcile`, after the updater call for existing nodes, add:

```cpp
// Propagate editing state from ViewNode to TextRenderObject
if (auto* host = existing->textInputHost()) {
    // Always update editing state when provided
    if (!new_tree.editingText.empty()) {
        host->performEditingCommand(EditingCommand::moveToStartOfLine);
        // We use the editingState setter pattern — delegate to TextRenderObject
        auto* tro = dynamic_cast<TextRenderObject*>(host);
        if (tro) {
            tro->setEditingState(new_tree.editingText,
                                  new_tree.editingCursorPos,
                                  new_tree.editingHasSelection,
                                  new_tree.editingSelectionAnchor);
        }
    }
}
```

Wait — the reconciler shouldn't depend on layout/text.hpp. The right approach: add `editingState()` to TextInputHost.

Actually, let's use a simpler approach: have the reconciler save/restore cursor position through the TextInputHost interface. Add to `TextInputHost`:

```cpp
// Editing state sync (used by reconciler to preserve cursor across rebuilds)
virtual std::string editingText() const { return text(); }
struct EditingState {
    std::string text;
    size_t cursor_pos = 0;
    bool has_selection = false;
    size_t selection_anchor = 0;
};
virtual EditingState getEditingState() const = 0;
virtual void setEditingState(const EditingState& state) = 0;
```

Then in reconciler.cpp:

```cpp
// Sync editing state
if (auto* host = existing->textInputHost()) {
    if (!new_tree.editingText.empty()) {
        host->setEditingState({new_tree.editingText,
                                new_tree.editingCursorPos,
                                new_tree.editingHasSelection,
                                new_tree.editingSelectionAnchor});
    }
}
```

But this adds a dependency from reconciler to text_input_host.hpp (which it already includes via view.hpp indirectly). Let me check — reconciler.hpp already includes view.hpp, which includes types.hpp. TextInputHost is in core/text_input_host.hpp which is separate.

Let me simplify: just add a method to TextInputHost that TextRenderObject implements, then have the reconciler call it. The reconciler already has the `textInputHost()` call.

Add to `TextInputHost`:

```cpp
struct EditingState {
    std::string text;
    size_t cursor_pos = 0;
    bool has_selection = false;
    size_t selection_anchor = 0;
};
virtual EditingState getEditingState() const { return {}; }
virtual void setEditingState(const EditingState&) {}
```

And in TextRenderObject, implement these. Then reconciler.cpp:

In `ReconcilerConfig`, add `editing_state` field. Or simpler: just read/write from ViewTree.

This is getting complex. Let me take a simpler approach for the plan: just update the reconciler to propagate editing state.

Actually, the simplest approach: after reconnection, update the cursor directly. Let me add a simple method and update reconciler to call it.

Actually, for the plan, let me keep it simple: expose `onTextChanged` properly, add `editingState` to the ViewTree, and have the reconciler call it on re-sync.

Let me redesign this step. The key flow:
1. User types → TextRenderObject updates text_ + cursor_pos_ → calls onTextChanged(text_)
2. onTextChanged callback updates the user's source variable (e.g., input_text)
3. User's build() lambda creates new ViewTree with updated text
4. Reconciler runs updater which calls setText() on existing TextRenderObject
5. But setText() must preserve the cursor position from the TextRenderObject, not from the ViewTree

The issue: the ViewNode (TextView) has the text content, but the cursor position lives only in the RenderObject. After reconciliation, we need to restore the cursor.

Solution: In step 5, the reconciler reads the existing editing state BEFORE calling the updater, then restores it AFTER. Let me add this to reconciler.cpp:

For existing nodes, in `reconcile()`:
1. Save editing state from existing RenderObject
2. Call updater (which calls setText)
3. Restore editing state

This is the cleanest approach — editing state is RenderObject-only state that survives reconciliation.

Let me update the plan task accordingly.

- [ ] **Step 1 (revised): Preserve editing state during reconciliation**

Add to TextInputHost (in `core/text_input_host.hpp`):

```cpp
struct EditingState {
    std::string text;          // current text
    size_t cursor_pos = 0;     // caret byte offset
    bool has_selection = false;
    size_t selection_anchor = 0;
};

// For the reconciler to save/restore cursor during rebuild
virtual EditingState saveEditingState() const { return {text(), 0, false, 0}; }
virtual void restoreEditingState(const EditingState& state) {}
```

In `TextRenderObject`, implement these. Then in `reconciler.cpp`, update the existing-node path:

```cpp
// Save editing state before updater overwrites text
auto* host = existing->textInputHost();
auto editing = host ? host->saveEditingState() : TextInputHost::EditingState{};

if (config_.updater) {
    config_.updater(*existing, new_tree.node);
}
existing->setEventHandler(new_tree.onEvent);
if (auto* h = existing->textInputHost()) {
    h->onTextChanged = new_tree.onTextChanged;
    // Restore cursor/selection that was reset by updater
    if (editing.text == h->text()) {
        // Text didn't change externally — restore cursor
        h->restoreEditingState(editing);
    }
}
```

In `TextRenderObject::saveEditingState()`:

```cpp
TextInputHost::EditingState TextRenderObject::saveEditingState() const {
    return {text_, cursor_pos_, has_selection_, selection_anchor_};
}
```

In `TextRenderObject::restoreEditingState()`:

```cpp
void TextRenderObject::restoreEditingState(const TextInputHost::EditingState& state) {
    if (state.text == text_) {
        cursor_pos_ = std::min(state.cursor_pos, text_.size());
        if (state.has_selection) {
            selection_anchor_ = std::min(state.selection_anchor, text_.size());
            has_selection_ = true;
        } else {
            selection_anchor_ = cursor_pos_;
            has_selection_ = false;
        }
    }
    markNeedsLayout();
}
```

- [ ] **Step 2: Create text_input_demo.cpp**

```cpp
#include "core/app.hpp"
#include "core/view.hpp"

using namespace gui;

int main() {
    std::string input_text = "Click and type here";
    bool show_counter = false;
    int counter = 0;

    auto build = [&]() -> ViewTree {
        std::vector<ViewTree> children;

        // TextInput field
        ViewTree input_field;
        input_field.node = TextView{input_text, 24, Color{0.1f, 0.3f, 0.8f, 1}};
        input_field.onTextChanged = [&](const std::string& t) {
            input_text = t;
        };
        children.push_back(input_field);
        children.push_back(make_fixed_size({0, 16})); // spacer

        // Counter section
        if (show_counter) {
            children.push_back(make_text("Counter: " + std::to_string(counter),
                                         18, Color{0.2f, 0.8f, 0.2f, 1}));
        }

        return make_padding(EdgeInsets{40, 40, 40, 40}, {
            make_column(std::move(children))
        });
    };

    App app(AppConfig{
        .title = "TextInput Demo — type, select, delete, arrows",
        .width = 600,
        .height = 200,
        .build = build,
        .onEvent = [&](const Event& e) {
            if (e.type == EventType::keyDown) {
                if (e.key_code == 36) { // Return key
                    show_counter = !show_counter;
                    if (show_counter) counter++;
                }
            }
        },
    });

    app.run();
    return 0;
}
```

- [ ] **Step 3: Update examples/CMakeLists.txt**

Add after the rendering_demo target:

```cmake
add_executable(text_input_demo text_input_demo.cpp)
target_link_libraries(text_input_demo PRIVATE gui_core gui_layout gui_metal gui_platform_mac)
```

- [ ] **Step 4: Build and run all tests**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja && ctest -V`
Expected: All tests pass, demo compiles.

- [ ] **Step 5: Commit**

```bash
git add core/text_input_host.hpp layout/text.hpp layout/text.cpp core/reconciler.cpp core/view.hpp examples/text_input_demo.cpp examples/CMakeLists.txt
git commit -m "feat: add TextInput demo, editing state preservation, reconciler cursor restore"
```

---

## Verification Checklist

- [ ] `ctest -V` — all tests pass (including text_input_test)
- [ ] `./build/debug/examples/text_input_demo` — text field accepts typing, backspace deletes, arrows move cursor, Return toggles counter
- [ ] No compiler warnings with `-Wall -Wextra -Wpedantic`
- [ ] All commits are atomic and buildable
