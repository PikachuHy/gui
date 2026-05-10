#include "app.hpp"
#include "view.hpp"
#include "factory.hpp"
#include <cstdio>
#include <string>
#include <vector>

using namespace gui;

int main() {
    // Build a scrollable list of 30 items
    std::vector<std::string> items;
    for (int i = 0; i < 30; ++i) {
        items.push_back("Item #" + std::to_string(i + 1));
    }

    auto build = [&]() -> ViewTree {
        std::vector<ViewTree> list_items;
        for (size_t i = 0; i < items.size(); ++i) {
            Color bg;
            if (i % 2 == 0) {
                bg = Color{0.95f, 0.95f, 0.97f, 1};
            } else {
                bg = Color{1, 1, 1, 1};
            }
            list_items.push_back(
                make_padding(EdgeInsets{12, 16, 12, 16}, {
                    make_text(items[i], 16, Color{0.1f, 0.1f, 0.2f, 1})
                })
            );
        }

        return make_padding(EdgeInsets::all(0), {
            make_scroll({
                make_column(std::move(list_items))
            })
        });
    };

    App app(AppConfig{
        .title = "Scroll Demo — 30 Items",
        .width = 400,
        .height = 500,
        .build = build,
        .factory = gui::defaultFactory,
        .updater = gui::defaultUpdater,
    });

    app.run();
    return 0;
}
