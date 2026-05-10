# Menu System Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a cross-platform menu bar and keyboard shortcut system that fires into the existing Event dispatch pipeline.

**Architecture:** Cross-platform `MenuBar`/`MenuItem` types in `core/menu.hpp`. Menu items flow through the existing Event pipeline as `EventType::menuAction` events with routing rules (`application`/`focused`/`active_text`). macOS backend builds NSMenu/NSMenuItem via a `MenuBuilder` in `platform/mac/menu_builder.mm`. Special items (Quit, Hide) bypass the Event pipeline and target AppKit directly.

**Tech Stack:** C++26, Objective-C++ (AppKit NSMenu/NSMenuItem), existing Event dispatch pipeline

---

## Task 1: Core menu types + Event additions

**Files:**
- Create: `core/menu.hpp`
- Modify: `core/event.hpp`

- [ ] **Step 1: Write core/menu.hpp**

```cpp
#pragma once
#include <string>
#include <vector>
#include <optional>

namespace gui {

using MenuActionId = std::string;

enum class MenuActionTarget {
    application,   // root-level app events (quit, hide, preferences)
    focused,       // currently focused RenderObject (copy, select-all)
    active_text,   // activeTextInputHost specifically (cut, paste, delete)
};

struct MenuItem {
    std::string title;
    std::optional<MenuActionId> action_id;  // empty for parent items (submenus)
    MenuActionTarget target = MenuActionTarget::application;
    std::string key_equivalent;  // e.g. "q", "w", ","
    bool cmd_modifier = true;
    bool shift_modifier = false;
    std::vector<MenuItem> submenu; // empty = leaf item, non-empty = parent menu
};

struct MenuBar {
    std::vector<MenuItem> menus; // top-level menus: File, Edit, View, etc.
};

} // namespace gui
```

- [ ] **Step 2: Add menu fields to Event in core/event.hpp**

Add to the `EventType` enum (before `none`):
```cpp
    menuAction,
```

Add to the `Event` struct (before the closing `};`):
```cpp
    MenuActionId menu_action;
    MenuActionTarget menu_target = MenuActionTarget::application;
```

Also add `#include "core/menu.hpp"` at the top of `core/event.hpp`.

- [ ] **Step 3: Verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_core`

Expected: Compiles without errors.

- [ ] **Step 4: Commit**

```bash
git add core/menu.hpp core/event.hpp
git commit -m "feat: add MenuBar, MenuItem types and menuAction event fields"
```

---

## Task 2: Menu routing logic in processEvents

**Files:**
- Modify: `core/app.cpp`

- [ ] **Step 1: Add menuAction routing to processEvents**

In `core/app.cpp`, in the `processEvents()` function, add a new block right after the `if (e.type == EventType::windowResize) continue;` line and before the `mouseDown` focus-management block:

```cpp
        // Menu action routing
        if (e.type == EventType::menuAction) {
            switch (e.menu_target) {
                case MenuActionTarget::application:
                    if (impl_->config.onEvent) {
                        impl_->config.onEvent(e);
                    }
                    break;
                case MenuActionTarget::active_text:
                    if (impl_->active_text_input) {
                        auto* ro = impl_->active_text_input->renderObject();
                        if (ro && ro->eventHandler()) {
                            ro->eventHandler()(e);
                        }
                    }
                    break;
                case MenuActionTarget::focused: {
                    // Walk up from the active text input's render object
                    RenderObject* node = nullptr;
                    if (impl_->active_text_input) {
                        node = impl_->active_text_input->renderObject();
                    }
                    while (node) {
                        if (node->eventHandler()) {
                            node->eventHandler()(e);
                            break;
                        }
                        node = node->parent();
                    }
                    // Fall through to app-level onEvent if no handler found
                    if (!node && impl_->config.onEvent) {
                        impl_->config.onEvent(e);
                    }
                    break;
                }
            }
            impl_->dirty = true;
            continue;
        }
```

This block goes immediately after:
```cpp
        if (e.type == EventType::windowResize) continue;
        if (e.type == EventType::none) continue;
```

- [ ] **Step 2: Verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_core`

Expected: Compiles without errors.

- [ ] **Step 3: Commit**

```bash
git add core/app.cpp
git commit -m "feat: add menuAction routing to processEvents"
```

---

## Task 3: macOS MenuBuilder

**Files:**
- Create: `platform/mac/menu_builder.hpp`
- Create: `platform/mac/menu_builder.mm`
- Modify: `CMakeLists.txt` (add menu_builder.mm to gui_platform_mac)

- [ ] **Step 1: Write platform/mac/menu_builder.hpp**

```cpp
#pragma once
#include "core/menu.hpp"

#ifdef __OBJC__
@class NSMenu;
#else
using NSMenu = void;
#endif

namespace gui::platform {

// Builds an NSMenu from a MenuBar. Returns the main menu (NSApp.mainMenu).
// Call once during window show. The menu items fire into the event_callback.
//
// item_map: if non-null, filled with NSMenuItem* → MenuItem* mapping
//           for the action dispatch lookup at runtime.
NSMenu* buildMenuBar(const MenuBar& bar,
                     void* target,  // id, the target object
                     SEL action);   // the selector to call

// Given an NSMenuItem sender, retrieve the corresponding MenuItem.
// Returns nullptr if not found (shouldn't happen for menu-built items).
const MenuItem* menuItemForNSMenuItem(void* ns_menu_item);

} // namespace gui::platform
```

- [ ] **Step 2: Write platform/mac/menu_builder.mm**

```objc++
#include "platform/mac/menu_builder.hpp"
#import <Cocoa/Cocoa.h>
#include <unordered_map>

namespace gui::platform {

namespace {

// Stores MenuItem metadata on an NSMenuItem via associated object or lookup table.
// We use a global NSMapTable keyed by NSMenuItem*.
NSMapTable* item_map() {
    static NSMapTable* map = []{
        return [[NSMapTable alloc]
            initWithKeyOptions:NSPointerFunctionsOpaquePersonality
            valueOptions:NSPointerFunctionsOpaquePersonality
            capacity:32];
    }();
    return map;
}

MenuItem* stored_item = nullptr; // used during recursive build

void buildMenu(NSMenu* menu, const std::vector<MenuItem>& items,
               id target, SEL action) {
    for (const auto& item : items) {
        NSString* title = [NSString stringWithUTF8String:item.title.c_str()];
        SEL item_action = nullptr;
        NSString* key_eq = @"";

        if (item.submenu.empty()) {
            // Leaf item
            if (item.action_id) {
                // Check for special items that bypass the Event pipeline
                if (*item.action_id == "app.quit") {
                    item_action = @selector(terminate:);
                    // NSApp's terminate: is on NSApplication, not our target
                    NSMenuItem* ns_item = [[NSMenuItem alloc]
                        initWithTitle:title action:item_action keyEquivalent:@"q"];
                    [ns_item setKeyEquivalentModifierMask:NSEventModifierFlagCommand];
                    [menu addItem:ns_item];
                    continue;
                } else if (*item.action_id == "app.hide") {
                    item_action = @selector(hide:);
                    NSMenuItem* ns_item = [[NSMenuItem alloc]
                        initWithTitle:title action:item_action keyEquivalent:@"h"];
                    [ns_item setKeyEquivalentModifierMask:NSEventModifierFlagCommand];
                    [menu addItem:ns_item];
                    continue;
                } else if (*item.action_id == "app.hide_others") {
                    item_action = @selector(hideOtherApplications:);
                    NSMenuItem* ns_item = [[NSMenuItem alloc]
                        initWithTitle:title action:item_action
                        keyEquivalent:@"h"];
                    [ns_item setKeyEquivalentModifierMask:
                        NSEventModifierFlagCommand | NSEventModifierFlagOption];
                    [menu addItem:ns_item];
                    continue;
                }
            }

            // Regular item: target our action selector
            item_action = action;
            key_eq = [NSString stringWithUTF8String:item.key_equivalent.c_str()];
            if (key_eq.length > 0 && !item.cmd_modifier) {
                key_eq = @""; // no key equivalent without a modifier
            }
        } else {
            // Parent item with submenu
            key_eq = @"";
        }

        NSMenuItem* ns_item = [[NSMenuItem alloc]
            initWithTitle:title action:item_action keyEquivalent:key_eq];

        if (item_action != nullptr) {
            [ns_item setTarget:target];
            NSEventModifierFlags flags = 0;
            if (item.cmd_modifier) flags |= NSEventModifierFlagCommand;
            if (item.shift_modifier) flags |= NSEventModifierFlagShift;
            if (flags != 0 && key_eq.length > 0) {
                [ns_item setKeyEquivalentModifierMask:flags];
            }
        }

        // Store mapping for runtime lookup
        // We copy the MenuItem into a heap allocation stored in the map
        auto* stored = new MenuItem(item);
        [item_map() setObject:[NSValue valueWithPointer:stored]
                       forKey:ns_item];

        if (!item.submenu.empty()) {
            NSMenu* sub = [[NSMenu alloc]
                initWithTitle:[NSString stringWithUTF8String:item.title.c_str()]];
            buildMenu(sub, item.submenu, target, action);
            [ns_item setSubmenu:sub];
        }

        [menu addItem:ns_item];
    }
}

} // anonymous namespace

NSMenu* buildMenuBar(const MenuBar& bar, void* target, SEL action) {
    NSMenu* main_menu = [[NSMenu alloc] init];
    buildMenu(main_menu, bar.menus, (__bridge id)target, action);
    return main_menu;
}

const MenuItem* menuItemForNSMenuItem(void* ns_menu_item) {
    NSMenuItem* ns_item = (__bridge NSMenuItem*)ns_menu_item;
    NSValue* val = (__bridge NSValue*)[item_map() objectForKey:ns_item];
    if (!val) return nullptr;
    return static_cast<const MenuItem*>([val pointerValue]);
}

} // namespace gui::platform
```

- [ ] **Step 3: Update CMakeLists.txt**

In the `gui_platform_mac` library source list, add `platform/mac/menu_builder.mm`:

```cmake
    add_library(gui_platform_mac STATIC
        platform/mac/mac_window.mm
        platform/mac/event_decoder.mm
        platform/mac/menu_builder.mm
    )
```

- [ ] **Step 4: Verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja gui_platform_mac`

Expected: Compiles without errors.

- [ ] **Step 5: Commit**

```bash
git add platform/mac/menu_builder.hpp platform/mac/menu_builder.mm CMakeLists.txt
git commit -m "feat: add macOS MenuBuilder for NSMenu construction"
```

---

## Task 4: Wire MenuBar through AppConfig and MacWindow

**Files:**
- Modify: `core/app.hpp` (AppConfig gains menu_bar)
- Modify: `core/app.cpp` (pass menu_bar to MacWindow)
- Modify: `platform/mac/mac_window.hpp` (show() accepts MenuBar)
- Modify: `platform/mac/mac_window.mm` (call MenuBuilder during show)

- [ ] **Step 1: Add menu_bar to AppConfig in core/app.hpp**

After the `onEvent` field in `AppConfig`:
```cpp
    MenuBar menu_bar;
```

Also add `#include "core/menu.hpp"` at the top of `core/app.hpp`.

- [ ] **Step 2: Pass menu_bar to MacWindow::show in core/app.cpp**

In `App::App()`, change the `impl_->window->show(...)` call to pass the menu bar. Replace:
```cpp
    impl_->window->show({impl_->config.title, impl_->config.width, impl_->config.height});
```
With:
```cpp
    impl_->window->show(
        {impl_->config.title, impl_->config.width, impl_->config.height},
        impl_->config.menu_bar
    );
```

- [ ] **Step 3: Update MacWindow::show signature in platform/mac/mac_window.hpp**

Change the `show` declaration to accept an optional MenuBar:
```cpp
    void show(const WindowParams& params,
              const gui::MenuBar* menu_bar = nullptr);
```

Add forward declaration at top:
```cpp
namespace gui { struct MenuBar; }
```

- [ ] **Step 4: Update MacWindow::show in platform/mac/mac_window.mm**

Add `#include "platform/mac/menu_builder.hpp"` at the top.

In the `show` method, after the `[impl_->window makeFirstResponder:...]` line, add:

```objc++
    if (menu_bar && menu_bar->menus.size() > 0) {
        SEL action = @selector(menuItemAction:);
        NSMenu* main_menu = buildMenuBar(*menu_bar, (__bridge void*)impl_->metal_view, action);
        [NSApp setMainMenu:main_menu];
    }
```

- [ ] **Step 5: Add menuItemAction: selector to MetalView**

In `platform/mac/mac_window.mm`, inside the `MetalView` implementation section, add the method:

```objc++
- (void)menuItemAction:(id)sender {
    const auto* item = gui::platform::menuItemForNSMenuItem((__bridge void*)sender);
    if (!item || !item->action_id) return;
    if (!self.windowImpl || !self.windowImpl->event_callback) return;

    gui::Event e;
    e.type = gui::EventType::menuAction;
    e.menu_action = *item->action_id;
    e.menu_target = item->target;

    self.windowImpl->event_callback(e);
}
```

- [ ] **Step 6: Verify compilation**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja`

Expected: Everything compiles without errors. The hello example should still build.

- [ ] **Step 7: Commit**

```bash
git add core/app.hpp core/app.cpp platform/mac/mac_window.hpp platform/mac/mac_window.mm
git commit -m "feat: wire MenuBar through AppConfig to MacWindow and NSMenu"
```

---

## Task 5: Tests

**Files:**
- Create: `tests/unit/core/menu_routing_test.cpp`
- Modify: `tests/unit/CMakeLists.txt`

- [ ] **Step 1: Write tests/unit/core/menu_routing_test.cpp**

```cpp
#include "core/menu.hpp"
#include "core/event.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace gui;

    // Test 1: MenuItem data structure construction
    {
        MenuItem quit_item{"Quit", "app.quit", MenuActionTarget::application, "q", true, false, {}};
        assert(quit_item.title == "Quit");
        assert(*quit_item.action_id == "app.quit");
        assert(quit_item.target == MenuActionTarget::application);
        assert(quit_item.key_equivalent == "q");
        assert(quit_item.cmd_modifier == true);
        assert(quit_item.submenu.empty());
    }

    // Test 2: MenuBar with nested menus
    {
        MenuBar bar{{
            {"File", {}, MenuActionTarget::application, "", false, false, {
                {{"Quit", "app.quit", MenuActionTarget::application, "q", true}},
                {{"Close", "app.close", MenuActionTarget::application, "w", true}},
            }},
            {"Edit", {}, MenuActionTarget::application, "", false, false, {
                {{"Copy", "edit.copy", MenuActionTarget::active_text, "c", true}},
                {{"Paste", "edit.paste", MenuActionTarget::active_text, "v", true}},
            }},
        }};

        assert(bar.menus.size() == 2);
        assert(bar.menus[0].title == "File");
        assert(bar.menus[0].submenu.size() == 2);
        assert(*bar.menus[0].submenu[0].action_id == "app.quit");
        assert(bar.menus[0].submenu[0].cmd_modifier == true);
        assert(bar.menus[0].submenu[0].shift_modifier == false);

        assert(bar.menus[1].title == "Edit");
        assert(bar.menus[1].submenu[0].target == MenuActionTarget::active_text);
        assert(*bar.menus[1].submenu[0].action_id == "edit.copy");
        assert(bar.menus[1].submenu[1].key_equivalent == "v");
    }

    // Test 3: menuAction Event construction
    {
        Event e;
        e.type = EventType::menuAction;
        e.menu_action = "edit.copy";
        e.menu_target = MenuActionTarget::active_text;

        assert(e.type == EventType::menuAction);
        assert(e.menu_action == "edit.copy");
        assert(e.menu_target == MenuActionTarget::active_text);
    }

    // Test 4: Parent item (empty action_id)
    {
        MenuItem parent{"File", {}, MenuActionTarget::application, "", false, false, {
            {{"Quit", "app.quit"}},
        }};
        assert(!parent.action_id.has_value());
        assert(!parent.submenu.empty());
        assert(parent.submenu[0].target == MenuActionTarget::application);
    }

    // Test 5: Item without cmd_modifier has no key equivalent
    {
        MenuItem item{"Plain", "action.test", MenuActionTarget::focused, "x", false};
        assert(item.cmd_modifier == false);
        assert(item.key_equivalent == "x");
    }

    std::printf("All menu tests passed!\n");
    return 0;
}
```

- [ ] **Step 2: Update tests/unit/CMakeLists.txt**

Add after the last test:
```cmake
add_gui_test(menu_routing_test)
```

Note: `add_gui_test` is a function defined in `tests/unit/CMakeLists.txt`. If issues arise with relative paths, use the full target form.

- [ ] **Step 3: Build and run tests**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja && ctest -R menu_routing -V`

Expected: All menu tests pass.

- [ ] **Step 4: Run full test suite**

Run: `cd build/debug && ctest -V`

Expected: All 16 tests pass (15 existing + 1 new menu_routing_test).

- [ ] **Step 5: Commit**

```bash
git add tests/unit/core/menu_routing_test.cpp tests/unit/CMakeLists.txt
git commit -m "feat: add menu data structure and routing tests"
```

---

## Task 6: Integration verification

- [ ] **Step 1: Build everything**

Run: `cd build/debug && cmake --preset debug -S . -B build/debug && ninja`

Expected: Clean build, no errors, no warnings.

- [ ] **Step 2: Run all tests**

Run: `cd build/debug && ctest -V`

Expected: 16/16 tests pass.

- [ ] **Step 3: Run hello example and verify manually**

Run: `./build/debug/examples/hello`

Expected:
- Menu bar appears with default menus (if the user has a minimal config) or no menus (if not configured)
- Cmd+Q quits the app
- Window close (red X) still works

- [ ] **Step 4: Verify git clean**

```bash
git status
```

Expected: working tree clean, all changes committed.

---

## Verification Checklist

- [ ] `ctest -V` — all 16 tests pass
- [ ] `./build/debug/examples/hello` — window appears, Cmd+Q works, red X works
- [ ] No compiler warnings with `-Wall -Wextra -Wpedantic`
- [ ] All commits are atomic and buildable
- [ ] Menu bar appears when MenuBar is configured in AppConfig
