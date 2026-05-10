#include "factory.hpp"
#include "padding.hpp"
#include "align.hpp"
#include "row.hpp"
#include "column.hpp"
#include "stack.hpp"
#include "fixed_size.hpp"
#include "expand.hpp"
#include "text.hpp"
#include "scroll.hpp"

namespace gui {

std::unique_ptr<RenderObject> defaultFactory(const ViewNode& node) {
    return std::visit([](const auto& v) -> std::unique_ptr<RenderObject> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, PaddingView>) {
            return std::make_unique<Padding>(v.insets);
        } else if constexpr (std::is_same_v<T, RowView>) {
            return std::make_unique<Row>();
        } else if constexpr (std::is_same_v<T, ColumnView>) {
            return std::make_unique<Column>();
        } else if constexpr (std::is_same_v<T, StackView>) {
            return std::make_unique<Stack>();
        } else if constexpr (std::is_same_v<T, FixedSizeView>) {
            return std::make_unique<FixedSize>(v.size);
        } else if constexpr (std::is_same_v<T, ExpandView>) {
            return std::make_unique<Expand>(v.flex);
        } else if constexpr (std::is_same_v<T, AlignView>) {
            return std::make_unique<Align>(v.alignment);
        } else if constexpr (std::is_same_v<T, TextView>) {
            return std::make_unique<TextRenderObject>(v.content, v.font_size, v.color);
        } else if constexpr (std::is_same_v<T, TextInputView>) {
            return std::make_unique<TextRenderObject>(v.text, v.font_size, v.color);
        } else if constexpr (std::is_same_v<T, ScrollView>) {
            return std::make_unique<ScrollRenderObject>();
        } else {
            return nullptr;
        }
    }, node);
}

void defaultUpdater(RenderObject& ro, const ViewNode& node) {
    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, PaddingView>) {
            static_cast<Padding&>(ro).setInsets(v.insets);
        } else if constexpr (std::is_same_v<T, FixedSizeView>) {
            static_cast<FixedSize&>(ro).setSize(v.size);
        } else if constexpr (std::is_same_v<T, ExpandView>) {
            static_cast<Expand&>(ro).setFlex(v.flex);
        } else if constexpr (std::is_same_v<T, AlignView>) {
            static_cast<Align&>(ro).setAlignment(v.alignment);
        } else if constexpr (std::is_same_v<T, TextView>) {
            auto& t = static_cast<TextRenderObject&>(ro);
            t.setText(v.content);
            t.setFontSize(v.font_size);
            t.setColor(v.color);
        } else if constexpr (std::is_same_v<T, TextInputView>) {
            auto& t = static_cast<TextRenderObject&>(ro);
            t.setText(v.text);
            t.setFontSize(v.font_size);
            t.setColor(v.color);
        } else if constexpr (std::is_same_v<T, ScrollView>) {
            // ScrollView has no mutable properties to update
        }
        // RowView, ColumnView, StackView have no properties to update
    }, node);
}

} // namespace gui
