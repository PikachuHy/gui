#include "menu_builder.hpp"
#import <Cocoa/Cocoa.h>
#include <unordered_map>

namespace gui::platform {

namespace {

// NSMapTable: NSMenuItem* → MenuItem* (heap-allocated)
NSMapTable* item_map() {
    static NSMapTable* map = []{
        return [[NSMapTable alloc]
            initWithKeyOptions:NSPointerFunctionsOpaquePersonality
            valueOptions:NSPointerFunctionsOpaquePersonality
            capacity:32];
    }();
    return map;
}

void buildMenu(NSMenu* menu, const std::vector<MenuItem>& items,
               id target, SEL action) {
    for (const auto& item : items) {
        // Separator: empty title with no action
        if (item.title.empty() && !item.action_id) {
            [menu addItem:[NSMenuItem separatorItem]];
            continue;
        }

        NSString* title = [NSString stringWithUTF8String:item.title.c_str()];
        SEL item_action = nullptr;
        NSString* key_eq = @"";

        if (item.submenu.empty()) {
            // Leaf item
            if (item.action_id) {
                const auto& aid = *item.action_id;
                if (aid == "app.quit") {
                    NSMenuItem* ns_item = [[NSMenuItem alloc]
                        initWithTitle:title action:@selector(terminate:) keyEquivalent:@"q"];
                    [ns_item setKeyEquivalentModifierMask:NSEventModifierFlagCommand];
                    [menu addItem:ns_item];
                    continue;
                } else if (aid == "app.hide") {
                    NSMenuItem* ns_item = [[NSMenuItem alloc]
                        initWithTitle:title action:@selector(hide:) keyEquivalent:@"h"];
                    [ns_item setKeyEquivalentModifierMask:NSEventModifierFlagCommand];
                    [menu addItem:ns_item];
                    continue;
                } else if (aid == "app.hide_others") {
                    NSMenuItem* ns_item = [[NSMenuItem alloc]
                        initWithTitle:title action:@selector(hideOtherApplications:)
                        keyEquivalent:@"h"];
                    [ns_item setKeyEquivalentModifierMask:
                        NSEventModifierFlagCommand | NSEventModifierFlagOption];
                    [menu addItem:ns_item];
                    continue;
                }
            }
            item_action = action;
            key_eq = [NSString stringWithUTF8String:item.key_equivalent.c_str()];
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

        // Store MenuItem copy for runtime dispatch
        auto* stored = new MenuItem(item);
        [item_map() setObject:[NSValue valueWithPointer:stored]
                       forKey:(__bridge id)ns_item];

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

NSMenu* buildMenuBar(const MenuBar& bar, void* target, void* action) {
    NSMenu* main_menu = [[NSMenu alloc] init];
    buildMenu(main_menu, bar.menus, (__bridge id)target, (SEL)action);
    return main_menu;
}

const MenuItem* menuItemForNSMenuItem(void* ns_menu_item) {
    NSMenuItem* ns_item = (__bridge NSMenuItem*)ns_menu_item;
    NSValue* val = (__bridge NSValue*)[item_map() objectForKey:(__bridge id)ns_item];
    if (!val) return nullptr;
    return static_cast<const MenuItem*>([val pointerValue]);
}

} // namespace gui::platform
