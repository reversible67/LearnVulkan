#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include "src/VulkanApp.h"

#include <filesystem>

int main(int argc, char** argv) {
    const std::filesystem::path executablePath = argc > 0
        ? std::filesystem::path(argv[0])
        : std::filesystem::current_path() / "VulkanTriangle.exe";

    VulkanApp app(executablePath);
    return app.run();
}