#pragma once
#include "painter.hpp"
#include <vector>
#include <cstdint>
#include <cstddef>

namespace gui::testing {

class RasterPainter : public Painter {
public:
    explicit RasterPainter(int width, int height);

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

    const std::vector<uint8_t>& pixels() const { return pixels_; }
    int width() const { return width_; }
    int height() const { return height_; }

    uint64_t checksum() const;

private:
    int width_;
    int height_;
    std::vector<uint8_t> pixels_;

    struct State {
        float translate_x = 0;
        float translate_y = 0;
        Rect clip;
        bool has_clip = false;
    };
    std::vector<State> state_stack_;

    struct CachedImage {
        std::vector<uint8_t> pixels;
        int width = 0;
        int height = 0;
    };
    std::vector<CachedImage> image_cache_;

    void setPixel(int x, int y, Color color);
};

} // namespace gui::testing
