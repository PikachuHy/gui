#include "mac_window.hpp"
#include "event.hpp"
#include "text_input_host.hpp"
#include "render_object.hpp"
#include "event_decoder.hpp"
#include "menu_builder.hpp"
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <functional>
#include <exception>

@class MetalView;

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace gui::platform {

struct MacWindow::Impl {
    NSWindow* window = nil;
    MetalView* metal_view = nil;
    CAMetalLayer* metal_layer = nil;
    CVDisplayLinkRef display_link = nullptr;
    std::function<void()> frame_callback;
    std::function<void(Size)> resize_callback;
    std::function<void(const Event&)> event_callback;
    gui::TextInputHost* text_input_host = nullptr;
};

} // namespace gui::platform

// ─── Custom NSView that implements NSTextInputClient for IME support ───
@interface MetalView : NSView <NSTextInputClient>
@property (nonatomic) gui::platform::MacWindow::Impl* windowImpl;
@end

@implementation MetalView {
    NSRange _markedRange;
    NSRange _selectedRange;
}

- (BOOL)acceptsFirstResponder { return YES; }

- (gui::TextInputHost*)host {
    return self.windowImpl ? self.windowImpl->text_input_host : nullptr;
}

- (void)keyDown:(NSEvent*)event {
    auto* h = [self host];
    if (h) {
        [self interpretKeyEvents:@[event]];
    }
    [self captureEvent:event];
}

- (void)keyUp:(NSEvent*)event   { [self captureEvent:event]; }

- (void)flagsChanged:(NSEvent*)event {
    [self captureEvent:event];
}

- (void)captureEvent:(NSEvent*)nsEvent {
    if (!self.windowImpl || !self.windowImpl->event_callback) return;
    gui::Event e = gui::platform::EventDecoder::decodeNS(
        (__bridge void*)nsEvent, (__bridge void*)self);
    self.windowImpl->event_callback(e);
}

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

- (void)mouseDown:(NSEvent*)event      { [self captureEvent:event]; }
- (void)mouseUp:(NSEvent*)event        { [self captureEvent:event]; }
- (void)mouseMoved:(NSEvent*)event     { [self captureEvent:event]; }
- (void)mouseDragged:(NSEvent*)event   { [self captureEvent:event]; }
- (void)rightMouseDown:(NSEvent*)event { [self captureEvent:event]; }
- (void)rightMouseUp:(NSEvent*)event   { [self captureEvent:event]; }
- (void)scrollWheel:(NSEvent*)event    { [self captureEvent:event]; }

// MARK: - NSTextInputClient

- (void)insertText:(id)string replacementRange:(NSRange)replacementRange {
    try {
    auto* h = [self host];
    if (!h) return;

    NSString* str = nil;
    if ([string isKindOfClass:[NSAttributedString class]]) {
        str = [string string];
    } else {
        str = string;
    }

    std::string utf8 = [str UTF8String] ?: "";
    std::optional<std::pair<size_t, size_t>> rr;
    if (replacementRange.location != NSNotFound) {
        rr = {{replacementRange.location, replacementRange.location + replacementRange.length}};
    }

    h->insertText(utf8, rr);
    _markedRange = NSMakeRange(NSNotFound, 0);
    } catch (const std::exception& ex) {
        NSLog(@"[IME] insertText C++ exception: %s", ex.what());
    }
}

- (void)setMarkedText:(id)string selectedRange:(NSRange)selectedRange
     replacementRange:(NSRange)replacementRange {
    try {
        auto* h = [self host];
        if (!h) return;

        NSString* str = nil;
        if ([string isKindOfClass:[NSAttributedString class]]) {
            str = [string string];
        } else {
            str = string;
        }

        std::string utf8 = [str UTF8String] ?: "";
        std::optional<std::pair<size_t, size_t>> rr;
        if (replacementRange.location != NSNotFound) {
            rr = {{replacementRange.location, replacementRange.location + replacementRange.length}};
        }

        h->setMarkedText(utf8, {selectedRange.location, selectedRange.location + selectedRange.length}, rr);

        _markedRange = NSMakeRange(0, utf8.size());
        _selectedRange = selectedRange;
    } catch (const std::exception& ex) {
        NSLog(@"[IME] setMarkedText C++ exception: %s", ex.what());
    }
}

- (void)unmarkText {
    try {
    auto* h = [self host];
    if (h) h->unmarkText();
    _markedRange = NSMakeRange(NSNotFound, 0);
    } catch (const std::exception& ex) {
        NSLog(@"[IME] unmarkText C++ exception: %s", ex.what());
    }
}

- (BOOL)hasMarkedText {
    auto* h = [self host];
    return h ? h->hasMarkedText() : NO;
}

- (NSRange)markedRange {
    auto* h = [self host];
    if (!h || !h->hasMarkedText()) return NSMakeRange(NSNotFound, 0);
    auto r = h->markedRange();
    return NSMakeRange(r.first, r.second);
}

- (NSRange)selectedRange {
    try {
        auto* h = [self host];
        if (!h) return NSMakeRange(NSNotFound, 0);
        auto r = h->selectionRange();
        return NSMakeRange(r.first, r.second - r.first);
    } catch (const std::exception& ex) {
        NSLog(@"[IME] selectedRange C++ exception: %s", ex.what());
        return NSMakeRange(NSNotFound, 0);
    }
}

- (void)setSelectedRange:(NSRange)range {
    // no-op for now — cursor follows IME position
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    try {
        auto* h = [self host];
        if (!h) return NSZeroRect;
        if (actualRange) *actualRange = range;
        gui::Rect r = h->characterRect(range.location);
        // Accumulate parent offsets: characterRect returns local coords,
        // we need coordinates relative to the view's origin.
        auto* ro = h->renderObject();
        float abs_x = r.x, abs_y = r.y;
        for (auto* p = ro ? ro->parent() : nullptr; p; p = p->parent()) {
            abs_x += p->rect().x;
            abs_y += p->rect().y;
        }
        // Flip Y: our layout uses top-left origin (Y down), NSView uses
        // bottom-left origin (Y up).
        CGFloat flippedY = self.bounds.size.height - abs_y - r.height;
        NSRect viewRect = NSMakeRect(abs_x, flippedY, r.width, r.height);
        NSWindow* win = self.window;
        if (win) {
            viewRect = [self convertRect:viewRect toView:nil];
            viewRect = [win convertRectToScreen:viewRect];
        }
        return viewRect;
    } catch (const std::exception& ex) {
        NSLog(@"[IME] firstRectForCharacterRange C++ exception: %s", ex.what());
        return NSZeroRect;
    }
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    return NSNotFound;
}

- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range
                                                actualRange:(NSRangePointer)actualRange {
    try {
        auto* h = [self host];
        if (!h) return [[NSAttributedString alloc] init];
        std::string text = h->text();
        if (range.location >= text.size()) return [[NSAttributedString alloc] init];
        if (actualRange) *actualRange = range;
        size_t len = std::min((size_t)range.length, text.size() - range.location);
        NSString* substr = [NSString stringWithUTF8String:text.substr(range.location, len).c_str()];
        return [[NSAttributedString alloc] initWithString:substr ?: @""];
    } catch (const std::exception& ex) {
        NSLog(@"[IME] attributedSubstringForProposedRange C++ exception: %s", ex.what());
        return [[NSAttributedString alloc] init];
    }
}

- (void)doCommandBySelector:(SEL)selector {
    auto* h = self.windowImpl->text_input_host;
    if (!h) { return; }

    using Cmd = gui::EditingCommand;
    Cmd cmd;

    if (selector == @selector(moveLeft:))                    { cmd = Cmd::moveLeft; }
    else if (selector == @selector(moveRight:))              { cmd = Cmd::moveRight; }
    else if (selector == @selector(moveUp:))                 { cmd = Cmd::moveUp; }
    else if (selector == @selector(moveDown:))               { cmd = Cmd::moveDown; }
    else if (selector == @selector(moveToBeginningOfLine:))  { cmd = Cmd::moveToStartOfLine; }
    else if (selector == @selector(moveToEndOfLine:))        { cmd = Cmd::moveToEndOfLine; }
    else if (selector == @selector(moveLeftAndModifySelection:))   { cmd = Cmd::selectLeft; }
    else if (selector == @selector(moveRightAndModifySelection:))  { cmd = Cmd::selectRight; }
    else if (selector == @selector(selectAll:))              { cmd = Cmd::selectAll; }
    else if (selector == @selector(deleteBackward:))         { cmd = Cmd::deleteBackward; }
    else if (selector == @selector(deleteForward:))          { cmd = Cmd::deleteForward; }
    else if (selector == @selector(insertNewline:))          { cmd = Cmd::insertNewline; }
    else if (selector == @selector(cancelOperation:))        { cmd = Cmd::cancel; }
    else if (selector == @selector(copy:))  { cmd = Cmd::copy; }
    else if (selector == @selector(cut:))   { cmd = Cmd::cut; }
    else if (selector == @selector(paste:)) { cmd = Cmd::paste; }
    else if (selector == @selector(undo:))  { cmd = Cmd::undo; }
    else if (selector == @selector(redo:))  { cmd = Cmd::redo; }
    else { return; }

    if (h->performEditingCommand(cmd) && self.windowImpl->event_callback) {
        auto e = gui::Event{};
        e.type = gui::EventType::none;
        self.windowImpl->event_callback(e);
    }
}

- (NSArray*)validAttributesForMarkedText {
    return @[];
}

@end

namespace gui::platform {

static CVReturn displayLinkCallback(CVDisplayLinkRef, const CVTimeStamp*,
                                     const CVTimeStamp*, CVOptionFlags,
                                     CVOptionFlags*, void* context) {
    auto* impl = static_cast<MacWindow::Impl*>(context);
    if (impl->frame_callback) {
        dispatch_async(dispatch_get_main_queue(), ^{
            impl->frame_callback();
        });
    }
    return kCVReturnSuccess;
}

MacWindow::MacWindow() : impl_(std::make_unique<Impl>()) {}

MacWindow::~MacWindow() {
    if (impl_->display_link) {
        CVDisplayLinkStop(impl_->display_link);
        CVDisplayLinkRelease(impl_->display_link);
    }
}

void MacWindow::show(const WindowParams& params, const gui::MenuBar* menu_bar) {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];

    auto rect = NSMakeRect(0, 0, params.width, params.height);
    impl_->window = [[NSWindow alloc]
        initWithContentRect:rect
        styleMask:(NSWindowStyleMaskTitled |
                     NSWindowStyleMaskClosable |
                     NSWindowStyleMaskResizable)
        backing:NSBackingStoreBuffered
        defer:NO];

    [impl_->window setTitle:[NSString stringWithUTF8String:params.title]];

    impl_->metal_view = [[MetalView alloc] initWithFrame:rect];
    impl_->metal_view.windowImpl = impl_.get();
    impl_->metal_view.wantsLayer = YES;
    impl_->metal_layer = [CAMetalLayer layer];
    impl_->metal_layer.device = MTLCreateSystemDefaultDevice();
    impl_->metal_layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    impl_->metal_layer.framebufferOnly = NO;
    [impl_->metal_view setLayer:impl_->metal_layer];

    [impl_->window setContentView:impl_->metal_view];
    impl_->metal_view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

    // Register for resize notifications
    [[NSNotificationCenter defaultCenter]
        addObserverForName:NSViewFrameDidChangeNotification
        object:impl_->metal_view queue:nil
        usingBlock:^(NSNotification*) {
            CGSize drawableSize = impl_->metal_layer.bounds.size;
            impl_->metal_layer.drawableSize = CGSizeMake(
                drawableSize.width * impl_->metal_layer.contentsScale,
                drawableSize.height * impl_->metal_layer.contentsScale);
            if (impl_->resize_callback) {
                NSRect frame = [impl_->metal_view frame];
                impl_->resize_callback({(float)frame.size.width, (float)frame.size.height});
            }
        }];

    [impl_->window center];

    // Terminate app when window is closed (clicking the red X)
    [[NSNotificationCenter defaultCenter]
        addObserverForName:NSWindowWillCloseNotification
        object:impl_->window queue:nil
        usingBlock:^(NSNotification*) { [NSApp terminate:nil]; }];

    [impl_->window makeKeyAndOrderFront:nil];
    [impl_->window makeFirstResponder:impl_->metal_view];

    if (menu_bar && menu_bar->menus.size() > 0) {
        SEL action = @selector(menuItemAction:);
        NSMenu* main_menu = buildMenuBar(*menu_bar, (__bridge void*)impl_->metal_view, (void*)action);
        [NSApp setMainMenu:main_menu];
    }

    CVDisplayLinkCreateWithActiveCGDisplays(&impl_->display_link);
    CVDisplayLinkSetOutputCallback(impl_->display_link, displayLinkCallback,
                                    impl_.get());
    CVDisplayLinkStart(impl_->display_link);
}

void MacWindow::close() {
    if (impl_->window) {
        [impl_->window close];
        impl_->window = nil;
    }
}

void* MacWindow::nativeHandle() const {
    return (__bridge void*)impl_->window;
}

void* MacWindow::metalLayer() const {
    return (__bridge void*)impl_->metal_layer;
}

Size MacWindow::contentSize() const {
    if (!impl_->metal_view) return {800, 600};
    NSRect frame = [impl_->metal_view frame];
    return {(float)frame.size.width, (float)frame.size.height};
}

void MacWindow::setResizeCallback(std::function<void(Size)> callback) {
    impl_->resize_callback = std::move(callback);
}

void MacWindow::startAnimating() {
    if (impl_->display_link && !CVDisplayLinkIsRunning(impl_->display_link)) {
        CVDisplayLinkStart(impl_->display_link);
    }
}

void MacWindow::stopAnimating() {
    if (impl_->display_link && CVDisplayLinkIsRunning(impl_->display_link)) {
        CVDisplayLinkStop(impl_->display_link);
    }
}

void MacWindow::requestFrame() {
    startAnimating();
}

void MacWindow::setFrameCallback(std::function<void()> callback) {
    impl_->frame_callback = std::move(callback);
}

void MacWindow::setEventCallback(std::function<void(const Event&)> callback) {
    impl_->event_callback = std::move(callback);
}

void MacWindow::run() {
    [NSApp run];
}

void MacWindow::setTextInputHost(gui::TextInputHost* host) {
    impl_->text_input_host = host;
}

} // namespace gui::platform

#pragma clang diagnostic pop
