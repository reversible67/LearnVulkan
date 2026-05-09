cmake_minimum_required(VERSION 3.16)
project(VulkanTriangle)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PROJECT_SOURCES
    main.cpp
    src/VulkanApp.cpp
    src/ImageUtils.cpp
    src/ShaderUtils.cpp
)

# 1. 直接包含当前项目下的 include 目录
include_directories(${PROJECT_SOURCE_DIR}/include)

# 2. 直接链接当前项目下的 lib 目录
link_directories(${PROJECT_SOURCE_DIR}/lib)

# 3. 找到 Vulkan
find_package(Vulkan REQUIRED)
find_program(GLSLC_EXECUTABLE glslc REQUIRED)

set(SHADER_SOURCE_DIR ${PROJECT_SOURCE_DIR}/shaders)
set(SHADER_BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(VERT_SHADER_SOURCE ${SHADER_SOURCE_DIR}/triangle.vert)
set(FRAG_SHADER_SOURCE ${SHADER_SOURCE_DIR}/triangle.frag)
set(VERT_SHADER_BINARY ${SHADER_BINARY_DIR}/triangle.vert.spv)
set(FRAG_SHADER_BINARY ${SHADER_BINARY_DIR}/triangle.frag.spv)

add_custom_command(
    OUTPUT ${VERT_SHADER_BINARY}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_BINARY_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${VERT_SHADER_SOURCE} -o ${VERT_SHADER_BINARY}
    DEPENDS ${VERT_SHADER_SOURCE}
    VERBATIM
)

add_custom_command(
    OUTPUT ${FRAG_SHADER_BINARY}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_BINARY_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${FRAG_SHADER_SOURCE} -o ${FRAG_SHADER_BINARY}
    DEPENDS ${FRAG_SHADER_SOURCE}
    VERBATIM
)

add_custom_target(ShaderBinaries ALL
    DEPENDS ${VERT_SHADER_BINARY} ${FRAG_SHADER_BINARY}
)

# 4. 生成可执行文件
add_executable(${PROJECT_NAME} ${PROJECT_SOURCES})
add_dependencies(${PROJECT_NAME} ShaderBinaries)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/src
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/shaders
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${VERT_SHADER_BINARY} $<TARGET_FILE_DIR:${PROJECT_NAME}>/shaders/triangle.vert.spv
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FRAG_SHADER_BINARY} $<TARGET_FILE_DIR:${PROJECT_NAME}>/shaders/triangle.frag.spv
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/assets/sample.ppm $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets/sample.ppm
)

# 5. 链接 Vulkan + GLFW3
target_link_libraries(${PROJECT_NAME}
    Vulkan::Vulkan
    glfw3
)