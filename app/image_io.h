#pragma once

#include "lockfree/image.cpp"

#include <string>
#include <vector>

std::vector<unsigned char> load_image(const std::string& path, int& width, int& height);
bool save_png(const std::string& path, const lockfree::Image& blurred);