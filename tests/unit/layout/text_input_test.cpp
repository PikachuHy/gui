#include "text.hpp"
#include "raster_painter.hpp"
#include "factory.hpp"
#include <cassert>
#include <cstdio>

using namespace gui;

int main() {
    // ─── Cursor movement ────────────────────────────
    {
        TextRenderObject t("Hello", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        assert(t.text() == "Hello");
        assert(t.selectionRange().first == 5);
        assert(t.selectionRange().second == 5);

        t.performEditingCommand(EditingCommand::moveLeft);
        t.performEditingCommand(EditingCommand::moveLeft);
        t.performEditingCommand(EditingCommand::moveLeft);
        assert(t.selectionRange().first == 2);
        assert(t.selectionRange().second == 2);

        t.performEditingCommand(EditingCommand::moveToStartOfLine);
        assert(t.selectionRange().first == 0);

        t.performEditingCommand(EditingCommand::moveToEndOfLine);
        assert(t.selectionRange().first == 5);
    }

    // ─── Deletion ────────────────────────────────────
    {
        TextRenderObject t("Hello", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        t.performEditingCommand(EditingCommand::deleteBackward);
        assert(t.text() == "Hell");

        t.performEditingCommand(EditingCommand::moveLeft);
        t.performEditingCommand(EditingCommand::deleteForward);
        assert(t.text() == "Hel");
    }

    // ─── Selection ───────────────────────────────────
    {
        TextRenderObject t("Hello World", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        t.performEditingCommand(EditingCommand::moveToStartOfLine);
        for (int i = 0; i < 6; i++) {
            t.performEditingCommand(EditingCommand::moveRight);
        }

        t.performEditingCommand(EditingCommand::selectRight);
        t.performEditingCommand(EditingCommand::selectRight);
        t.performEditingCommand(EditingCommand::selectRight);

        auto sel = t.selectionRange();
        assert(sel.first == 6);
        assert(sel.second == 9);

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

    // ─── UTF-8 multi-byte ────────────────────────────
    {
        TextRenderObject t("你好", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});
        assert(t.text().size() == 6);

        t.performEditingCommand(EditingCommand::moveLeft);
        assert(t.selectionRange().first == 3);

        t.performEditingCommand(EditingCommand::moveLeft);
        assert(t.selectionRange().first == 0);

        t.performEditingCommand(EditingCommand::moveRight);
        assert(t.selectionRange().first == 3);

        t.performEditingCommand(EditingCommand::moveRight);
        assert(t.selectionRange().first == 6);
    }

    // ─── setText preserves cursor ────────────────────
    {
        TextRenderObject t("abc", 14, Color::black());
        t.layout(Constraints{0, 200, 0, 50});

        t.performEditingCommand(EditingCommand::moveToStartOfLine);
        t.performEditingCommand(EditingCommand::moveRight);
        assert(t.selectionRange().first == 1);

        t.setText("xyz");
        assert(t.selectionRange().first == 1);
        assert(t.text() == "xyz");
    }

    // ─── Delete selection ────────────────────────────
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

    // ─── Declarative path: make_text_input → factory → type → onTextChanged ──
    {
        std::string captured_text;
        bool callback_fired = false;

        auto tree = make_text_input("initial", 16, Color::blue(),
            [&](const std::string& t) {
                captured_text = t;
                callback_fired = true;
            });

        // Verify ViewTree structure
        assert(std::holds_alternative<TextInputView>(tree.node));
        auto& tiv = std::get<TextInputView>(tree.node);
        assert(tiv.text == "initial");
        assert(tiv.font_size == 16);
        assert(tiv.color == Color::blue());
        assert(tree.onTextChanged != nullptr);

        // Verify factory creates TextRenderObject
        auto ro = defaultFactory(tree.node);
        assert(ro != nullptr);

        // Layout it
        ro->layout(Constraints{0, 400, 0, 100});

        // Wire onTextChanged from ViewTree to TextRenderObject
        auto* host = ro->textInputHost();
        assert(host != nullptr);
        host->onTextChanged = tree.onTextChanged;

        // Simulate typing via editing command
        host->performEditingCommand(EditingCommand::moveToStartOfLine);
        host->insertText("x", std::nullopt);

        assert(callback_fired);
        assert(captured_text == "xinitial");

        // Verify updater updates text on reconcile
        TextInputView updated_view{"updated", 20, Color::red()};
        ViewNode updated_node = updated_view;
        defaultUpdater(*ro, updated_node);

        // After updater sets text, the RenderObject should reflect it
        assert(host->text() == "updated");
    }

    std::printf("All TextInput tests passed!\n");
    return 0;
}
