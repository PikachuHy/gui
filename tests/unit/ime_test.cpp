#include "text.hpp"
#include "raster_painter.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Test: TextRenderObject implements TextInputHost
    {
        gui::TextRenderObject t("hello", 14);
        assert(t.textInputHost() == &t);
    }

    // Test: Empty text is empty
    {
        gui::TextRenderObject t("");
        assert(t.text() == "");
        assert(!t.hasMarkedText());
    }

    // Test: Basic text
    {
        gui::TextRenderObject t("hello", 14);
        assert(t.text() == "hello");
        assert(!t.hasMarkedText());
    }

    // Test: setMarkedText
    {
        gui::TextRenderObject t("hello world", 14);
        t.setMarkedText("BIG", {0, 3}, {{6, 5}});
        assert(t.hasMarkedText());
        assert(t.text() == "hello BIG");
        assert(t.markedText() == "BIG");
    }

    // Test: insertText commits marked text
    {
        gui::TextRenderObject t("hello world", 14);
        t.setMarkedText("BIG", {0, 3}, {{6, 5}});
        t.insertText("BIG", std::nullopt);
        assert(!t.hasMarkedText());
        assert(t.text() == "hello BIG");
    }

    // Test: unmarkText clears marked text
    {
        gui::TextRenderObject t("hello", 14);
        t.setMarkedText("abc", {0, 3}, {{5, 0}});
        assert(t.hasMarkedText());
        t.unmarkText();
        assert(!t.hasMarkedText());
        assert(t.text() == "hello");
    }

    // Test: characterRect returns valid rect
    {
        gui::TextRenderObject t("hello", 14, gui::Color::black());
        t.layout(gui::Constraints{0, 400, 0, 100});
        gui::Rect r = t.characterRect(0);
        assert(r.width >= 0);
        assert(r.height > 0);
    }

    // Test: Text with marked text renders non-zero checksum
    {
        gui::TextRenderObject t("hello", 14, gui::Color::black());
        t.layout(gui::Constraints{0, 400, 0, 100});
        gui::testing::RasterPainter painter(400, 100);
        t.paint(painter);
        uint64_t c1 = painter.checksum();

        t.setMarkedText("!!", {0, 2}, {{5, 0}});
        t.layout(gui::Constraints{0, 400, 0, 100});
        gui::testing::RasterPainter painter2(400, 100);
        t.paint(painter2);
        uint64_t c2 = painter2.checksum();
        assert(c1 != c2);
    }

    // Test: cursor is painted when focused (non-zero after focus)
    {
        gui::TextRenderObject t("|", 14, gui::Color::black());
        t.layout(gui::Constraints{0, 400, 0, 100});
        t.onFocus();
        gui::testing::RasterPainter painter(400, 100);
        t.paint(painter);
        assert(painter.checksum() != 0);
    }

    std::printf("All IME tests passed!\n");
    return 0;
}
