# Text Editing: Clipboard, Undo/Redo, and Event Pipeline

Extend the text editing system with clipboard (copy/cut/paste), undo/redo history, and complete the event pipeline wiring to connect menu actions and keyboard shortcuts to these operations.

## Overview

The text editing infrastructure already exists — TextRenderObject handles cursor, selection, IME composition, and basic editing commands. This spec adds clipboard integration, an undo/redo stack, and wires menu actions and keyboard shortcuts end-to-end.

## Clipboard

### Cross-Platform Abstraction

Pure abstract class in `core/clipboard.hpp`:

```cpp
class Clipboard {
public:
    virtual ~Clipboard() = default;
    virtual std::string getText() = 0;
    virtual void setText(const std::string& utf8) = 0;
};
```

### macOS Implementation

`platform/mac/mac_clipboard.mm` wraps `NSPasteboard` (general pasteboard). Created and owned by App, injected into the active TextInputHost.

### TextRenderObject Integration

New `EditingCommand` entries: `copy`, `cut`, `paste`.

- `copy` — get selected text, call `clipboard->setText()`
- `cut` — get selected text, call `clipboard->setText()`, then delete selection
- `paste` — call `clipboard->getText()`, insert at cursor (replacing selection if any)

Operations that have no selection are no-ops (copy/cut with no selection does nothing).

## Undo/Redo

### UndoStack

`core/undo_stack.hpp` — a command-pattern stack with 200-entry depth limit.

```cpp
struct UndoEntry {
    size_t cursor_before;
    size_t cursor_after;
    std::string text_before;  // text that was replaced (for undo)
    std::string text_after;   // text that replaced it (for redo)
    size_t range_start;
    size_t range_end;         // in original text (before edit)
};

class UndoStack {
public:
    void push(UndoEntry entry);
    bool undo(TextRenderObject* target);
    bool redo(TextRenderObject* target);
private:
    std::vector<UndoEntry> undo_stack_;
    std::vector<UndoEntry> redo_stack_;
};
```

### Integration

TextRenderObject pushes an UndoEntry before every mutating operation: `insertText`, `deleteBackward`, `deleteForward`, `deleteRange`, `insertNewline`. After the operation completes, the entry is finalized with `text_after` and `cursor_after`.

`undo()` swaps text_before ↔ text_after in-place, restores the cursor, and pushes the inverse entry onto the redo stack. `redo()` does the reverse.

Redo stack is cleared when a new non-undo/redo edit occurs (standard UX).

Interaction with clipboard: cut pushes an undo entry for the deletion only. paste pushes an undo entry for the insertion only.

New `EditingCommand` entries: `undo`, `redo`.

## Event Pipeline Wiring

### doCommandBySelector additions

In `platform/mac/mac_window.mm` MetalView, add selector cases:

| Selector | EditingCommand |
|----------|---------------|
| `copy:` | `copy` |
| `cut:` | `cut` |
| `paste:` | `paste` |
| `undo:` | `undo` |
| `redo:` | `redo` |

### Edit menu additions

| Menu Item | Action ID | Key |
|-----------|-----------|-----|
| Undo | `edit.undo` | Cmd+Z |
| Redo | `edit.redo` | Cmd+Shift+Z |
| Cut | `edit.cut` | Cmd+X |

All routed to `MenuActionTarget::active_text`.

### TextRenderObject eventHandler

TextRenderObject's event handler already exists and processes events. It must handle the `edit.copy`, `edit.paste`, `edit.cut`, `edit.undo`, `edit.redo` menu actions and map them to the corresponding `performEditingCommand` calls.

## Service Injection Pattern

TextInputHost gains two nullable pointers:

```cpp
Clipboard* clipboard = nullptr;
UndoStack* undo_stack = nullptr;
```

App sets these on the active host during focus activation (alongside the existing `requestFrame` wiring). TextRenderObject uses them to perform clipboard and undo operations. If the pointer is null (no service injected), the operation is silently skipped — this makes testing trivial (pass mock/null objects).

## Testing

- **UndoStack unit tests**: push, undo, redo, redo-stack-clearing on new edit, depth limit
- **Clipboard tests** (macOS only): integration test with NSPasteboard
- **TextRenderObject tests**: verify undo/redo restores text and cursor correctly; verify copy/cut/paste flows via mock clipboard
- **Menu routing test**: verify edit.copy/edit.paste reach the active text host

## File Changes

| File | Action |
|------|--------|
| `core/clipboard.hpp` | Create — Clipboard abstract class |
| `core/undo_stack.hpp` | Create — UndoEntry, UndoStack |
| `core/undo_stack.cpp` | Create — undo/redo implementation |
| `core/text_input_host.hpp` | Modify — add `clipboard`, `undo_stack` pointers; add `copy`/`cut`/`paste`/`undo`/`redo` EditingCommands |
| `layout/text.cpp` | Modify — push undo entries; handle new EditingCommands; eventHandler handles menu actions |
| `core/app.cpp` | Modify — inject clipboard and undo_stack on focus activation |
| `platform/mac/mac_clipboard.mm` | Create — NSPasteboard wrapper |
| `platform/mac/mac_window.mm` | Modify — doCommandBySelector additions |

## Dependencies

- macOS `AppKit.framework` for NSPasteboard (already linked)
- No new external dependencies
