#pragma once
#include "types.hpp"
#include <string>
#include <optional>
#include <functional>

namespace gui {

class RenderObject;
class Clipboard;
class UndoStack;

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

class TextInputHost {
public:
    virtual ~TextInputHost() = default;

    // The associated RenderObject (for focus/blur calls)
    virtual RenderObject* renderObject() { return nullptr; }

    // Called when IME commits text. App uses this to update its ViewTree state.
    std::function<void(const std::string&)> onTextChanged;

    // Called when IME modifies text (setMarkedText, insertText, unmarkText).
    // Triggers a frame request so the render tree repaints.
    std::function<void()> requestFrame;

    // Services injected by App. Null means not supported.
    Clipboard* clipboard = nullptr;
    UndoStack* undo_stack = nullptr;

    // Full current text (committed + marked)
    virtual std::string text() const = 0;

    // Selection range in UTF-8 byte offsets
    virtual std::pair<size_t, size_t> selectionRange() const = 0;

    // Screen-space rect for candidate window placement at byte offset
    virtual Rect characterRect(size_t byte_offset) const = 0;

    // IME commits finalized text
    virtual void insertText(const std::string& utf8,
                            std::optional<std::pair<size_t, size_t>> replacement_range) = 0;

    // IME sets preedit (marked) text
    virtual void setMarkedText(const std::string& utf8,
                               std::pair<size_t, size_t> selected_range,
                               std::optional<std::pair<size_t, size_t>> replacement_range) = 0;

    // Cancel composition
    virtual void unmarkText() = 0;

    virtual bool hasMarkedText() const = 0;
    virtual std::string markedText() const = 0;
    virtual std::pair<size_t, size_t> markedRange() const = 0;

    // Handle editing commands from keyboard. Returns true if handled.
    virtual bool performEditingCommand(EditingCommand cmd) = 0;

    // Editing state save/restore for reconciler cursor preservation
    struct EditingState {
        std::string text;
        size_t cursor_pos = 0;
        bool has_selection = false;
        size_t selection_anchor = 0;
    };
    virtual EditingState saveEditingState() const { return {text().size() > 0 ? text() : "", 0, false, 0}; }
    virtual void restoreEditingState(const EditingState&) {}
};

} // namespace gui
