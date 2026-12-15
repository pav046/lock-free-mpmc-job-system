#pragma once

#include "lockfree/thread_pool.cpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <future>
#include <utility>

namespace lockfree {

class Image {
private:
    std::size_t width_{0};
    std::size_t height_{0};
    std::vector<std::uint8_t> pixels_;

    void blur_rows(Image& output, std::size_t first_row, std::size_t last_row, std::size_t radius) const {
        for (std::size_t y = first_row; y < last_row; ++y) {
            const std::size_t min_y = y > radius ? y - radius : 0;
            const std::size_t max_y = radius > height_ - 1 - y ? height_ - 1 : y + radius;
            for (std::size_t x = 0; x < width_; ++x) {
                const std::size_t min_x = x > radius ? x - radius : 0;
                const std::size_t max_x = radius > width_ - 1 - x ? width_ - 1 : x + radius;

                for (std::size_t channel = 0; channel < 3; ++channel) {
                    std::uint64_t sum = 0;
                    std::size_t count = 0;
                    for (std::size_t sample_y = min_y; sample_y <= max_y; ++sample_y) {
                        for (std::size_t sample_x = min_x; sample_x <= max_x; ++sample_x) {
                            sum += pixels_[(sample_y * width_ + sample_x) * 3 + channel]; ++count;
                        }
                    }
                    output.pixels_[(y * width_ + x) * 3 + channel] = static_cast<std::uint8_t>(sum / count);
                }
            }
        }
    }

public:
    Image(std::size_t width, std::size_t height, std::vector<std::uint8_t> pixels = {})
    : width_(width), height_(height), pixels_(std::move(pixels)){
        pixels_.resize(width * height * 3);
    }

    template <std::size_t QueueCapacity>
    Image box_blur(ThreadPool<QueueCapacity>& pool, std::size_t radius = 2, std::size_t rows_per_job = 16) const {
        Image output(width_, height_);
        const std::size_t job_count = height_ / rows_per_job + (height_ % rows_per_job != 0);
        std::vector<std::future<void>> jobs(job_count);

        pool.run_producers([&](std::size_t id, std::size_t count) {
            for (std::size_t block = id; block < job_count; block += count) {
                const std::size_t first_row = block * rows_per_job;
                const std::size_t last_row = std::min(height_, first_row + rows_per_job);

                jobs[block] = pool.submit(
                    [this, &output, first_row, last_row, radius] {
                        blur_rows(output, first_row, last_row, radius);
                    });
            }
        });

        for (auto& job : jobs) {
            job.get();
        }

        return output;
    }

    std::size_t width() const { return width_; }
    std::size_t height() const { return height_; }

    std::uint8_t& at(std::size_t x, std::size_t y,std::size_t channel) {
        if (x >= width_ || y >= height_ || channel >= 3) {
            throw std::out_of_range("Image pixel coordinate is out of range");
        }
        return pixels_.at((y * width_ + x) * 3 + channel);
    }

    const std::uint8_t& at(std::size_t x, std::size_t y, std::size_t channel) const {
        if (x >= width_ || y >= height_ || channel >= 3) {
            throw std::out_of_range("Image pixel coordinate is out of range");
        }
        return pixels_.at((y * width_ + x) * 3 + channel);
    }

    const std::uint8_t* data() const {
        return pixels_.data();
    }
};

}  // namespace lockfree

