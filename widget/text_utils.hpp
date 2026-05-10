#pragma once
#include <CoreText/CoreText.h>
#include <string>

namespace gui {

inline float measureTextWidth(const std::string& text, float fontSize) {
    if (text.empty()) return 0;
    CFStringRef str = CFStringCreateWithCString(nullptr, text.c_str(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, fontSize, nullptr);
    if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"), fontSize, nullptr);
    CFStringRef keys[] = { kCTFontAttributeName };
    CFTypeRef values[] = { font };
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, (const void**)keys, (const void**)values,
        1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attrStr = CFAttributedStringCreate(nullptr, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(attrStr);
    CGFloat ascent, descent, leading;
    double w = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
    CFRelease(line); CFRelease(attrStr); CFRelease(attrs); CFRelease(font); CFRelease(str);
    return (float)w;
}

inline float textHeight(float fontSize) {
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, fontSize, nullptr);
    if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"), fontSize, nullptr);
    CGFloat ascent = CTFontGetAscent(font);
    CGFloat descent = CTFontGetDescent(font);
    CFRelease(font);
    return (float)(ascent + descent);
}

} // namespace gui
