#include "mac_clipboard.hpp"
#import <AppKit/NSPasteboard.h>

namespace gui::platform {

std::string MacClipboard::getText() {
    NSPasteboard* pb = [NSPasteboard generalPasteboard];
    NSString* str = [pb stringForType:NSPasteboardTypeString];
    return str ? [str UTF8String] : "";
}

void MacClipboard::setText(const std::string& utf8) {
    NSPasteboard* pb = [NSPasteboard generalPasteboard];
    [pb clearContents];
    [pb setString:[NSString stringWithUTF8String:utf8.c_str()]
          forType:NSPasteboardTypeString];
}

} // namespace gui::platform
