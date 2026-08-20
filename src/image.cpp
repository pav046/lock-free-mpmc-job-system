#include "lockfree/image.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

namespace lockfree {
namespace {

std::string read_ppm_token(std::istream& input) {
    std::string token;
    char character = 0;

    while (input.get(character)) {
        if (character == '#') {
            input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        } else if (!std::isspace(static_cast<unsigned char>(character))) {
            token.push_back(character);
            break;
        }
    }

    while (input.get(character)) {
        if (std::isspace(static_cast<unsigned char>(character))) {
            if (character == '\r' && input.peek() == '\n') {
                input.get();
            }
            break;
        }
        token.push_back(character);
    }
    return token;
}

std::size_t parse_size(const std::string& token, const char* field) {
    if (token.empty()) {
        throw std::runtime_error(std::string("Missing PPM ") + field);
    }
    std::size_t parsed = 0;
    const auto value = std::stoull(token, &parsed);
    if (parsed != token.size() || value == 0 ||
        value > std::numeric_limits<std::size_t>::max()) {
        throw std::runtime_error(std::string("Invalid PPM ") + field);
    }
    return static_cast<std::size_t>(value);
}

}  // namespace

Image::Image(std::size_t width, std::size_t height)
    : width_(width), height_(height) {
    if (width != 0 && height >
                          std::numeric_limits<std::size_t>::max() / width / 3) {
        throw std::length_error("Image dimensions are too large");
    }
    pixels_.resize(width * height * 3);
}

Image Image::load_ppm(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Cannot open input image: " + path.string());
    }

    if (read_ppm_token(input) != "P6") {
        throw std::runtime_error("Only binary P6 PPM images are supported");
    }
    const auto width = parse_size(read_ppm_token(input), "width");
    const auto height = parse_size(read_ppm_token(input), "height");
    if (read_ppm_token(input) != "255") {
        throw std::runtime_error("Only 8-bit PPM images are supported");
    }

    Image image(width, height);
    input.read(reinterpret_cast<char*>(image.pixels_.data()),
               static_cast<std::streamsize>(image.pixels_.size()));
    if (input.gcount() != static_cast<std::streamsize>(image.pixels_.size())) {
        throw std::runtime_error("PPM pixel data is truncated");
    }
    return image;
}

void Image::save_ppm(const std::filesystem::path& path) const {
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        throw std::runtime_error("Cannot open output image: " + path.string());
    }
    output << "P6\n" << width_ << ' ' << height_ << "\n255\n";
    output.write(reinterpret_cast<const char*>(pixels_.data()),
                 static_cast<std::streamsize>(pixels_.size()));
    if (!output) {
        throw std::runtime_error("Failed to write image: " + path.string());
    }
}

Image Image::gradient(std::size_t width, std::size_t height) {
    Image image(width, height);
    for (std::size_t y = 0; y < height; ++y) {
        for (std::size_t x = 0; x < width; ++x) {
            image.at(x, y, 0) = static_cast<std::uint8_t>(
                width > 1 ? (255 * x) / (width - 1) : 0);
            image.at(x, y, 1) = static_cast<std::uint8_t>(
                height > 1 ? (255 * y) / (height - 1) : 0);
            image.at(x, y, 2) = static_cast<std::uint8_t>(
                255 - image.at(x, y, 0) / 2 - image.at(x, y, 1) / 2);
        }
    }
    return image;
}

std::uint8_t& Image::at(std::size_t x, std::size_t y,
                        std::size_t channel) {
    if (x >= width_ || y >= height_ || channel >= 3) {
        throw std::out_of_range("Image pixel coordinate is out of range");
    }
    return pixels_.at((y * width_ + x) * 3 + channel);
}

const std::uint8_t& Image::at(std::size_t x, std::size_t y,
                              std::size_t channel) const {
    if (x >= width_ || y >= height_ || channel >= 3) {
        throw std::out_of_range("Image pixel coordinate is out of range");
    }
    return pixels_.at((y * width_ + x) * 3 + channel);
}

void Image::blur_rows(Image& output, std::size_t first_row,
                      std::size_t last_row, std::size_t radius) const noexcept {
    for (std::size_t y = first_row; y < last_row; ++y) {
        const std::size_t min_y = y > radius ? y - radius : 0;
        const std::size_t max_y =
            radius > height_ - 1 - y ? height_ - 1 : y + radius;
        for (std::size_t x = 0; x < width_; ++x) {
            const std::size_t min_x = x > radius ? x - radius : 0;
            const std::size_t max_x =
                radius > width_ - 1 - x ? width_ - 1 : x + radius;

            for (std::size_t channel = 0; channel < 3; ++channel) {
                std::uint64_t sum = 0;
                std::size_t count = 0;
                for (std::size_t sample_y = min_y; sample_y <= max_y;
                     ++sample_y) {
                    for (std::size_t sample_x = min_x; sample_x <= max_x;
                         ++sample_x) {
                        sum += pixels_[(sample_y * width_ + sample_x) * 3 +
                                       channel];
                        ++count;
                    }
                }
                output.pixels_[(y * width_ + x) * 3 + channel] =
                    static_cast<std::uint8_t>(sum / count);
            }
        }
    }
}

}  // namespace lockfree


