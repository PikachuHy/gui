#pragma once
#include "render_object.hpp"
#include "text_input_host.hpp"
#include <string>

namespace gui {

class TextRenderObject : public LeafRenderObject, public TextInputHost {
public:
    TextRenderObject(std::string text = "", float font_size = 14, Color color = Color::black());

    // ViewNode property setters (called by reconciler updater)
    void setText(std::string text);
    void setFontSize(float size);
    void setColor(Color color);

    // RenderObject overrides
    void layout(Constraints c) override;
    void paint(Painter& p) override;
    TextInputHost* textInputHost() override { return this; }
    RenderObject* renderObject() override { return this; }
    void onFocus() override;
    void onBlur() override;

    // TextInputHost implementation
    std::string text() const override;
    std::pair<size_t, size_t> selectionRange() const override;
    Rect characterRect(size_t byte_offset) const override;
    void insertText(const std::string& utf8,
                    std::optional<std::pair<size_t, size_t>> replacement_range) override;
    void setMarkedText(const std::string& utf8,
                       std::pair<size_t, size_t> selected_range,
                       std::optional<std::pair<size_t, size_t>> replacement_range) override;
    void unmarkText() override;
    bool hasMarkedText() const override;
    std::string markedText() const override;
    std::pair<size_t, size_t> markedRange() const override;

    // Editing commands
    bool performEditingCommand(EditingCommand cmd) override;

    // Undo/clipboard support: directly mutate text range
    void replaceTextRange(size_t start, size_t end, const std::string& replacement);
    void setCursorPosition(size_t pos);
    std::string selectedText() const;

    TextInputHost::EditingState saveEditingState() const override;
    void restoreEditingState(const TextInputHost::EditingState& state) override;

private:
    std::string text_;
    float font_size_;
    Color color_;

    // Editing state
    size_t cursor_pos_ = 0;
    size_t selection_anchor_ = 0;
    bool has_selection_ = false;

    // IME state
    std::string marked_text_;
    size_t marked_start_ = 0;
    bool focused_ = false;

    // UTF-8 traversal
    size_t nextCharOffset(size_t pos) const;
    size_t prevCharOffset(size_t pos) const;
    void clampCursor();

    // Editing operations
    void clearSelection();
    void deleteRange(size_t start, size_t end);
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
    void cancelComposition();
};

} // namespace gui
