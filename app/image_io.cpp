#include "image_io.h"

#include <cstddef>
#include <memory>
#include <stdexcept>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

std::vector<unsigned char> load_image(const std::string& path, int& width, int& height) {
    int source_channels = 0;

    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> data(stbi_load(path.c_str(), &width, &height, 
    &source_channels, STBI_rgb), &stbi_image_free);

    if (!data) {
        throw std::runtime_error("Cannot load image: " + path);
    }

    const std::size_t size = width * height * 3;
    return std::vector<unsigned char>(data.get(), data.get() + size);
}

bool save_png(const std::string& path, const lockfree::Image& blurred) {
    return stbi_write_png(
        path.c_str(),
        static_cast<int>(blurred.width()),
        static_cast<int>(blurred.height()),
        3,
        blurred.data(),
        0
    );
}