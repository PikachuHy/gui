#pragma once
#include "view.hpp"
#include "render_object.hpp"
#include <functional>
#include <optional>

namespace gui {

using ViewKey = std::optional<std::string>;

struct ReconcilerConfig {
    std::function<std::unique_ptr<RenderObject>(const ViewNode&)> factory;
    std::function<void(RenderObject&, const ViewNode&)> updater;
};

class Reconciler {
public:
    explicit Reconciler(ReconcilerConfig config);

    RenderObject* reconcile(RenderObject* existing, const ViewTree& new_tree);

private:
    ReconcilerConfig config_;

    void reconcileChildren(RenderObject* parent,
                           const std::vector<ViewTree>& new_children);
};

} // namespace gui
