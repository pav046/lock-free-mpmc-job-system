#include "lockfree/image.hpp"

#include <chrono>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <thread>

int main(int argc, char** argv) {
    try {
        if (argc > 3) {
            std::cerr << "Usage: " << argv[0] << " [input.ppm] [output.ppm]\n";
            return 2;
        }

        const std::filesystem::path output_path =
            argc == 3 ? argv[2] : "blurred.ppm";
        lockfree::Image image = argc >= 2
                                    ? lockfree::Image::load_ppm(argv[1])
                                    : lockfree::Image::gradient(1280, 720);

        lockfree::ThreadPool<> pool;
        const auto started = std::chrono::steady_clock::now();
        auto blurred = image.box_blur(pool, 3, 12);
        const auto elapsed = std::chrono::steady_clock::now() - started;
        blurred.save_ppm(output_path);

        std::cout << "Processed " << image.width() << 'x' << image.height()
                  << " image using " << pool.thread_count() << " threads in "
                  << std::chrono::duration_cast<std::chrono::milliseconds>(
                         elapsed)
                         .count()
                  << " ms\nSaved to " << output_path << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}

