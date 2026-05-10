#include "view.hpp"

namespace gui {

ViewTree make_padding(EdgeInsets insets, std::vector<ViewTree> children) {
    return {PaddingView{insets}, std::move(children), {}};
}

ViewTree make_align(Alignment alignment, std::vector<ViewTree> children) {
    return {AlignView{alignment}, std::move(children), {}};
}

ViewTree make_row(std::vector<ViewTree> children) {
    return {RowView{}, std::move(children), {}};
}

ViewTree make_column(std::vector<ViewTree> children) {
    return {ColumnView{}, std::move(children), {}};
}

ViewTree make_stack(std::vector<ViewTree> children) {
    return {StackView{}, std::move(children), {}};
}

ViewTree make_fixed_size(Size size) {
    return {FixedSizeView{size}, {}, {}};
}

ViewTree make_expand(float flex, std::vector<ViewTree> children) {
    return {ExpandView{flex}, std::move(children), {}};
}

ViewTree make_text(std::string content, float font_size, Color color) {
    return {TextView{std::move(content), font_size, color}, {}, {}};
}

ViewTree make_text_input(std::string text, float font_size, Color color,
                         std::function<void(const std::string&)> onTextChanged) {
    ViewTree tree;
    tree.node = TextInputView{std::move(text), font_size, color};
    tree.onTextChanged = std::move(onTextChanged);
    return tree;
}

ViewTree make_scroll(std::vector<ViewTree> children) {
    return {ScrollView{}, std::move(children), {}};
}

ViewTree make_button(std::string label) {
    return {ButtonView{std::move(label)}, {}, {}};
}

ViewTree make_checkbox(std::string label, bool checked) {
    return {CheckboxView{std::move(label), checked}, {}, {}};
}

ViewTree make_slider(float value, float min, float max) {
    return {SliderView{value, min, max}, {}, {}};
}

ViewTree make_label(std::string text, float font_size, Color color) {
    return {LabelView{std::move(text), font_size, color}, {}, {}};
}

ViewTree make_image(std::string path, float width, float height) {
    return {ImageView{std::move(path), width, height}, {}, {}};
}

ViewTree make_toggle(bool checked) {
    return {ToggleView{checked}, {}, {}};
}

ViewTree make_progress_bar(float value) {
    return {ProgressBarView{value}, {}, {}};
}

ViewTree make_radio(std::string label, bool checked) {
    return {RadioView{std::move(label), checked}, {}, {}};
}

ViewTree make_padding(EdgeInsets insets, std::vector<ViewTree> children, EventHandler onEvent) {
    ViewTree tree = make_padding(insets, std::move(children));
    tree.onEvent = std::move(onEvent);
    return tree;
}

ViewTree make_row(std::vector<ViewTree> children, EventHandler onEvent) {
    ViewTree tree = make_row(std::move(children));
    tree.onEvent = std::move(onEvent);
    return tree;
}

ViewTree make_column(std::vector<ViewTree> children, EventHandler onEvent) {
    ViewTree tree = make_column(std::move(children));
    tree.onEvent = std::move(onEvent);
    return tree;
}

ViewTree make_fixed_size(Size size, EventHandler onEvent) {
    ViewTree tree = make_fixed_size(size);
    tree.onEvent = std::move(onEvent);
    return tree;
}

} // namespace gui
