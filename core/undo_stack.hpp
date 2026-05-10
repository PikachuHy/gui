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
