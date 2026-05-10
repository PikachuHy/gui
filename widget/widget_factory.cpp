#include "widget_factory.hpp"
#include "button.hpp"
#include "checkbox.hpp"
#include "slider.hpp"
#include "label.hpp"
#include "image.hpp"
#include "toggle.hpp"
#include "progress_bar.hpp"
#include "radio.hpp"

namespace gui {

std::unique_ptr<RenderObject> widgetFactory(const ViewNode& node) {
    return std::visit([](const auto& v) -> std::unique_ptr<RenderObject> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ButtonView>) {
            return std::make_unique<ButtonRenderObject>(v.label);
        } else if constexpr (std::is_same_v<T, CheckboxView>) {
            return std::make_unique<CheckboxRenderObject>(v.label, v.checked);
        } else if constexpr (std::is_same_v<T, SliderView>) {
            return std::make_unique<SliderRenderObject>(v.value, v.min, v.max);
        } else if constexpr (std::is_same_v<T, LabelView>) {
            return std::make_unique<LabelRenderObject>(v.text, v.font_size, v.color);
        } else if constexpr (std::is_same_v<T, ImageView>) {
            return std::make_unique<ImageRenderObject>(v.path, v.width, v.height);
        } else if constexpr (std::is_same_v<T, ToggleView>) {
            return std::make_unique<ToggleRenderObject>(v.checked);
        } else if constexpr (std::is_same_v<T, ProgressBarView>) {
            return std::make_unique<ProgressBarRenderObject>(v.value);
        } else if constexpr (std::is_same_v<T, RadioView>) {
            return std::make_unique<RadioRenderObject>(v.label, v.checked);
        } else {
            return nullptr;
        }
    }, node);
}

void widgetUpdater(RenderObject& ro, const ViewNode& node) {
    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ButtonView>) {
            auto& b = static_cast<ButtonRenderObject&>(ro);
            b.setLabel(v.label);
        } else if constexpr (std::is_same_v<T, CheckboxView>) {
            auto& c = static_cast<CheckboxRenderObject&>(ro);
            c.setLabel(v.label);
            c.setChecked(v.checked);
        } else if constexpr (std::is_same_v<T, SliderView>) {
            auto& s = static_cast<SliderRenderObject&>(ro);
            s.setValue(v.value);
            s.setRange(v.min, v.max);
        } else if constexpr (std::is_same_v<T, LabelView>) {
            auto& l = static_cast<LabelRenderObject&>(ro);
            l.setText(v.text);
            l.setFontSize(v.font_size);
            l.setColor(v.color);
        } else if constexpr (std::is_same_v<T, ImageView>) {
            auto& im = static_cast<ImageRenderObject&>(ro);
            im.setPath(v.path);
            im.setSize(v.width, v.height);
        } else if constexpr (std::is_same_v<T, ToggleView>) {
            static_cast<ToggleRenderObject&>(ro).setChecked(v.checked);
        } else if constexpr (std::is_same_v<T, ProgressBarView>) {
            static_cast<ProgressBarRenderObject&>(ro).setValue(v.value);
        } else if constexpr (std::is_same_v<T, RadioView>) {
            auto& r = static_cast<RadioRenderObject&>(ro);
            r.setLabel(v.label);
            r.setChecked(v.checked);
        }
    }, node);
}

} // namespace gui
