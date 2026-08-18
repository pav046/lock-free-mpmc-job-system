#pragma once

#include "lockfree/thread_pool.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace lockfree {

class Image {
public:
    Image() = default;
    Image(std::size_t width, std::size_t height);

    [[nodiscard]] static Image load_ppm(const std::filesystem::path& path);
    void save_ppm(const std::filesystem::path& path) const;

    [[nodiscard]] static Image gradient(std::size_t width, std::size_t height);

    template <std::size_t QueueCapacity>
    [[nodiscard]] Image box_blur(ThreadPool<QueueCapacity>& pool,
                                 std::size_t radius = 2,
                                 std::size_t rows_per_job = 16) const {
        if (radius == 0 || width_ == 0 || height_ == 0) {
            return *this;
        }
        if (rows_per_job == 0) {
            rows_per_job = 1;
        }

        Image output(width_, height_);
        std::vector<std::future<void>> jobs;

        for (std::size_t first_row = 0; first_row < height_;
             first_row += rows_per_job) {
            const std::size_t last_row =
                std::min(height_, first_row + rows_per_job);
            jobs.emplace_back(pool.submit(
                [this, &output, first_row, last_row, radius] {
                    blur_rows(output, first_row, last_row, radius);
                }));
        }

        for (auto& job : jobs) {
            job.get();
        }
        return output;
    }

    [[nodiscard]] std::size_t width() const noexcept { return width_; }
    [[nodiscard]] std::size_t height() const noexcept { return height_; }

    [[nodiscard]] std::uint8_t& at(std::size_t x, std::size_t y,
                                   std::size_t channel);
    [[nodiscard]] const std::uint8_t& at(std::size_t x, std::size_t y,
                                         std::size_t channel) const;

private:
    void blur_rows(Image& output, std::size_t first_row,
                   std::size_t last_row, std::size_t radius) const noexcept;

    std::size_t width_{0};
    std::size_t height_{0};
    std::vector<std::uint8_t> pixels_;
};

}  // namespace lockfree

