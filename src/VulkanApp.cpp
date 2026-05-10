#include "VulkanApp.h"

#include "ImageUtils.h"
#include "ShaderUtils.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <vector>

namespace {
constexpr uint32_t WIDTH = 800;
constexpr uint32_t HEIGHT = 600;
constexpr float MIN_PREVIEW_ZOOM = 0.1f;
constexpr float MAX_PREVIEW_ZOOM = 8.0f;
constexpr float PREVIEW_ZOOM_STEP = 1.15f;
}

VulkanApp::VulkanApp(const std::filesystem::path& executablePath)
    : executablePath_(std::filesystem::absolute(executablePath)),
      shaderDir_(executablePath_.parent_path() / "shaders"),
      assetDir_(executablePath_.parent_path() / "assets") {
}

VulkanApp::~VulkanApp() {
    cleanup();
}

int VulkanApp::run() {
    if (!initWindow()) {
        cleanup();
        return -1;
    }

    if (!initVulkan()) {
        cleanup();
        return -1;
    }

    const bool ranSuccessfully = mainLoop();
    cleanup();

    if (!ranSuccessfully) {
        return -1;
    }

    std::cout << "Vulkan basic program ran successfully" << std::endl;
    return 0;
}

bool VulkanApp::initWindow() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return false;
    }

    glfwInitialized_ = true;
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    window_ = glfwCreateWindow(WIDTH, HEIGHT, "Vulkan Previewer", nullptr, nullptr);
    if (window_ == nullptr) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        return false;
    }

    glfwSetWindowUserPointer(window_, this);
    glfwSetWindowCloseCallback(window_, &VulkanApp::handleWindowClose);
    glfwSetFramebufferSizeCallback(window_, &VulkanApp::handleFramebufferResize);
    glfwSetScrollCallback(window_, &VulkanApp::handleScroll);
    glfwSetMouseButtonCallback(window_, &VulkanApp::handleMouseButton);
    glfwSetCursorPosCallback(window_, &VulkanApp::handleCursorPosition);
    glfwSetKeyCallback(window_, &VulkanApp::handleKey);
    return true;
}

bool VulkanApp::initVulkan() {
    if (!createInstance()
        || !createSurface()
        || !pickPhysicalDevice()
        || !createLogicalDevice()
        || !createSwapchain()
        || !createImageViews()
        || !createRenderPass()
        || !createDescriptorSetLayout()
        || !createCommandPool()
        || !createTextureResources()) {
        return false;
    }

    resetPreviewState();

    return createGraphicsPipeline()
        && createFramebuffers()
        && createDescriptorPool()
        && createDescriptorSet()
        && createCommandBuffers()
        && createSyncObjects();
}

bool VulkanApp::createInstance() {
    uint32_t extCount = 0;
    const char** exts = glfwGetRequiredInstanceExtensions(&extCount);

    VkInstanceCreateInfo instanceInfo{};
    instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instanceInfo.enabledExtensionCount = extCount;
    instanceInfo.ppEnabledExtensionNames = exts;

    const VkResult result = vkCreateInstance(&instanceInfo, nullptr, &instance_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create Vulkan instance" << std::endl;
        return false;
    }

    std::cout << "Vulkan instance created successfully" << std::endl;
    return true;
}

bool VulkanApp::createSurface() {
    const VkResult result = glfwCreateWindowSurface(instance_, window_, nullptr, &surface_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create window surface" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::pickPhysicalDevice() {
    uint32_t gpuCount = 0;
    vkEnumeratePhysicalDevices(instance_, &gpuCount, nullptr);
    if (gpuCount == 0) {
        std::cerr << "No Vulkan-supported GPU found" << std::endl;
        return false;
    }

    std::vector<VkPhysicalDevice> gpus(gpuCount);
    vkEnumeratePhysicalDevices(instance_, &gpuCount, gpus.data());
    physicalGPU_ = gpus[0];
    std::cout << "Found GPU count: " << gpuCount << std::endl;

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physicalGPU_, &queueFamilyCount, nullptr);
    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(physicalGPU_, &queueFamilyCount, queueFamilies.data());

    bool graphicsFound = false;
    bool presentFound = false;
    for (uint32_t i = 0; i < queueFamilyCount; ++i) {
        if ((queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && !graphicsFound) {
            graphicsFamily_ = i;
            graphicsFound = true;
        }

        VkBool32 present = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(physicalGPU_, i, surface_, &present);
        if (present && !presentFound) {
            presentFamily_ = i;
            presentFound = true;
        }

        if (graphicsFound && presentFound) {
            break;
        }
    }

    if (!graphicsFound || !presentFound) {
        std::cerr << "Failed to find required queue families" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createLogicalDevice() {
    float queuePriority = 1.0f;
    std::vector<VkDeviceQueueCreateInfo> queueInfos;

    VkDeviceQueueCreateInfo graphicsQueueInfo{};
    graphicsQueueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    graphicsQueueInfo.queueFamilyIndex = graphicsFamily_;
    graphicsQueueInfo.queueCount = 1;
    graphicsQueueInfo.pQueuePriorities = &queuePriority;
    queueInfos.push_back(graphicsQueueInfo);

    if (presentFamily_ != graphicsFamily_) {
        VkDeviceQueueCreateInfo presentQueueInfo{};
        presentQueueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        presentQueueInfo.queueFamilyIndex = presentFamily_;
        presentQueueInfo.queueCount = 1;
        presentQueueInfo.pQueuePriorities = &queuePriority;
        queueInfos.push_back(presentQueueInfo);
    }

    VkDeviceCreateInfo deviceInfo{};
    deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceInfo.queueCreateInfoCount = static_cast<uint32_t>(queueInfos.size());
    deviceInfo.pQueueCreateInfos = queueInfos.data();
    const char* swapExt = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    deviceInfo.enabledExtensionCount = 1;
    deviceInfo.ppEnabledExtensionNames = &swapExt;

    const VkResult result = vkCreateDevice(physicalGPU_, &deviceInfo, nullptr, &logicalGPU_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create logical device" << std::endl;
        return false;
    }

    std::cout << "Logical device created successfully" << std::endl;
    vkGetDeviceQueue(logicalGPU_, graphicsFamily_, 0, &graphicsQueue_);
    vkGetDeviceQueue(logicalGPU_, presentFamily_, 0, &presentQueue_);
    return true;
}

bool VulkanApp::createSwapchain() {
    VkSurfaceCapabilitiesKHR caps{};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalGPU_, surface_, &caps);

    uint32_t surfaceFormatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalGPU_, surface_, &surfaceFormatCount, nullptr);
    if (surfaceFormatCount == 0) {
        std::cerr << "No surface formats available" << std::endl;
        return false;
    }

    std::vector<VkSurfaceFormatKHR> surfaceFormats(surfaceFormatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalGPU_, surface_, &surfaceFormatCount, surfaceFormats.data());

    surfaceFormat_ = surfaceFormats[0];
    for (const auto& candidate : surfaceFormats) {
        if (candidate.format == VK_FORMAT_B8G8R8A8_UNORM && candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            surfaceFormat_ = candidate;
            break;
        }
    }

    swapExtent_ = caps.currentExtent;
    if (swapExtent_.width == UINT32_MAX) {
        int framebufferWidth = 0;
        int framebufferHeight = 0;
        glfwGetFramebufferSize(window_, &framebufferWidth, &framebufferHeight);
        swapExtent_.width = std::clamp(static_cast<uint32_t>(framebufferWidth), caps.minImageExtent.width, caps.maxImageExtent.width);
        swapExtent_.height = std::clamp(static_cast<uint32_t>(framebufferHeight), caps.minImageExtent.height, caps.maxImageExtent.height);
    }

    VkSwapchainCreateInfoKHR swapchainInfo{};
    swapchainInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    swapchainInfo.surface = surface_;
    swapchainInfo.minImageCount = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && swapchainInfo.minImageCount > caps.maxImageCount) {
        swapchainInfo.minImageCount = caps.maxImageCount;
    }
    swapchainInfo.imageFormat = surfaceFormat_.format;
    swapchainInfo.imageColorSpace = surfaceFormat_.colorSpace;
    swapchainInfo.imageExtent = swapExtent_;
    swapchainInfo.imageArrayLayers = 1;
    swapchainInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    uint32_t queueFamilyIndices[] = {graphicsFamily_, presentFamily_};
    if (graphicsFamily_ != presentFamily_) {
        swapchainInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        swapchainInfo.queueFamilyIndexCount = 2;
        swapchainInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        swapchainInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    swapchainInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    swapchainInfo.preTransform = caps.currentTransform;
    swapchainInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    swapchainInfo.clipped = VK_TRUE;
    swapchainInfo.oldSwapchain = VK_NULL_HANDLE;

    const VkResult result = vkCreateSwapchainKHR(logicalGPU_, &swapchainInfo, nullptr, &swapchain_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create swapchain" << std::endl;
        return false;
    }

    uint32_t imageCount = 0;
    vkGetSwapchainImagesKHR(logicalGPU_, swapchain_, &imageCount, nullptr);
    swapchainImages_.resize(imageCount);
    vkGetSwapchainImagesKHR(logicalGPU_, swapchain_, &imageCount, swapchainImages_.data());
    return true;
}

bool VulkanApp::createImageViews() {
    imageViews_.resize(swapchainImages_.size());
    for (size_t i = 0; i < swapchainImages_.size(); ++i) {
        VkImageViewCreateInfo imageViewInfo{};
        imageViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        imageViewInfo.image = swapchainImages_[i];
        imageViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        imageViewInfo.format = surfaceFormat_.format;
        imageViewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        imageViewInfo.subresourceRange.levelCount = 1;
        imageViewInfo.subresourceRange.layerCount = 1;

        const VkResult result = vkCreateImageView(logicalGPU_, &imageViewInfo, nullptr, &imageViews_[i]);
        if (result != VK_SUCCESS) {
            std::cerr << "Failed to create image view" << std::endl;
            return false;
        }
    }

    return true;
}

bool VulkanApp::createRenderPass() {
    VkAttachmentDescription attachment{};
    attachment.format = surfaceFormat_.format;
    attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference attachmentReference{};
    attachmentReference.attachment = 0;
    attachmentReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &attachmentReference;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &attachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;

    const VkResult result = vkCreateRenderPass(logicalGPU_, &renderPassInfo, nullptr, &renderPass_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create render pass" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createDescriptorSetLayout() {
    VkDescriptorSetLayoutBinding samplerLayoutBinding{};
    samplerLayoutBinding.binding = 0;
    samplerLayoutBinding.descriptorCount = 1;
    samplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    samplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &samplerLayoutBinding;

    const VkResult result = vkCreateDescriptorSetLayout(logicalGPU_, &layoutInfo, nullptr, &descriptorSetLayout_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create descriptor set layout" << std::endl;
        return false;
    }

    return true;
}

uint32_t VulkanApp::findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const {
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    vkGetPhysicalDeviceMemoryProperties(physicalGPU_, &memoryProperties);

    for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i) {
        if ((typeFilter & (1u << i)) && (memoryProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }

    return UINT32_MAX;
}

bool VulkanApp::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory) {
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkResult result = vkCreateBuffer(logicalGPU_, &bufferInfo, nullptr, &buffer);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create buffer" << std::endl;
        return false;
    }

    VkMemoryRequirements memoryRequirements{};
    vkGetBufferMemoryRequirements(logicalGPU_, buffer, &memoryRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memoryRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(memoryRequirements.memoryTypeBits, properties);
    if (allocInfo.memoryTypeIndex == UINT32_MAX) {
        std::cerr << "Failed to find buffer memory type" << std::endl;
        return false;
    }

    result = vkAllocateMemory(logicalGPU_, &allocInfo, nullptr, &bufferMemory);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to allocate buffer memory" << std::endl;
        return false;
    }

    result = vkBindBufferMemory(logicalGPU_, buffer, bufferMemory, 0);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to bind buffer memory" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createImage(uint32_t width, uint32_t height, VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage, VkMemoryPropertyFlags properties, VkImage& image, VkDeviceMemory& imageMemory) {
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = width;
    imageInfo.extent.height = height;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = format;
    imageInfo.tiling = tiling;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = usage;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkResult result = vkCreateImage(logicalGPU_, &imageInfo, nullptr, &image);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create image" << std::endl;
        return false;
    }

    VkMemoryRequirements memoryRequirements{};
    vkGetImageMemoryRequirements(logicalGPU_, image, &memoryRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memoryRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(memoryRequirements.memoryTypeBits, properties);
    if (allocInfo.memoryTypeIndex == UINT32_MAX) {
        std::cerr << "Failed to find image memory type" << std::endl;
        return false;
    }

    result = vkAllocateMemory(logicalGPU_, &allocInfo, nullptr, &imageMemory);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to allocate image memory" << std::endl;
        return false;
    }

    result = vkBindImageMemory(logicalGPU_, image, imageMemory, 0);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to bind image memory" << std::endl;
        return false;
    }

    return true;
}

VkImageView VulkanApp::createImageView(VkImage image, VkFormat format) const {
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = format;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    VkImageView imageView = VK_NULL_HANDLE;
    const VkResult result = vkCreateImageView(logicalGPU_, &viewInfo, nullptr, &imageView);
    if (result != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }

    return imageView;
}

VkCommandBuffer VulkanApp::beginSingleTimeCommands() {
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool_;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    const VkResult result = vkAllocateCommandBuffers(logicalGPU_, &allocInfo, &commandBuffer);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to allocate single-time command buffer" << std::endl;
        return VK_NULL_HANDLE;
    }

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        std::cerr << "Failed to begin single-time command buffer" << std::endl;
        vkFreeCommandBuffers(logicalGPU_, commandPool_, 1, &commandBuffer);
        return VK_NULL_HANDLE;
    }

    return commandBuffer;
}

bool VulkanApp::endSingleTimeCommands(VkCommandBuffer commandBuffer) {
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        std::cerr << "Failed to end single-time command buffer" << std::endl;
        vkFreeCommandBuffers(logicalGPU_, commandPool_, 1, &commandBuffer);
        return false;
    }

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    if (vkQueueSubmit(graphicsQueue_, 1, &submitInfo, VK_NULL_HANDLE) != VK_SUCCESS) {
        std::cerr << "Failed to submit single-time command buffer" << std::endl;
        vkFreeCommandBuffers(logicalGPU_, commandPool_, 1, &commandBuffer);
        return false;
    }

    vkQueueWaitIdle(graphicsQueue_);
    vkFreeCommandBuffers(logicalGPU_, commandPool_, 1, &commandBuffer);
    return true;
}

bool VulkanApp::transitionImageLayout(VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout) {
    VkCommandBuffer commandBuffer = beginSingleTimeCommands();
    if (commandBuffer == VK_NULL_HANDLE) {
        return false;
    }

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;

    VkPipelineStageFlags sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    VkPipelineStageFlags destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else {
        std::cerr << "Unsupported image layout transition" << std::endl;
        vkFreeCommandBuffers(logicalGPU_, commandPool_, 1, &commandBuffer);
        return false;
    }

    vkCmdPipelineBarrier(
        commandBuffer,
        sourceStage,
        destinationStage,
        0,
        0, nullptr,
        0, nullptr,
        1, &barrier);

    return endSingleTimeCommands(commandBuffer);
}

bool VulkanApp::copyBufferToImage(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height) {
    VkCommandBuffer commandBuffer = beginSingleTimeCommands();
    if (commandBuffer == VK_NULL_HANDLE) {
        return false;
    }

    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.baseArrayLayer = 0;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {0, 0, 0};
    region.imageExtent = {width, height, 1};

    vkCmdCopyBufferToImage(commandBuffer, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    return endSingleTimeCommands(commandBuffer);
}

bool VulkanApp::createTextureResources() {
    LoadedImage imageData;
    const std::filesystem::path imagePath = assetDir_ / "sample.ppm";
    if (!loadPpmImage(imagePath, imageData)) {
        std::cerr << "Failed to load image asset from " << imagePath.string() << std::endl;
        return false;
    }

    textureWidth_ = imageData.width;
    textureHeight_ = imageData.height;

    const VkDeviceSize imageSize = static_cast<VkDeviceSize>(imageData.pixels.size());
    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory stagingBufferMemory = VK_NULL_HANDLE;
    if (!createBuffer(
            imageSize,
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            stagingBuffer,
            stagingBufferMemory)) {
        return false;
    }

    void* mappedData = nullptr;
    if (vkMapMemory(logicalGPU_, stagingBufferMemory, 0, imageSize, 0, &mappedData) != VK_SUCCESS) {
        std::cerr << "Failed to map staging buffer memory" << std::endl;
        vkDestroyBuffer(logicalGPU_, stagingBuffer, nullptr);
        vkFreeMemory(logicalGPU_, stagingBufferMemory, nullptr);
        return false;
    }

    std::memcpy(mappedData, imageData.pixels.data(), static_cast<size_t>(imageSize));
    vkUnmapMemory(logicalGPU_, stagingBufferMemory);

    if (!createImage(
            imageData.width,
            imageData.height,
            VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_TILING_OPTIMAL,
            VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            textureImage_,
            textureImageMemory_)) {
        return false;
    }

    if (!transitionImageLayout(textureImage_, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)) {
        return false;
    }

    if (!copyBufferToImage(stagingBuffer, textureImage_, imageData.width, imageData.height)) {
        return false;
    }

    if (!transitionImageLayout(textureImage_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)) {
        return false;
    }

    vkDestroyBuffer(logicalGPU_, stagingBuffer, nullptr);
    vkFreeMemory(logicalGPU_, stagingBufferMemory, nullptr);

    textureImageView_ = createImageView(textureImage_, VK_FORMAT_R8G8B8A8_UNORM);
    if (textureImageView_ == VK_NULL_HANDLE) {
        std::cerr << "Failed to create texture image view" << std::endl;
        return false;
    }

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.maxAnisotropy = 1.0f;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = 0.0f;

    if (vkCreateSampler(logicalGPU_, &samplerInfo, nullptr, &textureSampler_) != VK_SUCCESS) {
        std::cerr << "Failed to create texture sampler" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createDescriptorPool() {
    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSize.descriptorCount = 1;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    poolInfo.maxSets = 1;

    const VkResult result = vkCreateDescriptorPool(logicalGPU_, &poolInfo, nullptr, &descriptorPool_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create descriptor pool" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createDescriptorSet() {
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool_;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &descriptorSetLayout_;

    VkResult result = vkAllocateDescriptorSets(logicalGPU_, &allocInfo, &descriptorSet_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to allocate descriptor set" << std::endl;
        return false;
    }

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    imageInfo.imageView = textureImageView_;
    imageInfo.sampler = textureSampler_;

    VkWriteDescriptorSet descriptorWrite{};
    descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrite.dstSet = descriptorSet_;
    descriptorWrite.dstBinding = 0;
    descriptorWrite.dstArrayElement = 0;
    descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrite.descriptorCount = 1;
    descriptorWrite.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(logicalGPU_, 1, &descriptorWrite, 0, nullptr);
    return true;
}

bool VulkanApp::createGraphicsPipeline() {
    const std::vector<char> vertShaderCode = readBinaryFile(shaderDir_ / "triangle.vert.spv");
    const std::vector<char> fragShaderCode = readBinaryFile(shaderDir_ / "triangle.frag.spv");
    if (vertShaderCode.empty() || fragShaderCode.empty()) {
        std::cerr << "Failed to load shader binaries from " << shaderDir_.string() << std::endl;
        return false;
    }

    VkShaderModuleCreateInfo vertShaderModuleInfo{};
    vertShaderModuleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    vertShaderModuleInfo.codeSize = vertShaderCode.size();
    vertShaderModuleInfo.pCode = reinterpret_cast<const uint32_t*>(vertShaderCode.data());

    VkShaderModule vertShaderModule = VK_NULL_HANDLE;
    VkResult result = vkCreateShaderModule(logicalGPU_, &vertShaderModuleInfo, nullptr, &vertShaderModule);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create vertex shader module" << std::endl;
        return false;
    }

    VkShaderModuleCreateInfo fragShaderModuleInfo{};
    fragShaderModuleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    fragShaderModuleInfo.codeSize = fragShaderCode.size();
    fragShaderModuleInfo.pCode = reinterpret_cast<const uint32_t*>(fragShaderCode.data());

    VkShaderModule fragShaderModule = VK_NULL_HANDLE;
    result = vkCreateShaderModule(logicalGPU_, &fragShaderModuleInfo, nullptr, &fragShaderModule);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create fragment shader module" << std::endl;
        vkDestroyShaderModule(logicalGPU_, vertShaderModule, nullptr);
        return false;
    }

    VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
    vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = vertShaderModule;
    vertShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
    fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageInfo.module = fragShaderModule;
    fragShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(swapExtent_.width);
    viewport.height = static_cast<float>(swapExtent_.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = swapExtent_;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_FALSE;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &descriptorSetLayout_;

    VkPushConstantRange pushConstantRange{};
    pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushConstantRange.offset = 0;
    pushConstantRange.size = sizeof(float) * 4;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushConstantRange;

    result = vkCreatePipelineLayout(logicalGPU_, &pipelineLayoutInfo, nullptr, &pipelineLayout_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create pipeline layout" << std::endl;
        vkDestroyShaderModule(logicalGPU_, fragShaderModule, nullptr);
        vkDestroyShaderModule(logicalGPU_, vertShaderModule, nullptr);
        return false;
    }

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.layout = pipelineLayout_;
    pipelineInfo.renderPass = renderPass_;
    pipelineInfo.subpass = 0;

    result = vkCreateGraphicsPipelines(logicalGPU_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline_);
    vkDestroyShaderModule(logicalGPU_, fragShaderModule, nullptr);
    vkDestroyShaderModule(logicalGPU_, vertShaderModule, nullptr);

    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create graphics pipeline" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createFramebuffers() {
    framebuffers_.resize(imageViews_.size());
    for (size_t i = 0; i < imageViews_.size(); ++i) {
        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = renderPass_;
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = &imageViews_[i];
        framebufferInfo.width = swapExtent_.width;
        framebufferInfo.height = swapExtent_.height;
        framebufferInfo.layers = 1;

        const VkResult result = vkCreateFramebuffer(logicalGPU_, &framebufferInfo, nullptr, &framebuffers_[i]);
        if (result != VK_SUCCESS) {
            std::cerr << "Failed to create framebuffer" << std::endl;
            return false;
        }
    }

    return true;
}

bool VulkanApp::createVertexBuffer() {
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = 0;
    bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;

    const VkResult result = vkCreateBuffer(logicalGPU_, &bufferInfo, nullptr, &vertexBuffer_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create vertex buffer" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createCommandPool() {
    VkCommandPoolCreateInfo commandPoolInfo{};
    commandPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    commandPoolInfo.queueFamilyIndex = graphicsFamily_;
    commandPoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    const VkResult result = vkCreateCommandPool(logicalGPU_, &commandPoolInfo, nullptr, &commandPool_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create command pool" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createCommandBuffers() {
    commandBuffers_.resize(framebuffers_.size());

    VkCommandBufferAllocateInfo commandBufferInfo{};
    commandBufferInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    commandBufferInfo.commandPool = commandPool_;
    commandBufferInfo.commandBufferCount = static_cast<uint32_t>(commandBuffers_.size());
    commandBufferInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;

    const VkResult result = vkAllocateCommandBuffers(logicalGPU_, &commandBufferInfo, commandBuffers_.data());
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to allocate command buffers" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    clampPreviewState();

    float scaleX = previewZoom_;
    float scaleY = previewZoom_;
    if (textureWidth_ > 0 && textureHeight_ > 0 && swapExtent_.width > 0 && swapExtent_.height > 0) {
        const float imageAspect = static_cast<float>(textureWidth_) / static_cast<float>(textureHeight_);
        const float viewportAspect = static_cast<float>(swapExtent_.width) / static_cast<float>(swapExtent_.height);
        if (imageAspect > viewportAspect) {
            scaleY *= viewportAspect / imageAspect;
        } else {
            scaleX *= imageAspect / viewportAspect;
        }
    }

    struct PreviewPushConstants {
        float scaleX;
        float scaleY;
        float panX;
        float panY;
    } pushConstants{scaleX, scaleY, previewPanX_, previewPanY_};

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    VkResult result = vkBeginCommandBuffer(commandBuffer, &beginInfo);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to begin command buffer recording" << std::endl;
        return false;
    }

    VkRenderPassBeginInfo renderPassBeginInfo{};
    renderPassBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassBeginInfo.renderPass = renderPass_;
    renderPassBeginInfo.framebuffer = framebuffers_[imageIndex];
    renderPassBeginInfo.renderArea.offset = {0, 0};
    renderPassBeginInfo.renderArea.extent = swapExtent_;

    VkClearValue clearValue{};
    clearValue.color.float32[0] = 0.08f;
    clearValue.color.float32[1] = 0.12f;
    clearValue.color.float32[2] = 0.22f;
    clearValue.color.float32[3] = 1.0f;
    renderPassBeginInfo.clearValueCount = 1;
    renderPassBeginInfo.pClearValues = &clearValue;

    vkCmdBeginRenderPass(commandBuffer, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline_);
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1, &descriptorSet_, 0, nullptr);
    vkCmdPushConstants(commandBuffer, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(pushConstants), &pushConstants);
    vkCmdDraw(commandBuffer, 6, 1, 0, 0);
    vkCmdEndRenderPass(commandBuffer);

    result = vkEndCommandBuffer(commandBuffer);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to end command buffer recording" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::createSyncObjects() {
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkResult result = vkCreateSemaphore(logicalGPU_, &semaphoreInfo, nullptr, &imageAvailableSemaphore_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create image available semaphore" << std::endl;
        return false;
    }

    result = vkCreateSemaphore(logicalGPU_, &semaphoreInfo, nullptr, &renderFinishedSemaphore_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create render finished semaphore" << std::endl;
        return false;
    }

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    result = vkCreateFence(logicalGPU_, &fenceInfo, nullptr, &inFlightFence_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create in-flight fence" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::mainLoop() {
    frameCount_ = 0;
    renderLoopFailed_ = false;

    while (!glfwWindowShouldClose(window_)) {
        glfwPollEvents();
        ++frameCount_;

        if (!drawFrame()) {
            renderLoopFailed_ = true;
            break;
        }
    }

    std::cout << "Render loop finished after " << frameCount_ << " frames" << std::endl;
    std::cout << "Window close requested: " << (closeRequested_ ? "true" : "false") << std::endl;
    return !renderLoopFailed_;
}

bool VulkanApp::drawFrame() {
    vkWaitForFences(logicalGPU_, 1, &inFlightFence_, VK_TRUE, UINT64_MAX);

    if (framebufferResized_) {
        framebufferResized_ = false;
        return recreateSwapchain();
    }

    vkResetFences(logicalGPU_, 1, &inFlightFence_);

    uint32_t imageIndex = 0;
    VkResult result = vkAcquireNextImageKHR(logicalGPU_, swapchain_, UINT64_MAX, imageAvailableSemaphore_, VK_NULL_HANDLE, &imageIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        return recreateSwapchain();
    }
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        std::cerr << "Failed to acquire next swapchain image" << std::endl;
        return false;
    }

    result = vkResetCommandBuffer(commandBuffers_[imageIndex], 0);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to reset command buffer" << std::endl;
        return false;
    }

    if (!recordCommandBuffer(commandBuffers_[imageIndex], imageIndex)) {
        return false;
    }

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = &imageAvailableSemaphore_;
    submitInfo.pWaitDstStageMask = &waitStage;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffers_[imageIndex];
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = &renderFinishedSemaphore_;

    result = vkQueueSubmit(graphicsQueue_, 1, &submitInfo, inFlightFence_);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to submit draw commands" << std::endl;
        return false;
    }

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &renderFinishedSemaphore_;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &swapchain_;
    presentInfo.pImageIndices = &imageIndex;

    result = vkQueuePresentKHR(presentQueue_, &presentInfo);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebufferResized_) {
        framebufferResized_ = false;
        return recreateSwapchain();
    }
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to present swapchain image" << std::endl;
        return false;
    }

    return true;
}

bool VulkanApp::recreateSwapchain() {
    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window_, &framebufferWidth, &framebufferHeight);
    while (framebufferWidth == 0 || framebufferHeight == 0) {
        glfwWaitEvents();
        glfwGetFramebufferSize(window_, &framebufferWidth, &framebufferHeight);
    }

    vkDeviceWaitIdle(logicalGPU_);
    cleanupSwapchainResources();

    if (!createSwapchain()
        || !createImageViews()
        || !createRenderPass()
        || !createGraphicsPipeline()
        || !createFramebuffers()
        || !createCommandBuffers()) {
        return false;
    }

    clampPreviewState();
    return true;
}

void VulkanApp::cleanupSwapchainResources() {
    if (logicalGPU_ == VK_NULL_HANDLE) {
        return;
    }

    if (!commandBuffers_.empty() && commandPool_ != VK_NULL_HANDLE) {
        vkFreeCommandBuffers(logicalGPU_, commandPool_, static_cast<uint32_t>(commandBuffers_.size()), commandBuffers_.data());
    }
    commandBuffers_.clear();

    for (VkFramebuffer framebuffer : framebuffers_) {
        vkDestroyFramebuffer(logicalGPU_, framebuffer, nullptr);
    }
    framebuffers_.clear();

    if (graphicsPipeline_ != VK_NULL_HANDLE) {
        vkDestroyPipeline(logicalGPU_, graphicsPipeline_, nullptr);
        graphicsPipeline_ = VK_NULL_HANDLE;
    }

    if (pipelineLayout_ != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(logicalGPU_, pipelineLayout_, nullptr);
        pipelineLayout_ = VK_NULL_HANDLE;
    }

    if (renderPass_ != VK_NULL_HANDLE) {
        vkDestroyRenderPass(logicalGPU_, renderPass_, nullptr);
        renderPass_ = VK_NULL_HANDLE;
    }

    for (VkImageView imageView : imageViews_) {
        vkDestroyImageView(logicalGPU_, imageView, nullptr);
    }
    imageViews_.clear();

    if (swapchain_ != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(logicalGPU_, swapchain_, nullptr);
        swapchain_ = VK_NULL_HANDLE;
    }
}

void VulkanApp::resetPreviewState() {
    previewZoom_ = 1.0f;
    previewPanX_ = 0.0f;
    previewPanY_ = 0.0f;
    clampPreviewState();
}

void VulkanApp::clampPreviewState() {
    previewZoom_ = std::clamp(previewZoom_, MIN_PREVIEW_ZOOM, MAX_PREVIEW_ZOOM);

    if (textureWidth_ == 0 || textureHeight_ == 0 || swapExtent_.width == 0 || swapExtent_.height == 0) {
        previewPanX_ = 0.0f;
        previewPanY_ = 0.0f;
        return;
    }

    float scaleX = previewZoom_;
    float scaleY = previewZoom_;
    const float imageAspect = static_cast<float>(textureWidth_) / static_cast<float>(textureHeight_);
    const float viewportAspect = static_cast<float>(swapExtent_.width) / static_cast<float>(swapExtent_.height);
    if (imageAspect > viewportAspect) {
        scaleY *= viewportAspect / imageAspect;
    } else {
        scaleX *= imageAspect / viewportAspect;
    }

    const float maxPanX = std::max(0.0f, scaleX - 1.0f);
    const float maxPanY = std::max(0.0f, scaleY - 1.0f);
    previewPanX_ = std::clamp(previewPanX_, -maxPanX, maxPanX);
    previewPanY_ = std::clamp(previewPanY_, -maxPanY, maxPanY);
}

void VulkanApp::cleanup() {
    if (logicalGPU_ != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(logicalGPU_);
    }

    if (inFlightFence_ != VK_NULL_HANDLE) {
        vkDestroyFence(logicalGPU_, inFlightFence_, nullptr);
        inFlightFence_ = VK_NULL_HANDLE;
    }

    if (renderFinishedSemaphore_ != VK_NULL_HANDLE) {
        vkDestroySemaphore(logicalGPU_, renderFinishedSemaphore_, nullptr);
        renderFinishedSemaphore_ = VK_NULL_HANDLE;
    }

    if (imageAvailableSemaphore_ != VK_NULL_HANDLE) {
        vkDestroySemaphore(logicalGPU_, imageAvailableSemaphore_, nullptr);
        imageAvailableSemaphore_ = VK_NULL_HANDLE;
    }

    if (vertexBuffer_ != VK_NULL_HANDLE) {
        vkDestroyBuffer(logicalGPU_, vertexBuffer_, nullptr);
        vertexBuffer_ = VK_NULL_HANDLE;
    }

    if (descriptorPool_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(logicalGPU_, descriptorPool_, nullptr);
        descriptorPool_ = VK_NULL_HANDLE;
    }

    if (textureSampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(logicalGPU_, textureSampler_, nullptr);
        textureSampler_ = VK_NULL_HANDLE;
    }

    if (textureImageView_ != VK_NULL_HANDLE) {
        vkDestroyImageView(logicalGPU_, textureImageView_, nullptr);
        textureImageView_ = VK_NULL_HANDLE;
    }

    if (textureImage_ != VK_NULL_HANDLE) {
        vkDestroyImage(logicalGPU_, textureImage_, nullptr);
        textureImage_ = VK_NULL_HANDLE;
    }

    if (textureImageMemory_ != VK_NULL_HANDLE) {
        vkFreeMemory(logicalGPU_, textureImageMemory_, nullptr);
        textureImageMemory_ = VK_NULL_HANDLE;
    }

    cleanupSwapchainResources();

    if (descriptorSetLayout_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(logicalGPU_, descriptorSetLayout_, nullptr);
        descriptorSetLayout_ = VK_NULL_HANDLE;
    }

    if (commandPool_ != VK_NULL_HANDLE) {
        vkDestroyCommandPool(logicalGPU_, commandPool_, nullptr);
        commandPool_ = VK_NULL_HANDLE;
    }

    if (logicalGPU_ != VK_NULL_HANDLE) {
        vkDestroyDevice(logicalGPU_, nullptr);
        logicalGPU_ = VK_NULL_HANDLE;
    }

    if (surface_ != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance_, surface_, nullptr);
        surface_ = VK_NULL_HANDLE;
    }

    if (instance_ != VK_NULL_HANDLE) {
        vkDestroyInstance(instance_, nullptr);
        instance_ = VK_NULL_HANDLE;
    }

    if (window_ != nullptr) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }

    if (glfwInitialized_) {
        glfwTerminate();
        glfwInitialized_ = false;
    }
}

void VulkanApp::handleWindowClose(GLFWwindow* window) {
    auto* app = static_cast<VulkanApp*>(glfwGetWindowUserPointer(window));
    if (app != nullptr) {
        app->closeRequested_ = true;
    }
    std::cout << "GLFW close event received" << std::endl;
}

void VulkanApp::handleFramebufferResize(GLFWwindow* window, int width, int height) {
    auto* app = static_cast<VulkanApp*>(glfwGetWindowUserPointer(window));
    if (app != nullptr && width > 0 && height > 0) {
        app->framebufferResized_ = true;
    }
}

void VulkanApp::handleScroll(GLFWwindow* window, double xOffset, double yOffset) {
    auto* app = static_cast<VulkanApp*>(glfwGetWindowUserPointer(window));
    if (app == nullptr || yOffset == 0.0) {
        return;
    }

    if (yOffset > 0.0) {
        app->previewZoom_ *= PREVIEW_ZOOM_STEP;
    } else {
        app->previewZoom_ /= PREVIEW_ZOOM_STEP;
    }

    app->clampPreviewState();
    (void)xOffset;
}

void VulkanApp::handleMouseButton(GLFWwindow* window, int button, int action, int mods) {
    auto* app = static_cast<VulkanApp*>(glfwGetWindowUserPointer(window));
    if (app == nullptr || button != GLFW_MOUSE_BUTTON_LEFT) {
        return;
    }

    if (action == GLFW_PRESS) {
        app->isPanning_ = true;
        glfwGetCursorPos(window, &app->lastCursorX_, &app->lastCursorY_);
    } else if (action == GLFW_RELEASE) {
        app->isPanning_ = false;
    }

    (void)mods;
}

void VulkanApp::handleCursorPosition(GLFWwindow* window, double xPos, double yPos) {
    auto* app = static_cast<VulkanApp*>(glfwGetWindowUserPointer(window));
    if (app == nullptr) {
        return;
    }

    if (app->isPanning_ && app->swapExtent_.width > 0 && app->swapExtent_.height > 0) {
        const double deltaX = xPos - app->lastCursorX_;
        const double deltaY = yPos - app->lastCursorY_;
        app->previewPanX_ += static_cast<float>((deltaX * 2.0) / static_cast<double>(app->swapExtent_.width));
        app->previewPanY_ -= static_cast<float>((deltaY * 2.0) / static_cast<double>(app->swapExtent_.height));
        app->clampPreviewState();
    }

    app->lastCursorX_ = xPos;
    app->lastCursorY_ = yPos;
}

void VulkanApp::handleKey(GLFWwindow* window, int key, int scancode, int action, int mods) {
    auto* app = static_cast<VulkanApp*>(glfwGetWindowUserPointer(window));
    if (app == nullptr || action != GLFW_PRESS) {
        return;
    }

    if (key == GLFW_KEY_F || key == GLFW_KEY_SPACE) {
        app->resetPreviewState();
    }

    (void)scancode;
    (void)mods;
}
