#pragma once
#include "painter.hpp"
#include <memory>

#ifdef __OBJC__
@class MTLDevice;
@class MTLCommandQueue;
@class CAMetalLayer;
@protocol MTLCommandBuffer;
@protocol MTLRenderCommandEncoder;
@protocol MTLBuffer;
@protocol MTLLibrary;
@protocol MTLRenderPipelineState;
#else
using id = void*;
#endif

namespace gui::metal {

class MetalPainter : public Painter {
public:
    MetalPainter(void* device, void* layer);
    ~MetalPainter() override;

    bool beginFrame();
    void endFrame();

    void save() override;
    void restore() override;
    void translate(float x, float y) override;
    void clipRect(Rect rect) override;

    void fillRect(Rect rect, Color color) override;
    void fillRoundedRect(Rect rect, float cornerRadius, Color color) override;
    void fillCircle(Point center, float radius, Color color) override;
    void fillPath(const Path& path, Color color) override;
    void drawText(const TextRun& run, Point origin) override;
    void drawSelection(Rect rect, Color color) override;
    void drawMarkedTextUnderline(Rect rect, Color color) override;
    void drawImage(const Image& img, Rect dst) override;
    void loadImage(Image& img, const uint8_t* rgba_pixels) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace gui::metal
