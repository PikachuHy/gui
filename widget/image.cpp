#include "image.hpp"
#include <cstdio>
#include <cstring>

extern "C" {
#include <png.h>
#include <jpeglib.h>
}

namespace gui {

// --- PNG decoding ---
static std::unique_ptr<uint8_t[]> decodePNG(const std::string& path,
                                              uint32_t& out_width, uint32_t& out_height) {
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return nullptr;

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png_ptr) { fclose(fp); return nullptr; }

    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) { png_destroy_read_struct(&png_ptr, nullptr, nullptr); fclose(fp); return nullptr; }

    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
        fclose(fp);
        return nullptr;
    }

    png_init_io(png_ptr, fp);
    png_read_info(png_ptr, info_ptr);

    uint32_t w = png_get_image_width(png_ptr, info_ptr);
    uint32_t h = png_get_image_height(png_ptr, info_ptr);
    png_byte color_type = png_get_color_type(png_ptr, info_ptr);

    if (color_type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY && png_get_bit_depth(png_ptr, info_ptr) < 8)
        png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png_ptr);
    if (color_type == PNG_COLOR_TYPE_RGB || color_type == PNG_COLOR_TYPE_GRAY)
        png_set_add_alpha(png_ptr, 0xFF, PNG_FILLER_AFTER);
    if (color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(png_ptr);

    png_read_update_info(png_ptr, info_ptr);

    auto pixels = std::make_unique<uint8_t[]>(w * h * 4);
    std::vector<png_bytep> rows(h);
    for (uint32_t y = 0; y < h; y++)
        rows[y] = pixels.get() + y * w * 4;

    png_read_image(png_ptr, rows.data());
    png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
    fclose(fp);

    out_width = w;
    out_height = h;
    return pixels;
}

// --- JPEG decoding ---
static std::unique_ptr<uint8_t[]> decodeJPEG(const std::string& path,
                                               uint32_t& out_width, uint32_t& out_height) {
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return nullptr;

    jpeg_decompress_struct cinfo;
    jpeg_error_mgr jerr;
    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, fp);

    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        jpeg_destroy_decompress(&cinfo);
        fclose(fp);
        return nullptr;
    }

    jpeg_start_decompress(&cinfo);
    uint32_t w = cinfo.output_width;
    uint32_t h = cinfo.output_height;

    auto pixels = std::make_unique<uint8_t[]>(w * h * 4);
    auto row = std::make_unique<JSAMPLE[]>(w * cinfo.output_components);

    for (uint32_t y = 0; y < h; y++) {
        JSAMPROW row_ptr = row.get();
        jpeg_read_scanlines(&cinfo, &row_ptr, 1);
        uint8_t* dst = pixels.get() + y * w * 4;
        for (uint32_t x = 0; x < w; x++) {
            if (cinfo.output_components >= 3) {
                dst[x * 4 + 0] = row[x * cinfo.output_components + 0];
                dst[x * 4 + 1] = row[x * cinfo.output_components + 1];
                dst[x * 4 + 2] = row[x * cinfo.output_components + 2];
                dst[x * 4 + 3] = cinfo.output_components >= 4 ? row[x * cinfo.output_components + 3] : 255;
            } else {
                dst[x * 4 + 0] = dst[x * 4 + 1] = dst[x * 4 + 2] = row[0];
                dst[x * 4 + 3] = 255;
            }
        }
    }

    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    fclose(fp);

    out_width = w;
    out_height = h;
    return pixels;
}

// --- Public API ---
std::unique_ptr<uint8_t[]> decodeImageFile(const std::string& path,
                                             uint32_t& out_width, uint32_t& out_height) {
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return nullptr;
    uint8_t header[3];
    size_t n = fread(header, 1, 3, fp);
    fclose(fp);
    if (n < 3) return nullptr;

    if (header[0] == 0x89 && header[1] == 'P' && header[2] == 'N')
        return decodePNG(path, out_width, out_height);

    if (header[0] == 0xFF && header[1] == 0xD8 && header[2] == 0xFF)
        return decodeJPEG(path, out_width, out_height);

    return nullptr;
}

// --- ImageRenderObject ---
ImageRenderObject::ImageRenderObject(std::string path, float width, float height)
    : path_(std::move(path)), specified_w_(width), specified_h_(height) {}

void ImageRenderObject::setPath(std::string path) {
    path_ = std::move(path);
    needs_decode_ = true;
    decoded_ = false;
    uploaded_ = false;
    img_width_ = 0;
    img_height_ = 0;
    markNeedsLayout();
}

void ImageRenderObject::setSize(float width, float height) {
    specified_w_ = width;
    specified_h_ = height;
    markNeedsLayout();
}

void ImageRenderObject::layout(Constraints c) {
    if (needs_decode_ && !path_.empty()) {
        auto pixels = decodeImageFile(path_, img_width_, img_height_);
        if (pixels) {
            decoded_pixels_ = std::move(pixels);
            decoded_ = true;
        }
        needs_decode_ = false;
    }

    float w = specified_w_ > 0 ? specified_w_ : (decoded_ ? (float)img_width_ : 0);
    float h = specified_h_ > 0 ? specified_h_ : (decoded_ ? (float)img_height_ : 0);

    if (w > 0 || h > 0) {
        Size s = c.constrain({w, h});
        rect_ = Rect{0, 0, s.width, s.height};
    }
    clearLayoutDirty();
}

void ImageRenderObject::paint(Painter& p) {
    if (decoded_ && !uploaded_) {
        p.loadImage(img_, decoded_pixels_.get());
        uploaded_ = true;
        decoded_pixels_.reset();
    }
    if (uploaded_) {
        p.drawImage(img_, rect_);
    }
    clearPaintDirty();
}

} // namespace gui
