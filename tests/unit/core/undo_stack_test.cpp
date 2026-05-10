#include "undo_stack.hpp"
#include "text.hpp"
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
