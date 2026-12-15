#include "lockfree/image.cpp"
#include "image_io.h"

#include <chrono>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <thread>
#include <string>
#include <utility>

int main(int argc, char** argv) {
    if (argc != 6){
        std::cerr << "Invalid number of parameters" << "\n";
        return 1;
    }

    try {
        const std::string path = argv[1];
        const int producers = std::stoi(argv[2]);
        const int workers = std::stoi(argv[3]);
        const int radius = std::stoi(argv[4]);
        const int rows_per_job = std::stoi(argv[5]);
        if (producers < 1 || workers < 1){
            std::cerr << "Invalid numbers of producers/workers" << "\n";
            return 1;
        }
        int height, width;
        auto data = load_image(path, width, height);
        lockfree::Image image(width, height, std::move(data));
        lockfree::ThreadPool<> pool(producers, workers);

        const auto started = std::chrono::steady_clock::now();
        auto blurred = image.box_blur(pool, radius, rows_per_job);
        const auto elapsed = std::chrono::steady_clock::now() - started;
        save_png("blurred.png", blurred);

        std::cout << "Time ms: " << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}

