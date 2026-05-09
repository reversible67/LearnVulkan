#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

struct LoadedImage {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<std::uint8_t> pixels;
};

bool loadPpmImage(const std::filesystem::path& filePath, LoadedImage& outImage);
