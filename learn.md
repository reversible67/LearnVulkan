# GLSL 学习文档（按学习顺序分阶段）

这份文档面向当前项目，不只是做速查，更是按学习顺序帮你建立一条从入门到实战的路线。

阅读方式建议是：

- 先看前面的“分阶段学习路线”
- 再把后面的各章节当成“专题速查表”反复对照
- 每学完一个阶段，就回到当前项目里找对应代码

---

# 1. 先按这个顺序学：分阶段路线

你现在最适合的方式不是把所有 GLSL 语法一次性看完，而是按“当前项目能立刻看到效果”的顺序学习。

下面这条路线是按你现在这个 Vulkan 图片预览器项目来设计的。

---

## 阶段 0：先建立最小认知

这一阶段先不追求会写复杂 shader，只要搞清楚 GLSL 在渲染链路里的位置。

你要先明白：

- vertex shader 是干什么的
- fragment shader 是干什么的
- C++ 为什么要先编译 `.vert/.frag` 到 `.spv`
- Vulkan 为什么要用 pipeline 把 shader 接进来

这一阶段你只需要回答两个问题：

- 顶点着色器最后必须写什么
- 片元着色器最后必须写什么

对应当前项目去看：

- `shaders/triangle.vert`
- `shaders/triangle.frag`
- `src/VulkanApp.cpp` 里的 `createGraphicsPipeline()`

完成标准：

- 你能说出 vertex shader 输出的是顶点位置
- 你能说出 fragment shader 输出的是像素颜色

---

## 阶段 1：先学最基础的 shader 数据流

这一阶段只学最核心的四个东西：

- `layout(location = x) in/out`
- `gl_Position`
- `layout(location = 0) out vec4 outColor`
- `vec2 / vec3 / vec4`

你要掌握的不是“所有语法”，而是下面这个数据流：

```text
vertex shader 生成位置和插值数据 -> fragment shader 接收插值数据 -> 输出颜色
```

这一步重点理解：

- 为什么 `location` 必须对上
- 为什么 vertex shader 输出的变量会自动插值到 fragment shader
- 为什么 `gl_Position` 决定几何体画到哪里

建议你现在只反复看这几行：

```glsl
layout(location = 0) out vec2 fragTexCoord;
gl_Position = vec4(...);
layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 outColor;
```

完成标准：

- 你能独立解释 `in/out` 是阶段间传值
- 你能看懂一个最简单的 vertex + fragment shader

---

## 阶段 2：学习纹理采样，这是 2D 预览器最核心的一步

这一步是当前项目最重要的基础能力。

你要重点掌握：

- `sampler2D`
- `texture(...)`
- 纹理坐标 `uv`
- `set` / `binding`

这一阶段最重要的一句话是：

```text
GLSL 里声明我要一张纹理，C++ / Vulkan 负责把真正的 VkImage / VkImageView / VkSampler 绑定进来
```

你要对照当前项目理解：

- shader 里：
  - `layout(set = 0, binding = 0) uniform sampler2D imageSampler;`
- C++ 里：
  - `createDescriptorSetLayout()`
  - `createDescriptorPool()`
  - `createDescriptorSet()`

完成标准：

- 你能说出 `sampler2D` 为什么不是图片本身，而是“shader 访问纹理的入口”
- 你能说出 `binding = 0` 为什么必须和 C++ descriptor 对上

---

## 阶段 3：学习 push constants，把交互参数送进 shader

这一步就是你当前预览器项目里“缩放 / 平移”的核心。

你要掌握：

- `layout(push_constant) uniform ...`
- C++ 的 `VkPushConstantRange`
- `vkCmdPushConstants(...)`
- 为什么这类小数据适合每帧更新

你在当前项目里要重点对照：

- `shaders/triangle.vert`
  - `PreviewPushConstants`
  - `scaleX / scaleY / panX / panY`
- `src/VulkanApp.cpp`
  - `createGraphicsPipeline()`
  - `recordCommandBuffer()`

你要真正想清楚这条链路：

```text
C++ 根据输入事件更新缩放和平移 -> vkCmdPushConstants -> vertex shader 改 gl_Position
```

完成标准：

- 你能独立解释为什么缩放和平移放在 vertex shader 更合适
- 你能看懂当前 `triangle.vert` 里矩形为什么会被放大、缩小、移动

---

## 阶段 4：学习 Uniform Buffer 和矩阵

当你已经看懂当前 2D 预览器后，就该进入更通用的渲染数据组织方式。

这一步重点学：

- `uniform buffer`
- `mat4`
- MVP 变换
- 为什么矩阵数据通常不走 push constants，而走 UBO

这一阶段的目标不是立刻改当前项目，而是为你以后进入 3D、摄像机、视频特效打基础。

完成标准：

- 你能理解 `model * view * proj * vec4(position, 1.0)` 这类写法
- 你能分清什么数据适合放 push constants，什么数据适合放 uniform buffer

---

## 阶段 5：学习“一个 shader 不只是采样，还能做处理”

当前项目的 fragment shader 还是最基础的：采样后直接输出。

这一阶段建议你在它上面逐步加功能：

- 灰度
- 反色
- 亮度 / 对比度
- 双纹理混合
- LUT
- YUV -> RGB

这一步非常贴近视频编辑器方向。

完成标准：

- 你知道 fragment shader 不只是“显示图片”，还可以“处理图片”
- 你能把一个最简单的颜色处理效果加到当前项目里

---

## 阶段 6：最后再补高级主题

等你前面都掌握了，再继续学：

- 多 descriptor binding
- 多 pass
- 后处理链
- 颜色空间转换
- 计算着色器

这些更适合你后面做视频编辑器预览、滤镜和特效。

---

## 一条最适合你当前项目的阅读顺序

建议现在就按这个顺序看：

1. `shaders/triangle.frag`
2. `shaders/triangle.vert`
3. `createDescriptorSetLayout()`
4. `createDescriptorSet()`
5. `createGraphicsPipeline()`
6. `recordCommandBuffer()`

原因是：

- 先看 fragment shader 最容易理解“屏幕上为什么会有图”
- 再看 vertex shader 理解“图为什么在这个位置、这个大小”
- 然后再回头看 C++ 是怎么把数据喂进去的

---

## 现阶段最重要的目标

你现在不要追求“会很多 GLSL 语法”，而要先做到这三件事：

- 看懂 shader 输入输出
- 看懂纹理采样
- 看懂 C++ 如何把数据绑定给 shader

只要这三件事吃透，你后面学 uniform、矩阵、后处理就会轻松很多。

---

# 2. GLSL 在当前项目里的位置

当前项目里：

- `triangle.vert`
  - 顶点着色器
  - 负责生成顶点位置、传递纹理坐标
  - 目前还负责接收 `push constants` 做缩放和平移

- `triangle.frag`
  - 片元着色器
  - 负责按纹理坐标采样图片并输出颜色

Vulkan 侧：

- C++ 先读取 `.spv`
- 用 `vkCreateShaderModule` 创建 shader module
- 再在 graphics pipeline 中挂载 vertex / fragment shader

---

# 2. 开发中最常见的 GLSL 变量类型

## 标量

```glsl
float a;
int b;
uint c;
bool d;
```

常见用途：

- `float`
  - 缩放
  - 时间
  - 透明度
  - 插值参数

- `int` / `uint`
  - 计数
  - 索引
  - 标志位

---

## 向量

```glsl
vec2 uv;
vec3 color;
vec4 position;
ivec2 size;
```

常见用途：

- `vec2`
  - 纹理坐标
  - 屏幕坐标
  - 平移量

- `vec3`
  - RGB 颜色
  - 三维位置
  - 法线

- `vec4`
  - RGBA 颜色
  - 齐次坐标 `gl_Position`

---

## 矩阵

```glsl
mat3 normalMatrix;
mat4 model;
mat4 view;
mat4 proj;
```

常见用途：

- 2D / 3D 变换
- 模型、视图、投影矩阵
- 法线变换

---

# 3. 顶点着色器和片元着色器最常见写法

## 3.1 输入输出变量

### Vertex Shader 输出 -> Fragment Shader 输入

```glsl
layout(location = 0) out vec2 fragTexCoord;
layout(location = 1) out vec3 fragColor;
```

```glsl
layout(location = 0) in vec2 fragTexCoord;
layout(location = 1) in vec3 fragColor;
```

规则：

- `location` 必须对应
- 类型必须一致
- 顶点 shader 输出什么，片元 shader 才能收到什么

---

## 3.2 顶点着色器最核心输出：`gl_Position`

```glsl
gl_Position = vec4(x, y, z, w);
```

作用：

- 告诉 GPU 当前顶点最后画到哪里

常见情况：

- 2D 预览器
  - 直接用 `vec2` 扩成 `vec4`
- 3D 渲染
  - 通常是 `proj * view * model * vec4(position, 1.0)`

---

## 3.3 片元着色器最核心输出

```glsl
layout(location = 0) out vec4 outColor;
outColor = vec4(1.0, 0.0, 0.0, 1.0);
```

作用：

- 决定当前像素最终显示什么颜色

---

# 4. 最常用的资源传递方式

在 Vulkan 里，GLSL 和 C++ 的配合重点就在这里。

---

## 4.1 `in` / `out`

用于：

- shader 阶段之间传值

示例：

```glsl
layout(location = 0) out vec2 fragTexCoord;
```

```glsl
layout(location = 0) in vec2 fragTexCoord;
```

用途：

- 顶点 shader 把纹理坐标传给片元 shader
- 颜色、法线、世界坐标都常这么传

---

## 4.2 `uniform sampler2D`

用于：

- 读取纹理

示例：

```glsl
layout(set = 0, binding = 0) uniform sampler2D imageSampler;
```

片元采样：

```glsl
vec4 color = texture(imageSampler, fragTexCoord);
```

C++ / Vulkan 对应关系：

- GLSL：
  - `set = 0`
  - `binding = 0`
- C++：
  - `VkDescriptorSetLayoutBinding`
  - `VkDescriptorSet`
  - `VkDescriptorImageInfo`
  - `vkUpdateDescriptorSets`

当前项目就是这个用法。

---

## 4.3 Push Constants

用于：

- 传少量、频繁变化的数据
- 非常适合：
  - 缩放
  - 平移
  - 时间
  - 开关量

当前项目示例：

```glsl
layout(push_constant) uniform PreviewPushConstants {
    float scaleX;
    float scaleY;
    float panX;
    float panY;
} preview;
```

使用：

```glsl
vec2 scaledPosition = vec2(
    positions[gl_VertexIndex].x * preview.scaleX + preview.panX,
    positions[gl_VertexIndex].y * preview.scaleY + preview.panY
);
```

C++ / Vulkan 对应：

- `VkPushConstantRange`
- `vkCmdPushConstants(...)`
- `pipelineLayout` 中声明 push constant range

适合场景：

- 当前帧变化的小数据
- 不适合大块数组或大结构体

---

## 4.4 Uniform Buffer Object

用于：

- 存放较稳定的参数
- 常见如：
  - MVP 矩阵
  - 相机参数
  - 灯光参数
  - 时间参数集合

GLSL 常见写法：

```glsl
layout(set = 0, binding = 1) uniform CameraData {
    mat4 view;
    mat4 proj;
} camera;
```

C++ / Vulkan 侧通常配：

- `VkBuffer`
- `VkDeviceMemory`
- `VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER`
- `VkDescriptorBufferInfo`

---

# 5. 纹理采样是最常见功能之一

## 最常见写法

```glsl
layout(set = 0, binding = 0) uniform sampler2D imageSampler;
layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 outColor;

void main() {
    outColor = texture(imageSampler, fragTexCoord);
}
```

## 常见用途

- 图片显示
- UI 图标
- 精灵渲染
- 视频帧显示
- 后处理采样

## C++ 侧必须准备的东西

- `VkImage`
- `VkDeviceMemory`
- `VkImageView`
- `VkSampler`
- `VkDescriptorSetLayout`
- `VkDescriptorPool`
- `VkDescriptorSet`

顺序通常是：

```text
加载像素 -> 创建 VkImage -> 上传数据 -> 创建 ImageView -> 创建 Sampler -> 更新 DescriptorSet
```

---

# 6. 开发中最常用的 GLSL 内建变量

## 6.1 `gl_VertexIndex`

作用：

- 当前顶点编号

当前项目就在用它：

```glsl
positions[gl_VertexIndex]
```

用途：

- 不建顶点缓冲时，直接在 shader 内生成顶点
- 全屏三角形 / 矩形非常常见

---

## 6.2 `gl_Position`

作用：

- 顶点最终位置

---

## 6.3 `gl_FragCoord`

作用：

- 当前片元的屏幕坐标

示例：

```glsl
vec2 screenUv = gl_FragCoord.xy / vec2(width, height);
```

常见用途：

- 屏幕空间效果
- 后处理
- 调试可视化

---

# 7. 开发中最常用的 GLSL 函数

## 数学函数

```glsl
clamp(x, minValue, maxValue)
mix(a, b, t)
min(a, b)
max(a, b)
abs(x)
sin(x)
cos(x)
pow(x, y)
length(v)
normalize(v)
dot(a, b)
cross(a, b)
```

常见用途：

- `clamp`
  - 限制范围
- `mix`
  - 做插值 / 转场
- `dot`
  - 光照
- `normalize`
  - 法线方向处理

---

## 纹理函数

```glsl
texture(imageSampler, uv)
```

常见用途：

- 读取纹理颜色
- 做采样、混合、滤镜

---

# 8. 当前项目里最值得记住的几种模式

## 模式 1：shader 内直接生成顶点

当前项目没有真的上传矩形顶点缓冲，而是直接在 vertex shader 里写：

```glsl
vec2 positions[6] = vec2[]( ... );
```

这种写法适合：

- 全屏效果
- 图片预览矩形
- 简单 demo

不适合：

- 大量复杂模型
- 顶点很多的几何体

---

## 模式 2：用 push constants 做交互参数

当前项目里：

- C++ 根据鼠标和滚轮更新：
  - `previewZoom_`
  - `previewPanX_`
  - `previewPanY_`
- 再通过 `vkCmdPushConstants` 传给 vertex shader

这是一种非常常见的搭配方式。

适合：

- 预览器缩放平移
- 动画参数
- 开关参数

---

## 模式 3：片元 shader 只做采样输出

```glsl
outColor = texture(imageSampler, fragTexCoord);
```

这是最基础但最重要的模式。

以后你可以在这个基础上继续做：

- 颜色调整
- 灰度
- 模糊
- LUT
- YUV -> RGB 转换
- 双纹理混合

---

# 9. GLSL 和 C++ / Vulkan 的常见配对表

## 9.1 纹理采样

GLSL：

```glsl
layout(set = 0, binding = 0) uniform sampler2D imageSampler;
```

C++：

- `VkDescriptorSetLayoutBinding`
- `VkSampler`
- `VkImageView`
- `VkDescriptorImageInfo`
- `vkUpdateDescriptorSets`

---

## 9.2 Push Constants

GLSL：

```glsl
layout(push_constant) uniform Data { ... } data;
```

C++：

- `VkPushConstantRange`
- `VkPipelineLayoutCreateInfo`
- `vkCmdPushConstants`

---

## 9.3 顶点阶段输出 / 片元阶段输入

GLSL：

```glsl
layout(location = 0) out vec2 fragTexCoord;
layout(location = 0) in vec2 fragTexCoord;
```

C++：

- 不需要 descriptor
- 不需要 buffer
- 这是 shader 阶段之间自动插值传递

---

## 9.4 Uniform Buffer

GLSL：

```glsl
layout(set = 0, binding = 1) uniform CameraData {
    mat4 view;
    mat4 proj;
} camera;
```

C++：

- `VkBuffer`
- `VkDescriptorBufferInfo`
- `VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER`

---

# 10. 以后开发最常用的几个 GLSL 方向

## 10.1 2D / 预览器方向

最常用：

- 纹理采样
- 缩放 / 平移
- 颜色调整
- 多图层混合
- UI 元素绘制

---

## 10.2 3D 方向

最常用：

- MVP 矩阵
- 法线
- 光照
- 材质
- 阴影

---

## 10.3 视频编辑器方向

最常用：

- 视频帧采样
- YUV -> RGB
- 多层混合
- 转场效果
- 色彩空间转换
- LUT 调色
- 后处理

---

# 11. 初学时最常见的坑

## 1. `location` 不匹配

比如 vertex shader 输出：

```glsl
layout(location = 0) out vec2 uv;
```

fragment shader 却写成：

```glsl
layout(location = 1) in vec2 uv;
```

这样就错了。

---

## 2. `set` / `binding` 和 C++ 对不上

GLSL：

```glsl
layout(set = 0, binding = 0)
```

C++ descriptor layout 也必须是同样位置。

---

## 3. Push Constant 大小或阶段不一致

GLSL 和 C++ 必须一致：

- 字段顺序
- 大小
- stageFlags

---

## 4. 忘记更新 pipeline layout

只改 shader 不改 `pipelineLayout`，很容易出问题。

---

## 5. 把 shader 逻辑和 C++ 资源绑定关系混在一起

建议始终分开想：

- GLSL 负责“我要什么数据，怎么计算”
- C++ 负责“这些数据怎么准备，怎么绑定进来”

---

# 12. 分阶段学习时，每个阶段该重点对照哪些代码

建议配合阅读：

- `shaders/triangle.vert`
  - 阶段 1 看 `gl_Position`
  - 阶段 3 看 push constants、缩放平移

- `shaders/triangle.frag`
  - 阶段 1 看输出颜色
  - 阶段 2 看纹理采样输出

- `src/VulkanApp.cpp`
  - 看：
    - 阶段 2 看 `createDescriptorSetLayout()`
    - 阶段 2 看 `createDescriptorSet()`
    - 阶段 0 / 3 看 `createGraphicsPipeline()`
    - 阶段 3 看 `recordCommandBuffer()`

---

# 13. 如果你要真正学会，推荐这样练

不要只看文档，建议你一阶段一阶段动手改。

## 第一次练习

只改 fragment shader：

- 输出纯红色
- 输出纯绿色
- 再改回纹理采样

目的：

- 建立“fragment shader 负责像素颜色”的直觉

---

## 第二次练习

只改 vertex shader：

- 把矩形缩小
- 把矩形平移
- 把矩形倒过来

目的：

- 建立“vertex shader 负责位置”的直觉

---

## 第三次练习

只改 C++ 的 push constants 数值：

- 固定给一个更大的 `scaleX / scaleY`
- 固定给一个偏移量 `panX / panY`

目的：

- 建立“C++ 改数据，shader 出效果”的直觉

---

## 第四次练习

在 fragment shader 里加一个简单效果：

- 灰度
- 反色
- 降低亮度

目的：

- 开始进入视频处理 / 图像处理思维

---

# 14. 一句话总结

在 Vulkan 项目里：

- **GLSL 负责定义“如何计算”和“需要什么数据”**
- **C++ 负责准备数据、创建资源、建立 pipeline、把数据绑定给 shader**

你当前项目里最重要的搭配关系就是：

```text
C++ 更新缩放/平移 -> push constants -> vertex shader 改顶点位置
C++ 绑定纹理 descriptor -> fragment shader 采样图片 -> 输出到屏幕
```
