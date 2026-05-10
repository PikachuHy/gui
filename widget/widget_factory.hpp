#pragma once
#include "view.hpp"
#include "render_object.hpp"
#include <memory>

namespace gui {

std::unique_ptr<RenderObject> widgetFactory(const ViewNode& node);
void widgetUpdater(RenderObject& ro, const ViewNode& node);

} // namespace gui
