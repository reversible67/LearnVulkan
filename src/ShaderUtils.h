#pragma once

#include <filesystem>
#include <vector>

std::vector<char> readBinaryFile(const std::filesystem::path& filePath);
