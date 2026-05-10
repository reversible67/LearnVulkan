#pragma once

#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>

#include <cstdint>
#include <filesystem>
#include <vector>

class VulkanApp {
public:
    explicit VulkanApp(const std::filesystem::path& executablePath);
    ~VulkanApp();

    int run();

private:
    bool initWindow();
    bool initVulkan();
    bool createInstance();
    bool createSurface();
    bool pickPhysicalDevice();
    bool createLogicalDevice();
    bool createSwapchain();
    bool createImageViews();
    bool createRenderPass();
    bool createDescriptorSetLayout();
    bool createGraphicsPipeline();
    bool createFramebuffers();
    bool createVertexBuffer();
    bool createCommandPool();
    bool createTextureResources();
    bool createDescriptorPool();
    bool createDescriptorSet();
    bool createCommandBuffers();
    bool recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex);
    bool createSyncObjects();
    bool mainLoop();
    bool drawFrame();
    bool recreateSwapchain();
    void cleanupSwapchainResources();
    void resetPreviewState();
    void clampPreviewState();
    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const;
    bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory);
    bool createImage(uint32_t width, uint32_t height, VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage, VkMemoryPropertyFlags properties, VkImage& image, VkDeviceMemory& imageMemory);
    VkImageView createImageView(VkImage image, VkFormat format) const;
    VkCommandBuffer beginSingleTimeCommands();
    bool endSingleTimeCommands(VkCommandBuffer commandBuffer);
    bool transitionImageLayout(VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout);
    bool copyBufferToImage(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height);
    void cleanup();

    static void handleWindowClose(GLFWwindow* window);
    static void handleFramebufferResize(GLFWwindow* window, int width, int height);
    static void handleScroll(GLFWwindow* window, double xOffset, double yOffset);
    static void handleMouseButton(GLFWwindow* window, int button, int action, int mods);
    static void handleCursorPosition(GLFWwindow* window, double xPos, double yPos);
    static void handleKey(GLFWwindow* window, int key, int scancode, int action, int mods);

    bool glfwInitialized_ = false;
    bool closeRequested_ = false;
    bool renderLoopFailed_ = false;
    bool framebufferResized_ = false;
    bool isPanning_ = false;
    uint64_t frameCount_ = 0;
    double lastCursorX_ = 0.0;
    double lastCursorY_ = 0.0;
    float previewZoom_ = 1.0f;
    float previewPanX_ = 0.0f;
    float previewPanY_ = 0.0f;
    uint32_t textureWidth_ = 0;
    uint32_t textureHeight_ = 0;

    std::filesystem::path executablePath_;
    std::filesystem::path shaderDir_;
    std::filesystem::path assetDir_;

    GLFWwindow* window_ = nullptr;

    VkInstance instance_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice physicalGPU_ = VK_NULL_HANDLE;
    VkDevice logicalGPU_ = VK_NULL_HANDLE;
    VkQueue graphicsQueue_ = VK_NULL_HANDLE;
    VkQueue presentQueue_ = VK_NULL_HANDLE;
    uint32_t graphicsFamily_ = 0;
    uint32_t presentFamily_ = 0;

    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    VkSurfaceFormatKHR surfaceFormat_{};
    VkExtent2D swapExtent_{};
    std::vector<VkImage> swapchainImages_;
    std::vector<VkImageView> imageViews_;

    VkRenderPass renderPass_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptorSetLayout_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkPipeline graphicsPipeline_ = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> framebuffers_;

    VkBuffer vertexBuffer_ = VK_NULL_HANDLE;
    VkImage textureImage_ = VK_NULL_HANDLE;
    VkDeviceMemory textureImageMemory_ = VK_NULL_HANDLE;
    VkImageView textureImageView_ = VK_NULL_HANDLE;
    VkSampler textureSampler_ = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
    VkDescriptorSet descriptorSet_ = VK_NULL_HANDLE;
    VkCommandPool commandPool_ = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commandBuffers_;

    VkSemaphore imageAvailableSemaphore_ = VK_NULL_HANDLE;
    VkSemaphore renderFinishedSemaphore_ = VK_NULL_HANDLE;
    VkFence inFlightFence_ = VK_NULL_HANDLE;
};
