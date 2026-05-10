#include "text.hpp"
#include "event.hpp"
#include "clipboard.hpp"
#include "undo_stack.hpp"
#include <CoreText/CoreText.h>

namespace gui {

// ─── UTF-8 traversal helpers ──────────────────────────────

static size_t utf8CharLen(unsigned char byte) {
    if (byte < 0x80) return 1;
    if (byte < 0xC0) return 1;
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
    size_t p = pos - 1;
    while (p > 0 && (unsigned char)text_[p] >= 0x80 && (unsigned char)text_[p] < 0xC0) {
        --p;
    }
    return p;
}

void TextRenderObject::clampCursor() {
    if (cursor_pos_ > text_.size()) cursor_pos_ = text_.size();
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

// ─── Constructor ──────────────────────────────────────────

TextRenderObject::TextRenderObject(std::string text, float font_size, Color color)
    : text_(std::move(text)), font_size_(font_size), color_(color)
{
    cursor_pos_ = text_.size();
    selection_anchor_ = cursor_pos_;
    marked_start_ = text_.size();

    // Handle menu-driven edit actions via event handler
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

// ─── Property setters ─────────────────────────────────────

void TextRenderObject::setText(std::string text) {
    if (text == text_ && marked_text_.empty() && !has_selection_) {
        return;
    }
    if (!marked_text_.empty()) {
        return;
    }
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

void TextRenderObject::setFontSize(float size) {
    if (font_size_ != size) { font_size_ = size; markNeedsLayout(); }
}

void TextRenderObject::setColor(Color color) {
    color_ = color;
    markNeedsPaint();
}

// ─── Focus ────────────────────────────────────────────────

void TextRenderObject::onFocus() {
    focused_ = true;
    cursor_pos_ = text_.size();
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

// ─── TextInputHost accessors ──────────────────────────────

std::string TextRenderObject::text() const {
    if (marked_text_.empty()) return text_;
    if (marked_start_ > text_.size()) return text_;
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

Rect TextRenderObject::characterRect(size_t byte_offset) const {
    std::string display = text();
    if (display.empty() || byte_offset > display.size()) return Rect{rect_.x, rect_.y, 0, 0};

    CFStringRef str = CFStringCreateWithCString(nullptr, display.c_str(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, font_size_, nullptr);
    if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"), font_size_, nullptr);

    CFStringRef keys[] = { kCTFontAttributeName };
    CFTypeRef values[] = { font };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);

    // Convert UTF-8 byte offset to UTF-16 CFStringIndex for CoreText.
    // CoreText uses CFString indices (UTF-16 code units), not byte offsets.
    std::string prefix = display.substr(0, byte_offset);
    CFStringRef prefixStr = CFStringCreateWithCString(nullptr, prefix.c_str(), kCFStringEncodingUTF8);
    CFIndex cf_index = prefixStr ? CFStringGetLength(prefixStr) : (CFIndex)byte_offset;
    CGFloat x = CTLineGetOffsetForStringIndex(line, cf_index, nullptr);
    if (prefixStr) CFRelease(prefixStr);

    CFRelease(line); CFRelease(attrStr); CFRelease(attrs); CFRelease(font); CFRelease(str);

    return Rect{rect_.x + (float)x, rect_.y, 1, rect_.height};
}

// ─── IME methods ──────────────────────────────────────────

void TextRenderObject::insertText(const std::string& utf8,
                                   std::optional<std::pair<size_t, size_t>> replacement_range) {
    // Clamp stale state before any access
    if (marked_start_ > text_.size()) marked_start_ = text_.size();
    if (cursor_pos_ > text_.size()) cursor_pos_ = text_.size();
    if (selection_anchor_ > text_.size()) selection_anchor_ = text_.size();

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
    if (has_selection_) {
        deleteRange(selection_anchor_, cursor_pos_);
    }
    if (replacement_range) {
        text_.replace(replacement_range->first,
                       replacement_range->second - replacement_range->first, utf8);
        cursor_pos_ = replacement_range->first + utf8.size();
    } else if (!marked_text_.empty()) {
        if (marked_start_ > text_.size()) {
            marked_start_ = text_.size();
        }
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

// ─── Editing commands ─────────────────────────────────────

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
    if (marked_start_ > text_.size()) marked_start_ = text_.size();
    if (onTextChanged) onTextChanged(text_);
}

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

void TextRenderObject::deleteBackward() {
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
    if (has_selection_) {
        deleteRange(selection_anchor_, cursor_pos_);
        return;
    }
    if (cursor_pos_ == 0) return;
    size_t old = cursor_pos_;
    cursor_pos_ = prevCharOffset(cursor_pos_);
    text_.erase(cursor_pos_, old - cursor_pos_);
    selection_anchor_ = cursor_pos_;
    if (marked_start_ > text_.size()) marked_start_ = text_.size();
    if (onTextChanged) onTextChanged(text_);
}

void TextRenderObject::deleteForward() {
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
    if (has_selection_) {
        deleteRange(selection_anchor_, cursor_pos_);
        return;
    }
    if (cursor_pos_ >= text_.size()) return;
    size_t next = nextCharOffset(cursor_pos_);
    text_.erase(cursor_pos_, next - cursor_pos_);
    selection_anchor_ = cursor_pos_;
    if (marked_start_ > text_.size()) marked_start_ = text_.size();
    if (onTextChanged) onTextChanged(text_);
}

void TextRenderObject::insertNewline() {
    if (undo_stack) {
        size_t del_start, del_end;
        std::string old_text;
        if (has_selection_) {
            del_start = std::min(selection_anchor_, cursor_pos_);
            del_end   = std::max(selection_anchor_, cursor_pos_);
        } else {
            del_start = cursor_pos_;
            del_end   = cursor_pos_;
        }
        old_text = text_.substr(del_start, del_end - del_start);
        UndoEntry entry;
        entry.cursor_before = cursor_pos_;
        entry.text_before = old_text;
        entry.text_after = "\n";
        entry.range_start = del_start;
        entry.range_end = del_end;
        undo_stack->push(entry);
        undo_stack->clearRedo();
    }
    if (has_selection_) {
        deleteRange(selection_anchor_, cursor_pos_);
    }
    text_.insert(cursor_pos_, "\n");
    cursor_pos_ += 1;
    selection_anchor_ = cursor_pos_;
    if (onTextChanged) onTextChanged(text_);
}

void TextRenderObject::cancelComposition() {
    if (!marked_text_.empty()) {
        marked_text_.clear();
    } else if (focused_) {
        onBlur();
    }
}

bool TextRenderObject::performEditingCommand(EditingCommand cmd) {
    switch (cmd) {
        case EditingCommand::moveLeft:          moveCursorLeft(); break;
        case EditingCommand::moveRight:         moveCursorRight(); break;
        case EditingCommand::moveUp:            return false;
        case EditingCommand::moveDown:          return false;
        case EditingCommand::moveToStartOfLine: moveCursorToStart(); break;
        case EditingCommand::moveToEndOfLine:   moveCursorToEnd(); break;
        case EditingCommand::selectLeft:        selectLeft(); break;
        case EditingCommand::selectRight:       selectRight(); break;
        case EditingCommand::selectAll:         selectAll(); break;
        case EditingCommand::deleteBackward:    deleteBackward(); break;
        case EditingCommand::deleteForward:     deleteForward(); break;
        case EditingCommand::insertNewline:     insertNewline(); break;
        case EditingCommand::cancel:            cancelComposition(); break;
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
                if (onTextChanged) onTextChanged(text_);
            }
            break;
        case EditingCommand::redo:
            if (undo_stack) {
                undo_stack->redo(this);
                markNeedsLayout();
                if (onTextChanged) onTextChanged(text_);
            }
            break;
    }
    markNeedsLayout();
    if (requestFrame) requestFrame();
    return true;
}

// ─── Layout ───────────────────────────────────────────────

void TextRenderObject::layout(Constraints c) {
    std::string display = text();
    if (display.empty()) {
        rect_ = Rect{0, 0, 0, 0};
        clearLayoutDirty();
        return;
    }

    CFStringRef str = CFStringCreateWithCString(nullptr, display.c_str(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, font_size_, nullptr);
    if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"), font_size_, nullptr);

    CFStringRef keys[] = { kCTFontAttributeName };
    CFTypeRef values[] = { font };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);

    CGFloat ascent, descent, leading;
    double lineWidth = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
    float textW = (float)lineWidth;
    float textH = (float)(ascent + descent);
    rect_ = Rect{0, 0,
                 c.constrain({textW, textH}).width,
                 c.constrain({textW, textH}).height};
    clearLayoutDirty();

    CFRelease(line); CFRelease(attrStr); CFRelease(attrs); CFRelease(font); CFRelease(str);
}

// ─── Paint ────────────────────────────────────────────────

void TextRenderObject::paint(Painter& p) {
    std::string display = text();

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

TextInputHost::EditingState TextRenderObject::saveEditingState() const {
    return {text_, cursor_pos_, has_selection_, selection_anchor_};
}

void TextRenderObject::restoreEditingState(const TextInputHost::EditingState& state) {
    if (state.text == text_ || state.text.empty()) {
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

} // namespace gui
