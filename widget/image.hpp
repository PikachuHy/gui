#pragma once
#include "render_object.hpp"
#include <string>
#include <memory>
#include <cstdint>

namespace gui {

class ImageRenderObject : public LeafRenderObject {
public:
    explicit ImageRenderObject(std::string path = "",
                                float width = 0, float height = 0);

    void setPath(std::string path);
    void setSize(float width, float height);

    void layout(Constraints c) override;
    void paint(Painter& p) override;

    bool isDecoded() const { return decoded_; }
    bool isLoaded() const { return uploaded_; }
    float imageWidth() const { return (float)img_width_; }
    float imageHeight() const { return (float)img_height_; }

private:
    std::string path_;
    float specified_w_;
    float specified_h_;
    uint32_t img_width_ = 0;
    uint32_t img_height_ = 0;
    bool decoded_ = false;
    bool uploaded_ = false;
    bool needs_decode_ = true;
    std::unique_ptr<uint8_t[]> decoded_pixels_;
    Image img_;
};

std::unique_ptr<uint8_t[]> decodeImageFile(
    const std::string& path,
    uint32_t& out_width,
    uint32_t& out_height);

} // namespace gui
