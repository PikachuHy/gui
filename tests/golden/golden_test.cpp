#include "view.hpp"
#include "reconciler.hpp"
#include "padding.hpp"
#include "row.hpp"
#include "column.hpp"
#include "fixed_size.hpp"
#include "expand.hpp"
#include "raster_painter.hpp"
#include "text.hpp"
#include "scroll.hpp"
#include <cstdio>
#include <cassert>

using namespace gui;

std::unique_ptr<RenderObject> factory(const ViewNode& node) {
    return std::visit([](const auto& v) -> std::unique_ptr<RenderObject> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, PaddingView>) {
            return std::make_unique<Padding>(v.insets);
        } else if constexpr (std::is_same_v<T, RowView>) {
            return std::make_unique<Row>();
        } else if constexpr (std::is_same_v<T, ColumnView>) {
            return std::make_unique<Column>();
        } else if constexpr (std::is_same_v<T, FixedSizeView>) {
            return std::make_unique<FixedSize>(v.size);
        } else if constexpr (std::is_same_v<T, ExpandView>) {
            return std::make_unique<Expand>(v.flex);
        } else if constexpr (std::is_same_v<T, TextView>) {
            return std::make_unique<TextRenderObject>(v.content, v.font_size, v.color);
        } else if constexpr (std::is_same_v<T, ScrollView>) {
            return std::make_unique<ScrollRenderObject>();
        } else {
            return nullptr;
        }
    }, node);
}

void runGolden(const char* name, ViewTree tree, uint64_t expected_checksum) {
    Reconciler r({factory});
    auto root = std::unique_ptr<RenderObject>(r.reconcile(nullptr, tree));

    Constraints c{0, 400, 0, 300};
    root->layout(c);

    testing::RasterPainter painter(400, 300);
    root->paint(painter);

    uint64_t actual = painter.checksum();
    if (actual == expected_checksum) {
        std::printf("GOLDEN PASS: %s (checksum=%llu)\n", name, actual);
    } else {
        std::printf("GOLDEN FAIL: %s\n  expected=%llu\n  actual=%llu\n",
                    name, expected_checksum, actual);
        assert(false);
    }
}

int main() {
    {
        auto tree = make_fixed_size({400, 300});
        runGolden("simple_fixed", tree, 4649748162913312549ULL);
    }

    {
        auto tree = make_padding(EdgeInsets::all(50), {
            make_fixed_size({300, 200}),
        });
        runGolden("padding_fixed", tree, 4649748162913312549ULL);
    }

    // Colored text golden test
    {
        auto tree = make_padding(EdgeInsets::all(20), {
            make_text("Hello, Color!", 24, Color::red()),
        });
        runGolden("text_color", tree, 16632601387598442356ULL);
    }

    // Scroll with overflow content — scrollbar renders since opacity=1 after construction
    {
        auto tree = make_scroll({
            make_fixed_size({200, 500}),
        });
        runGolden("scroll_overflow", tree, 7242367290295555973ULL);
    }

    std::printf("All golden tests passed!\n");
    return 0;
}
