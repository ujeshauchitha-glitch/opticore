#pragma once
// opticore/image.hpp
//
// Minimal, dependency-free image container. OptiCore's core stays free of
// heavyweight dependencies (see roadmap Year 1) — the OpenCV bridge lives
// separately under opencv/ and converts to/from this type (Year 2).

#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace opticore {

// 8-bit, interleaved-channel image (e.g. RGB, RGB=3 channels).
class Image {
public:
    Image() = default;

    Image(int width, int height, int channels)
        : width_(width), height_(height), channels_(channels),
          data_(static_cast<size_t>(width) * height * channels, 0) {}

    int width() const { return width_; }
    int height() const { return height_; }
    int channels() const { return channels_; }

    uint8_t* data() { return data_.data(); }
    const uint8_t* data() const { return data_.data(); }
    size_t size() const { return data_.size(); }

    // Pixel accessors. c is the channel index within [0, channels()).
    uint8_t& at(int x, int y, int c) {
        return data_[(static_cast<size_t>(y) * width_ + x) * channels_ + c];
    }
    uint8_t at(int x, int y, int c) const {
        return data_[(static_cast<size_t>(y) * width_ + x) * channels_ + c];
    }

    bool empty() const { return data_.empty(); }

    // --- Minimal PPM (P6) I/O so the pipeline is testable with zero deps ---
    static Image load_ppm(const std::string& path) {
        std::FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) throw std::runtime_error("opticore::Image::load_ppm: cannot open " + path);

        char magic[3] = {0};
        if (std::fscanf(f, "%2s", magic) != 1 || std::string(magic) != "P6") {
            std::fclose(f);
            throw std::runtime_error("opticore::Image::load_ppm: not a binary PPM (P6): " + path);
        }

        int w, h, maxval;
        if (std::fscanf(f, "%d %d %d", &w, &h, &maxval) != 3) {
            std::fclose(f);
            throw std::runtime_error("opticore::Image::load_ppm: malformed header: " + path);
        }
        std::fgetc(f); // consume single whitespace byte after header

        Image img(w, h, 3);
        size_t n = std::fread(img.data(), 1, img.size(), f);
        std::fclose(f);
        if (n != img.size()) {
            throw std::runtime_error("opticore::Image::load_ppm: truncated pixel data: " + path);
        }
        return img;
    }

    void save_ppm(const std::string& path) const {
        if (channels_ != 3) {
            throw std::runtime_error("opticore::Image::save_ppm: only 3-channel images supported");
        }
        std::FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) throw std::runtime_error("opticore::Image::save_ppm: cannot open " + path);
        std::fprintf(f, "P6\n%d %d\n255\n", width_, height_);
        std::fwrite(data_.data(), 1, data_.size(), f);
        std::fclose(f);
    }

private:
    int width_ = 0;
    int height_ = 0;
    int channels_ = 0;
    std::vector<uint8_t> data_;
};

}  // namespace opticore
