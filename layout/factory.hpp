#pragma once
#include "view.hpp"
#include "render_object.hpp"
#include <memory>

namespace gui {

std::unique_ptr<RenderObject> defaultFactory(const ViewNode& node);
void defaultUpdater(RenderObject& ro, const ViewNode& node);

} // namespace gui
