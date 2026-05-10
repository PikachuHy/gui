#include "reconciler.hpp"
#include "fixed_size.hpp"
#include "row.hpp"
#include "column.hpp"
#include "padding.hpp"
#include <cassert>
#include <cstdio>

std::unique_ptr<gui::RenderObject> factory(const gui::ViewNode& node) {
    return std::visit([](const auto& v) -> std::unique_ptr<gui::RenderObject> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, gui::FixedSizeView>) {
            return std::make_unique<gui::FixedSize>(v.size);
        } else if constexpr (std::is_same_v<T, gui::RowView>) {
            return std::make_unique<gui::Row>();
        } else if constexpr (std::is_same_v<T, gui::ColumnView>) {
            return std::make_unique<gui::Column>();
        } else if constexpr (std::is_same_v<T, gui::PaddingView>) {
            return std::make_unique<gui::Padding>(v.insets);
        } else {
            return nullptr;
        }
    }, node);
}

int main() {
    // Reconcile creates nodes from empty
    {
        auto view_tree = gui::make_row({
            gui::make_fixed_size({50, 30}),
            gui::make_fixed_size({30, 20}),
        });

        gui::Reconciler r({factory});
        auto* root = r.reconcile(nullptr, view_tree);

        assert(root != nullptr);
        assert(root->childCount() == 2);
    }

    // Reconcile adds new children to existing tree
    {
        auto existing = std::make_unique<gui::Row>();
        auto a = std::make_unique<gui::FixedSize>(gui::Size{10, 10});
        existing->appendChild(std::move(a));

        auto view_tree = gui::make_row({
            gui::make_fixed_size({10, 10}),
            gui::make_fixed_size({20, 20}),
        });

        gui::Reconciler r({factory});
        auto* root = r.reconcile(existing.get(), view_tree);

        assert(root == existing.get());
        assert(root->childCount() == 2);
    }

    // Reconcile removes excess children
    {
        auto existing = std::make_unique<gui::Row>();
        existing->appendChild(std::make_unique<gui::FixedSize>(gui::Size{10, 10}));
        existing->appendChild(std::make_unique<gui::FixedSize>(gui::Size{20, 20}));

        auto view_tree = gui::make_row({
            gui::make_fixed_size({10, 10}),
        });

        gui::Reconciler r({factory});
        auto* root = r.reconcile(existing.get(), view_tree);

        assert(root->childCount() == 1);
    }

    std::printf("All Reconciler tests passed!\n");
    return 0;
}
