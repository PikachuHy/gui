# Clipboard, Undo/Redo, and Event Pipeline — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add clipboard (copy/cut/paste), undo/redo history, and wire menu/keyboard shortcuts end-to-end for the text editing system.

**Architecture:** Clipboard and UndoStack are standalone classes injected into TextInputHost via nullable pointers. TextRenderObject uses them for clipboard operations and undo tracking. Menu actions (`edit.copy`, `edit.paste`, `edit.cut`, `edit.undo`, `edit.redo`) route through the event pipeline to TextRenderObject's event handler. Keyboard shortcuts fire via `doCommandBySelector:` in the Mac NSView.

**Tech Stack:** C++26, AppKit.framework (NSPasteboard), existing core/text_input_host.hpp, layout/text.hpp/cpp

---

### Task 1: Clipboard abstraction and macOS implementation

**Files:**
- Create: `core/clipboard.hpp`
- Create: `platform/mac/mac_clipboard.hpp`
- Create: `platform/mac/mac_clipboard.mm`

- [ ] **Step 1: Write core/clipboard.hpp**

```cpp
#pragma once
#include <string>

namespace gui {

class Clipboard {
public:
    virtual ~Clipboard() = default;
    virtual std::string getText() = 0;
    virtual void setText(const std::string& utf8) = 0;
};

} // namespace gui
```

- [ ] **Step 2: Write platform/mac/mac_clipboard.hpp**

```cpp
#pragma once
#include "core/clipboard.hpp"

namespace gui::platform {

class MacClipboard : public Clipboard {
public:
    std::string getText() override;
    void setText(const std::string& utf8) override;
};

} // namespace gui::platform
```

- [ ] **Step 3: Write platform/mac/mac_clipboard.mm**

```objc++
#include "platform/mac/mac_clipboard.hpp"
#import <AppKit/NSPasteboard.h>

namespace gui::platform {

std::string MacClipboard::getText() {
    NSPasteboard* pb = [NSPasteboard generalPasteboard];
    NSString* str = [pb stringForType:NSPasteboardTypeString];
    return str ? [str UTF8String] : "";
}

void MacClipboard::setText(const std::string& utf8) {
    NSPasteboard* pb = [NSPasteboard generalPasteboard];
    [pb clearContents];
    [pb setString:[NSString stringWithUTF8String:utf8.c_str()]
          forType:NSPasteboardTypeString];
}

} // namespace gui::platform
```

- [ ] **Step 4: Update CMakeLists.txt** — add `platform/mac/mac_clipboard.mm` to `gui_platform_mac` sources

- [ ] **Step 5: Build**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_platform_mac`
Expected: Compiles without errors.

- [ ] **Step 6: Commit**

```bash
git add core/clipboard.hpp platform/mac/mac_clipboard.hpp platform/mac/mac_clipboard.mm CMakeLists.txt
git commit -m "feat: add Clipboard abstraction and macOS NSPasteboard implementation"
```

### Task 2: UndoStack

**Files:**
- Create: `core/undo_stack.hpp`
- Create: `core/undo_stack.cpp`

- [ ] **Step 1: Write core/undo_stack.hpp**

```cpp
#pragma once
#include <string>
#include <vector>
#include <cstddef>

namespace gui {

class TextRenderObject;

struct UndoEntry {
    size_t cursor_before = 0;
    size_t cursor_after = 0;
    std::string text_before;
    std::string text_after;
    size_t range_start = 0;
    size_t range_end = 0;
};

class UndoStack {
public:
    static constexpr size_t kMaxDepth = 200;

    void push(UndoEntry entry);

    // Apply undo/redo to the given TextRenderObject.
    // Returns true if an operation was applied.
    bool undo(TextRenderObject* target);
    bool redo(TextRenderObject* target);

    bool canUndo() const { return !undo_stack_.empty(); }
    bool canRedo() const { return !redo_stack_.empty(); }

    // Clear redo stack (called when a new non-undo/redo edit occurs)
    void clearRedo();

private:
    std::vector<UndoEntry> undo_stack_;
    std::vector<UndoEntry> redo_stack_;
};

} // namespace gui
```

- [ ] **Step 2: Write core/undo_stack.cpp**

```cpp
#include "core/undo_stack.hpp"
#include "layout/text.hpp"

namespace gui {

void UndoStack::push(UndoEntry entry) {
    undo_stack_.push_back(std::move(entry));
    if (undo_stack_.size() > kMaxDepth) {
        undo_stack_.erase(undo_stack_.begin());
    }
}

void UndoStack::clearRedo() {
    redo_stack_.clear();
}

bool UndoStack::undo(TextRenderObject* target) {
    if (undo_stack_.empty() || !target) return false;

    UndoEntry entry = std::move(undo_stack_.back());
    undo_stack_.pop_back();

    // Swap: restore text_before at range_start..range_end
    std::string current_text = target->text();
    if (entry.range_start + entry.text_after.size() <= current_text.size()) {
        // Verify the text_after matches what's currently there
        std::string actual = current_text.substr(entry.range_start, entry.text_after.size());
        if (actual == entry.text_after) {
            target->replaceTextRange(entry.range_start,
                                     entry.range_start + entry.text_after.size(),
                                     entry.text_before);
            target->setCursorPosition(entry.cursor_before);
        }
    }

    // Push inverse onto redo stack
    UndoEntry inverse;
    inverse.cursor_before = target->text().size() > 0 ? target->text().size() : 0;
    inverse.cursor_after = entry.cursor_before;
    inverse.text_before = entry.text_before;
    inverse.text_after = entry.text_after;
    inverse.range_start = entry.range_start;
    inverse.range_end = entry.range_start + entry.text_before.size();
    redo_stack_.push_back(std::move(inverse));

    return true;
}

bool UndoStack::redo(TextRenderObject* target) {
    if (redo_stack_.empty() || !target) return false;

    UndoEntry entry = std::move(redo_stack_.back());
    redo_stack_.pop_back();

    std::string current_text = target->text();
    if (entry.range_start + entry.text_after.size() <= current_text.size()) {
        std::string actual = current_text.substr(entry.range_start, entry.text_after.size());
        if (actual == entry.text_after) {
            target->replaceTextRange(entry.range_start,
                                     entry.range_start + entry.text_after.size(),
                                     entry.text_before);
            target->setCursorPosition(entry.cursor_before);
        }
    }

    // Push inverse onto undo stack
    UndoEntry inverse;
    inverse.cursor_before = target->text().size() > 0 ? target->text().size() : 0;
    inverse.cursor_after = entry.cursor_before;
    inverse.text_before = entry.text_before;
    inverse.text_after = entry.text_after;
    inverse.range_start = entry.range_start;
    inverse.range_end = entry.range_start + entry.text_before.size();
    undo_stack_.push_back(std::move(inverse));

    return true;
}

} // namespace gui
```

Note: `replaceTextRange` and `setCursorPosition` are new methods to add to TextRenderObject in Task 4. They exist here in the undo logic; Task 4 will create them.

- [ ] **Step 3: Verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_core`
Expected: Compiles without errors.

- [ ] **Step 4: Commit**

```bash
git add core/undo_stack.hpp core/undo_stack.cpp
git commit -m "feat: add UndoStack with undo/redo support"
```

### Task 3: Extend EditingCommand enum and TextInputHost interface

**Files:**
- Modify: `core/text_input_host.hpp`

- [ ] **Step 1: Update EditingCommand enum in core/text_input_host.hpp**

Replace the existing enum definition (lines 11-25) with:

```cpp
enum class EditingCommand {
    moveLeft,
    moveRight,
    moveUp,
    moveDown,
    moveToStartOfLine,
    moveToEndOfLine,
    selectLeft,
    selectRight,
    selectAll,
    deleteBackward,
    deleteForward,
    insertNewline,
    cancel,
    copy,
    cut,
    paste,
    undo,
    redo,
};
```

- [ ] **Step 2: Add service pointers to TextInputHost**

After `requestFrame` (line 39), add:

```cpp
// Services injected by App. Null means not supported.
class Clipboard* clipboard = nullptr;
class UndoStack* undo_stack = nullptr;
```

Add forward declarations at the top of the file (before the `namespace gui` block or inside it):

```cpp
class Clipboard;
class UndoStack;
```

- [ ] **Step 3: Verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja`
Expected: Compiles. Any switch on EditingCommand without the new values will produce warnings — that's expected and will be fixed in Task 4.

- [ ] **Step 4: Commit**

```bash
git add core/text_input_host.hpp
git commit -m "feat: add clipboard/undo/redo EditingCommands and service pointers to TextInputHost"
```

### Task 4: Wire TextRenderObject — undo, clipboard, event handler

**Files:**
- Modify: `layout/text.hpp`
- Modify: `layout/text.cpp`

- [ ] **Step 1: Add new method declarations to layout/text.hpp**

Add to the public section of TextRenderObject (after `performEditingCommand`):

```cpp
// Undo/clipboard support: directly mutate text range
void replaceTextRange(size_t start, size_t end, const std::string& replacement);
void setCursorPosition(size_t pos);
std::string selectedText() const;
```

Add to the private section:

```cpp
// Push an undo entry before mutation, finalize after
void pushUndoEntry(const std::string& text_after, size_t cursor_after);
UndoEntry pending_undo_;
bool has_pending_undo_ = false;
```

- [ ] **Step 2: Add constructor wiring in layout/text.cpp**

In the constructor, after the existing member initializers, add event handler setup:

```cpp
TextRenderObject::TextRenderObject(std::string text, float font_size, Color color)
    : text_(std::move(text)), font_size_(font_size), color_(color)
{
    cursor_pos_ = text_.size();
    selection_anchor_ = cursor_pos_;
    marked_start_ = text_.size();

    // Handle menu-driven edit actions
    setEventHandler([this](const Event& e) {
        if (e.type == EventType::menuAction) {
            if (e.menu_action == "edit.copy")      performEditingCommand(EditingCommand::copy);
            else if (e.menu_action == "edit.cut")  performEditingCommand(EditingCommand::cut);
            else if (e.menu_action == "edit.paste") performEditingCommand(EditingCommand::paste);
            else if (e.menu_action == "edit.undo") performEditingCommand(EditingCommand::undo);
            else if (e.menu_action == "edit.redo") performEditingCommand(EditingCommand::redo);
            else if (e.menu_action == "edit.select_all") performEditingCommand(EditingCommand::selectAll);
        }
    });
}
```

Add `#include "core/event.hpp"` to the includes at the top.

- [ ] **Step 3: Add undo helper methods in layout/text.cpp**

```cpp
void TextRenderObject::pushUndoEntry(const std::string& text_after, size_t cursor_after) {
    if (!undo_stack) return;
    pending_undo_.cursor_before = cursor_pos_;
    pending_undo_.cursor_after = cursor_after;
    pending_undo_.text_before.clear();  // filled in by caller before mutation
    pending_undo_.text_after = text_after;
    pending_undo_.range_start = 0;
    pending_undo_.range_end = 0;
    has_pending_undo_ = true;
}

void TextRenderObject::replaceTextRange(size_t start, size_t end, const std::string& replacement) {
    if (start > text_.size()) start = text_.size();
    if (end > text_.size()) end = text_.size();
    text_.replace(start, end - start, replacement);
    markNeedsLayout();
    if (onTextChanged) onTextChanged(text_);
}

void TextRenderObject::setCursorPosition(size_t pos) {
    cursor_pos_ = std::min(pos, text_.size());
    selection_anchor_ = cursor_pos_;
    has_selection_ = false;
}

std::string TextRenderObject::selectedText() const {
    if (!has_selection_) return "";
    size_t start = std::min(selection_anchor_, cursor_pos_);
    size_t end = std::max(selection_anchor_, cursor_pos_);
    return text_.substr(start, end - start);
}
```

- [ ] **Step 4: Instrument mutating methods with undo entries**

In `insertText`, before the mutation (before line 137):

```cpp
    // Record undo entry
    if (undo_stack) {
        size_t del_start = cursor_pos_;
        size_t del_end = cursor_pos_;
        std::string old_text;
        if (has_selection_) {
            del_start = std::min(selection_anchor_, cursor_pos_);
            del_end   = std::max(selection_anchor_, cursor_pos_);
            old_text = text_.substr(del_start, del_end - del_start);
        } else if (!marked_text_.empty()) {
            del_start = marked_start_;
            del_end   = marked_start_ + marked_text_.size();
            old_text = text_.substr(del_start, del_end - del_start);
        }
        UndoEntry entry;
        entry.cursor_before = cursor_pos_;
        entry.text_before = old_text;
        entry.text_after = utf8;
        entry.range_start = del_start;
        entry.range_end = del_end;
        undo_stack->push(entry);
        undo_stack->clearRedo();
    }
```

In `deleteBackward`, before the mutation (before the early return at line 260):

```cpp
    if (undo_stack) {
        size_t del_start, del_end;
        std::string old_text;
        if (has_selection_) {
            del_start = std::min(selection_anchor_, cursor_pos_);
            del_end   = std::max(selection_anchor_, cursor_pos_);
        } else {
            del_start = prevCharOffset(cursor_pos_);
            del_end   = cursor_pos_;
        }
        old_text = text_.substr(del_start, del_end - del_start);
        UndoEntry entry;
        entry.cursor_before = cursor_pos_;
        entry.text_before = old_text;
        entry.text_after = "";
        entry.range_start = del_start;
        entry.range_end = del_end;
        undo_stack->push(entry);
        undo_stack->clearRedo();
    }
```

In `deleteForward`, similarly (before the early return at line 273):

```cpp
    if (undo_stack) {
        size_t del_start, del_end;
        std::string old_text;
        if (has_selection_) {
            del_start = std::min(selection_anchor_, cursor_pos_);
            del_end   = std::max(selection_anchor_, cursor_pos_);
        } else {
            del_start = cursor_pos_;
            del_end   = nextCharOffset(cursor_pos_);
        }
        old_text = text_.substr(del_start, del_end - del_start);
        UndoEntry entry;
        entry.cursor_before = cursor_pos_;
        entry.text_before = old_text;
        entry.text_after = "";
        entry.range_start = del_start;
        entry.range_end = del_end;
        undo_stack->push(entry);
        undo_stack->clearRedo();
    }
```

In `insertNewline`, before the mutation (before line 280):

```cpp
    if (undo_stack) {
        size_t del_start, del_end;
        std::string old_text;
        if (has_selection_) {
            del_start = std::min(selection_anchor_, cursor_pos_);
            del_end   = std::max(selection_anchor_, cursor_pos_);
            old_text = text_.substr(del_start, del_end - del_start);
        } else {
            del_start = cursor_pos_;
            del_end   = cursor_pos_;
        }
        UndoEntry entry;
        entry.cursor_before = cursor_pos_;
        entry.text_before = old_text;
        entry.text_after = "\n";
        entry.range_start = del_start;
        entry.range_end = del_end;
        undo_stack->push(entry);
        undo_stack->clearRedo();
    }
```

- [ ] **Step 5: Add new EditingCommand cases to performEditingCommand**

Add after the `case EditingCommand::cancel:` line (line 312):

```cpp
        case EditingCommand::copy: {
            auto sel = selectedText();
            if (!sel.empty() && clipboard) {
                clipboard->setText(sel);
            }
            break;
        }
        case EditingCommand::cut: {
            auto sel = selectedText();
            if (!sel.empty() && clipboard) {
                clipboard->setText(sel);
                deleteRange(selection_anchor_, cursor_pos_);
            }
            break;
        }
        case EditingCommand::paste:
            if (clipboard) {
                std::string to_paste = clipboard->getText();
                if (!to_paste.empty()) {
                    insertText(to_paste, std::nullopt);
                }
            }
            break;
        case EditingCommand::undo:
            if (undo_stack) {
                undo_stack->undo(this);
                markNeedsLayout();
            }
            break;
        case EditingCommand::redo:
            if (undo_stack) {
                undo_stack->redo(this);
                markNeedsLayout();
            }
            break;
```

- [ ] **Step 6: Write tests/unit/core/undo_stack_test.cpp**

```cpp
#include "core/undo_stack.hpp"
#include "layout/text.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Test: push + undo restores text
    {
        gui::TextRenderObject text("hello world", 14);
        gui::UndoStack stack;

        gui::UndoEntry entry;
        entry.cursor_before = 5;
        entry.cursor_after = 6;
        entry.text_before = "";
        entry.text_after = "x";
        entry.range_start = 5;
        entry.range_end = 5;
        stack.push(entry);

        text.replaceTextRange(5, 5, "x");
        text.setCursorPosition(6);

        assert(text.text() == "hellox world");

        bool ok = stack.undo(&text);
        assert(ok);
        assert(text.text() == "hello world");
        assert(stack.canRedo());
    }

    // Test: redo restores the edit
    {
        gui::TextRenderObject text("abc", 14);
        gui::UndoStack stack;

        gui::UndoEntry entry{0, 3, "abc", "xyz", 0, 3};
        stack.push(entry);

        text.replaceTextRange(0, 3, "xyz");
        text.setCursorPosition(3);

        stack.undo(&text);
        assert(text.text() == "abc");

        stack.redo(&text);
        assert(text.text() == "xyz");
    }

    // Test: clearRedo on new edit
    {
        gui::TextRenderObject text("hello", 14);
        gui::UndoStack stack;

        gui::UndoEntry e1{0, 1, "", "h", 0, 0};
        stack.push(e1);

        stack.undo(&text);
        assert(stack.canRedo());

        stack.clearRedo();
        assert(!stack.canRedo());
    }

    std::printf("All UndoStack tests passed!\n");
    return 0;
}
```

Update `tests/unit/CMakeLists.txt`: add `add_gui_test(undo_stack_test)` at the end.

- [ ] **Step 7: Build**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja`
Expected: Compiles.

- [ ] **Step 8: Run all tests**

Run: `cd build/debug && ctest -V`
Expected: All existing tests + undo_stack_test pass.

- [ ] **Step 9: Commit**

```bash
git add layout/text.hpp layout/text.cpp
git commit -m "feat: wire TextRenderObject with undo tracking, clipboard ops, and menu event handler"
```

### Task 5: Wire doCommandBySelector and Edit menu

**Files:**
- Modify: `platform/mac/mac_window.mm`

- [ ] **Step 1: Add clipboard/undo selectors to doCommandBySelector**

In `platform/mac/mac_window.mm`, in the `doCommandBySelector:` method (around line 218), add after the last `else if` block and before the `else { return; }`:

```objc
    else if (selector == @selector(copy:))  { cmd = Cmd::copy; }
    else if (selector == @selector(cut:))   { cmd = Cmd::cut; }
    else if (selector == @selector(paste:)) { cmd = Cmd::paste; }
    else if (selector == @selector(undo:))  { cmd = Cmd::undo; }
    else if (selector == @selector(redo:))  { cmd = Cmd::redo; }
```

- [ ] **Step 2: Build**

Run: `cd build/debug && ninja gui_platform_mac`
Expected: Compiles.

- [ ] **Step 3: Commit**

```bash
git add platform/mac/mac_window.mm
git commit -m "feat: wire copy/cut/paste/undo/redo selectors in doCommandBySelector"
```

### Task 6: Inject clipboard and undo services in App

**Files:**
- Modify: `core/app.cpp`

- [ ] **Step 1: Add service injection to focus activation in core/app.cpp**

After the existing `if (new_host)` block in `processEvents` (around line 198), add clipboard and undo stack injection. The exact location is after `new_host->requestFrame = [this]() { requestFrame(); };` (around line 201).

Add:

```cpp
                        if (new_host) {
                            // ... existing code: new_ro->onFocus(), requestFrame, setTextInputHost ...
                        }
```

In the constructor's auto-focus section (around line 78), after `host->requestFrame = [this]() { requestFrame(); };`, add clipboard and undo stack setup:

```cpp
    if (host) {
        // ...existing focus code...
        // Inject clipboard and undo services
        static platform::MacClipboard s_clipboard;
        host->clipboard = &s_clipboard;
        static UndoStack s_undo_stack;
        host->undo_stack = &s_undo_stack;
    }
```

Also add the includes at the top of app.cpp:

```cpp
#include "core/undo_stack.hpp"
#include "platform/mac/mac_clipboard.hpp"
```

- [ ] **Step 2: Build**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja`
Expected: Compiles and links.

- [ ] **Step 3: Commit**

```bash
git add core/app.cpp
git commit -m "feat: inject clipboard and undo stack services into active TextInputHost"
```

### Task 7: Add Undo/Redo/Cut to Edit menu in examples

**Files:**
- Modify: `examples/menu_demo.cpp` (as reference)
- Modify: `examples/text_input_demo.cpp`

- [ ] **Step 1: Update text_input_demo.cpp Edit menu**

The demo already has an Edit menu with Copy/Paste/Select All. Add Undo, Redo, and Cut:

In the Edit menu section, change:

```cpp
        {"Edit", {}, MenuActionTarget::application, "", false, false, {
            MenuItem{"Copy", "edit.copy", MenuActionTarget::active_text, "c", true},
            MenuItem{"Paste", "edit.paste", MenuActionTarget::active_text, "v", true},
            MenuItem{},  // separator
            MenuItem{"Select All", "edit.select_all", MenuActionTarget::focused, "a", true},
        }},
```

To:

```cpp
        {"Edit", {}, MenuActionTarget::application, "", false, false, {
            MenuItem{"Undo", "edit.undo", MenuActionTarget::active_text, "z", true},
            MenuItem{"Redo", "edit.redo", MenuActionTarget::active_text, "z", true, true},  // Cmd+Shift+Z
            MenuItem{},  // separator
            MenuItem{"Cut", "edit.cut", MenuActionTarget::active_text, "x", true},
            MenuItem{"Copy", "edit.copy", MenuActionTarget::active_text, "c", true},
            MenuItem{"Paste", "edit.paste", MenuActionTarget::active_text, "v", true},
            MenuItem{},  // separator
            MenuItem{"Select All", "edit.select_all", MenuActionTarget::focused, "a", true},
        }},
```

- [ ] **Step 2: Build and run demo**

Run: `cd build/debug && ninja && ./examples/text_input_demo`
Expected: Window appears. Edit menu has Undo/Cut/Redo. Cmd+Z undoes. Cmd+C copies. Cmd+V pastes.

- [ ] **Step 3: Run all tests**

Run: `cd build/debug && ctest -V`
Expected: All tests pass.

- [ ] **Step 4: Commit**

```bash
git add examples/text_input_demo.cpp
git commit -m "feat: add Undo/Redo/Cut to Edit menu in text input demo"
```

---

## Verification Checklist

- [ ] `ctest -V` — all tests pass (including undo_stack_test and existing text input tests)
- [ ] `./examples/text_input_demo` — Edit menu has Undo, Redo, Cut, Copy, Paste, Select All
- [ ] Cmd+Z undoes text edits
- [ ] Cmd+Shift+Z redoes
- [ ] Cmd+C copies selected text
- [ ] Cmd+X cuts selected text
- [ ] Cmd+V pastes clipboard text
- [ ] Undo then type — redo stack cleared (new edit discards redo history)
- [ ] No compiler warnings with `-Wall -Wextra -Wpedantic`
