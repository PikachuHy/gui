#include "undo_stack.hpp"
#include "text.hpp"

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
    inverse.cursor_before = entry.cursor_after;
    inverse.cursor_after = entry.cursor_before;
    inverse.text_before = entry.text_after;
    inverse.text_after = entry.text_before;
    inverse.range_start = entry.range_start;
    inverse.range_end = entry.range_start + entry.text_after.size();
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
    inverse.cursor_before = entry.cursor_after;
    inverse.cursor_after = entry.cursor_before;
    inverse.text_before = entry.text_after;
    inverse.text_after = entry.text_before;
    inverse.range_start = entry.range_start;
    inverse.range_end = entry.range_start + entry.text_after.size();
    undo_stack_.push_back(std::move(inverse));

    return true;
}

} // namespace gui
