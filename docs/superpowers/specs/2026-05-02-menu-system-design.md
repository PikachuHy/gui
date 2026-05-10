# Menu System Design

Add a cross-platform menu bar and keyboard shortcut system. Menu items fire into the existing Event dispatch pipeline with routing rules that mirror the macOS responder chain.

## API

### MenuBar and MenuItem (`core/menu.hpp`)

```cpp
namespace gui {

using MenuActionId = std::string;  // e.g. "app.quit", "edit.copy"

enum class MenuActionTarget {
    application,   // root-level app events (quit, hide, preferences)
    focused,       // currently focused RenderObject (copy, select-all)
    active_text,   // activeTextInputHost specifically (cut, paste, delete)
};

struct MenuItem {
    std::string title;
    MenuActionId action_id;
    std::string key_equivalent;  // e.g. "q", "w", "," — platform layer maps to modifiers
    MenuActionTarget target = MenuActionTarget::application;
    bool cmd_modifier = true;    // Cmd on macOS, Ctrl on Windows/Linux
    bool shift_modifier = false;
    std::vector<MenuItem> submenu; // empty = leaf item
};

struct MenuBar {
    std::vector<MenuItem> menus; // top-level menus: File, Edit, View, etc.
};

} // namespace gui
```

MenuBar is set via `AppConfig::menu_bar`. The App passes it to the platform layer during `show()`.

### Event Integration (`core/event.hpp` additions)

```cpp
struct Event {
    // ... existing fields ...
    MenuActionId menu_action;       // set when type == menuAction
    MenuActionTarget menu_target;   // routing hint
};
```

`EventType::menuAction` is added to the enum. Menu events have no position — routing is purely by `menu_target`.

### Routing Logic (`core/app.cpp` — processEvents)

When `event.type == menuAction`:

| menu_target | Routes to |
|---|---|
| `application` | `config.onEvent(e)` directly |
| `active_text` | Handler on `active_text_input->renderObject()`, if set |
| `focused` | Walk up from current focus node; first handler wins; fall through to `onEvent` |

## macOS Backend (`platform/mac/`)

### NSMenu Construction

A `MenuBuilder` class (or free function) recursively converts `MenuBar` → NSMenu/NSMenuItem:

- Top-level `MenuItem` entries become NSMenu items in `NSApp.mainMenu`
- Nested `MenuItem::submenu` entries become NSMenu attached to the parent NSMenuItem
- `key_equivalent + cmd_modifier + shift_modifier` → `NSMenuItem.keyEquivalent` + `keyEquivalentModifierMask`
- Leaf items target a single selector `menuItemAction:`; the NSMenuItem* is stored in a lookup map (NSMapTable or representedObject wrapper) keyed to retrieve the `MenuItem` data

### Selector to Event Flow

```
NSMenuItem clicked / key equivalent pressed
  → menuItemAction: selector fires
  → Look up MenuItem from NSMenuItem*
  → Build Event{type=menuAction, menu_action=..., menu_target=...}
  → Call MacWindow::event_callback(e)
  → App::processEvents dispatches per routing table above
```

### Special Items

Three action_ids bypass the Event pipeline and map directly to AppKit:

| action_id | Native |
|---|---|
| `app.quit` | `[NSApp terminate:]` |
| `app.hide` | `[NSApp hide:]` |
| `app.hide_others` | `[NSApp hideOtherApplications:]` |

These are wired to their NSMenuItem's action/target during menu construction, not to `menuItemAction:`.

### Key Equivalent Mapping

`key_equivalent` is used as `NSMenuItem.keyEquivalent` (the literal character). `cmd_modifier` → `NSEventModifierFlagCommand`. `shift_modifier` → `NSEventModifierFlagShift`. Other modifiers can be added later.

## Testing

### Unit Tests (headless)

1. **Data structure:** Construct MenuBar/MenuItem, verify fields
2. **Routing:** Simulate processEvents with menuAction events, verify application/focused/active_text targets reach the correct handler

### Integration Tests (macOS, manual)

1. Run hello with a configured MenuBar
2. Verify menu bar appears
3. Verify Cmd+Q quits
4. Verify Cmd+C fires `edit.copy` through onEvent
5. Verify key equivalents display next to menu items

## Non-Goals (YAGNI)

- Dynamic menu updates (menu bar is static after construction)
- Menu item validation (enable/disable)
- Menu item state (checked/unchecked toggle items)
- Services menu or Window menu generation
- Windows/Linux backends (API is cross-platform, backends deferred)
