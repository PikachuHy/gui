#include "reconciler.hpp"

namespace gui {

Reconciler::Reconciler(ReconcilerConfig config) : config_(std::move(config)) {}

RenderObject* Reconciler::reconcile(RenderObject* existing, const ViewTree& new_tree) {
    if (!existing) {
        auto root = config_.factory(new_tree.node);
        if (!root) return nullptr;
        if (new_tree.onEvent) root->setEventHandler(new_tree.onEvent);
        if (auto* host = root->textInputHost()) host->onTextChanged = new_tree.onTextChanged;
        reconcileChildren(root.get(), new_tree.children);
        return root.release();
    }

    // Save editing state before updater potentially overwrites text
    auto* host = existing->textInputHost();
    auto editing = host ? host->saveEditingState() : TextInputHost::EditingState{};

    if (config_.updater) {
        config_.updater(*existing, new_tree.node);
    }
    if (new_tree.onEvent) existing->setEventHandler(new_tree.onEvent);
    if (auto* h = existing->textInputHost()) {
        h->onTextChanged = new_tree.onTextChanged;
        h->restoreEditingState(editing);
    }
    reconcileChildren(existing, new_tree.children);
    existing->markNeedsLayout();
    return existing;
}

void Reconciler::reconcileChildren(RenderObject* parent,
                                    const std::vector<ViewTree>& new_children) {
    size_t old_count = parent->childCount();
    size_t new_count = new_children.size();

    size_t common = std::min(old_count, new_count);
    for (size_t i = 0; i < common; ++i) {
        reconcile(parent->childAt(i), new_children[i]);
    }

    for (size_t i = old_count; i > common; --i) {
        parent->removeChild(parent->childAt(i - 1));
    }

    for (size_t i = common; i < new_count; ++i) {
        auto new_child = config_.factory(new_children[i].node);
        if (!new_child) continue;
        if (new_children[i].onEvent) new_child->setEventHandler(new_children[i].onEvent);
        reconcile(new_child.get(), new_children[i]);
        parent->appendChild(std::move(new_child));
    }
}

} // namespace gui
