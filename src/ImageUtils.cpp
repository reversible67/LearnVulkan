#include "ImageUtils.h"

#include <fstream>
#include <string>

bool loadPpmImage(const std::filesystem::path& filePath, LoadedImage& outImage) {
    std::ifstream file(filePath);
    if (!file) {
        return false;
    }

    std::string magic;
    file >> magic;
    if (magic != "P3") {
        return false;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t maxValue = 0;
    file >> width >> height >> maxValue;
    if (!file || width == 0 || height == 0 || maxValue == 0) {
        return false;
    }

    outImage.width = width;
    outImage.height = height;
    outImage.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

    for (uint32_t i = 0; i < width * height; ++i) {
        uint32_t red = 0;
        uint32_t green = 0;
        uint32_t blue = 0;
        file >> red >> green >> blue;
        if (!file) {
            return false;
        }

        const size_t baseIndex = static_cast<size_t>(i) * 4;
        outImage.pixels[baseIndex + 0] = static_cast<std::uint8_t>((red * 255u) / maxValue);
        outImage.pixels[baseIndex + 1] = static_cast<std::uint8_t>((green * 255u) / maxValue);
        outImage.pixels[baseIndex + 2] = static_cast<std::uint8_t>((blue * 255u) / maxValue);
        outImage.pixels[baseIndex + 3] = 255;
    }

    return true;
}
