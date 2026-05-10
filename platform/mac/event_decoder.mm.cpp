#include "event_decoder.hpp"
#import <Cocoa/Cocoa.h>

namespace gui::platform {

Event EventDecoder::decodeNS(void* ns_event_ptr, void* view_ptr) {
    NSEvent* ns_event = (__bridge NSEvent*)ns_event_ptr;
    NSView* view = (__bridge NSView*)view_ptr;
    Event e;

    NSPoint loc = [view convertPoint:[ns_event locationInWindow] fromView:nil];
    float flipped_y = (float)(view.bounds.size.height - loc.y);
    e.position = {(float)loc.x, flipped_y};

    NSEventModifierFlags flags = [ns_event modifierFlags];
    e.shift_down = (flags & NSEventModifierFlagShift) != 0;
    e.ctrl_down  = (flags & NSEventModifierFlagControl) != 0;
    e.alt_down   = (flags & NSEventModifierFlagOption) != 0;
    e.cmd_down   = (flags & NSEventModifierFlagCommand) != 0;

    switch ([ns_event type]) {
        case NSEventTypeLeftMouseDown:
            e.type = EventType::mouseDown; e.button = 0; break;
        case NSEventTypeLeftMouseUp:
            e.type = EventType::mouseUp; e.button = 0; break;
        case NSEventTypeRightMouseDown:
            e.type = EventType::mouseDown; e.button = 1; break;
        case NSEventTypeRightMouseUp:
            e.type = EventType::mouseUp; e.button = 1; break;
        case NSEventTypeMouseMoved:
            e.type = EventType::mouseMove; break;
        case NSEventTypeLeftMouseDragged:
        case NSEventTypeRightMouseDragged:
            e.type = EventType::mouseDrag; break;
        case NSEventTypeKeyDown:
            e.type = EventType::keyDown; e.key_code = (int)[ns_event keyCode]; break;
        case NSEventTypeKeyUp:
            e.type = EventType::keyUp; e.key_code = (int)[ns_event keyCode]; break;
        case NSEventTypeScrollWheel:
            e.type = EventType::scroll;
            e.scroll_delta_x = (float)[ns_event scrollingDeltaX];
            e.scroll_delta_y = (float)[ns_event scrollingDeltaY];
            break;
        default:
            e.type = EventType::none; break;
    }

    return e;
}

} // namespace gui::platform
