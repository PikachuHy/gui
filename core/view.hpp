#pragma once
#include "event.hpp"
#include "types.hpp"
#include <memory>
#include <variant>
#include <vector>
#include <string>
#include <optional>

namespace gui {

class RenderObject;

struct ViewTree;

struct PaddingView {
    EdgeInsets insets;
};

struct AlignView {
    Alignment alignment = Alignment::center;
};

struct RowView {};

struct ColumnView {};

struct StackView {};

struct FixedSizeView {
    Size size;
};

struct ExpandView {
    float flex = 1;
};

struct TextView {
    std::string content;
    float font_size = 14;
    Color color = Color::black();
};

struct TextInputView {
    std::string text;
    float font_size = 14;
    Color color = Color::black();
};

struct ScrollView {};

struct ButtonView {
    std::string label;
};

struct CheckboxView {
    std::string label;
    bool checked = false;
};

struct SliderView {
    float value = 0;
    float min = 0;
    float max = 1;
};

struct LabelView {
    std::string text;
    float font_size = 12;
    Color color = Color{0.2f, 0.2f, 0.2f, 1};
};

struct ImageView {
    std::string path;
    float width = 0;
    float height = 0;
};

struct ToggleView {
    bool checked = false;
};

struct ProgressBarView {
    float value = 0;
};

struct RadioView {
    std::string label;
    bool checked = false;
};

using ViewNode = std::variant<
    PaddingView,
    AlignView,
    RowView,
    ColumnView,
    StackView,
    FixedSizeView,
    ExpandView,
    TextView,
    TextInputView,
    ScrollView,
    ButtonView,
    CheckboxView,
    SliderView,
    LabelView,
    ImageView,
    ToggleView,
    ProgressBarView,
    RadioView
>;

struct ViewTree {
    ViewNode node;
    std::vector<ViewTree> children;
    EventHandler onEvent;
    std::function<void(const std::string&)> onTextChanged;
};

ViewTree make_padding(EdgeInsets insets, std::vector<ViewTree> children);
ViewTree make_align(Alignment alignment, std::vector<ViewTree> children);
ViewTree make_row(std::vector<ViewTree> children);
ViewTree make_column(std::vector<ViewTree> children);
ViewTree make_stack(std::vector<ViewTree> children);
ViewTree make_fixed_size(Size size);
ViewTree make_expand(float flex, std::vector<ViewTree> children);
ViewTree make_text(std::string content, float font_size = 14, Color color = Color::black());
ViewTree make_text_input(std::string text, float font_size = 14,
                         Color color = Color::black(),
                         std::function<void(const std::string&)> onTextChanged = {});
ViewTree make_scroll(std::vector<ViewTree> children);
ViewTree make_button(std::string label);
ViewTree make_checkbox(std::string label, bool checked = false);
ViewTree make_slider(float value, float min = 0, float max = 1);
ViewTree make_label(std::string text, float font_size = 12,
                    Color color = Color{0.2f, 0.2f, 0.2f, 1});
ViewTree make_image(std::string path, float width = 0, float height = 0);
ViewTree make_toggle(bool checked = false);
ViewTree make_progress_bar(float value = 0);
ViewTree make_radio(std::string label, bool checked = false);

// Factory overloads with event handler
ViewTree make_padding(EdgeInsets insets, std::vector<ViewTree> children, EventHandler onEvent);
ViewTree make_row(std::vector<ViewTree> children, EventHandler onEvent);
ViewTree make_column(std::vector<ViewTree> children, EventHandler onEvent);
ViewTree make_fixed_size(Size size, EventHandler onEvent);

} // namespace gui
