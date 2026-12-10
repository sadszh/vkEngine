## 总述

三部分：

- 资源管理：frame graph 实现，声明每个 pass 输入输出的资源，创建并维护资源
- 材质管理：SPIRV reflect，解析材质，根据材质所需创建 pipeline 和 descriptor set
- 二者之间整合，把资源绑定到对应的 ds 上

### 使用 Vulkan 特性

- bindless
- dynamic rendering
- buffer device address
- mesh shader?

### 参考资料

https://developer.nvidia.com/blog/vulkan-dos-donts/
https://docs.vulkan.org/guide/latest/synchronization_examples.html
https://docs.vulkan.org/spec/latest/chapters/synchronization.html
https://docs.vulkan.org/guide/latest/extensions/VK_KHR_synchronization2.html

### 坑

如何区分 VARIABLE DESCRIPTOR COUNT
https://www.reddit.com/r/vulkan/comments/1jelm0z/spirvreflect_and_bindlessruntime_arrays/
https://github.com/KhronosGroup/SPIRV-Cross/issues/2171#issuecomment-1607198720

### 资源管理及绑定

- pipeline 资源：包括 pipeline、pipeline layout 和若干 descriptor set，对应一个 json 配置文件，其中指定了对应的 shader，管线属性和管线对应的 descriptor set，push constant 的值、大小和偏移量
- material：包括若干 descriptor set，对应一个 json 配置文件，其中制定了对应的 shader，texture 及其对应的 descriptor set（可以是 material 特有的或管线对应的），push constant 的值、大小和偏移量
- mesh: 包括顶点和索引数组，push constant 的值、大小和偏移量

## Frame Graph 备忘

两条执行线：

- graphics
- compute：执行 compute shader
- transfer 传输队列

### 编译过程：

- 标记 valid：

  - 找到所有输出为 targetResources 的 Task 节点标记为 valid
  - 迭代找到所有 valid 节点的输入资源的输出节点标记为 vaild

- 排序：
  - 收集第一批入度为 0 的 Task
  - 迭代把入度为 0 的 Task 的所有出边去掉

### 同步方法

对于使用同一资源的前后两个 Task：

- Queue 不同：Semaphore 同步:
  - 后面一个读：需要 Barrier 进行所有权转移
  - 后面一个写：不需要 Barrier
- Queue 相同，Layout 不同：Layout Transfer
- Queue 相同，Layout 相同：
  - 两个都是读操作：无需特别处理
  - 其他情况：插入一个 Barrier
    所有 Task 共用一个 timelineSemaphore，每个 Task 以其自身在顺序列表中的下标为编号触发信号量

实际过程中：

- 外部资源的第一次使用（prevUsedRef==nullptr）：如果 Layout 不同，Image 需要做 Layout Transition
- prevUsedRef!=nullptr，收集属于同一个 prevUsedTask 的所有 prevUsedRef：
  - prevUsedTask 的 Type 和当前 Task 不同且不使用同一个队列：等待 prevUsedTask 对应的 timelineSemaphore，并对每个资源进行所有权转换
  - 其他情况：对每个资源除了 R-R 的情况插入一个 Barrier，Layout 不同则进行 Layout Transition

Task 运行结束后：

- 更新所有用到的资源的 lastUsed
- 如果存在 crossQueue 的资源，进行所有权转移并 signal Timeline Semaphore

### 注意事项

- Timeline Semaphore 不能重置
- 每个 Pass 对一个资源的操作都需要了解要对其进行的下一个操作以保证所有权转移可以正常进行，因此某一帧的最后一个操作也需要了解下一帧的第一个操作

### 坑

SYNC-HAZARD-WRITE-AFTER-READ error with swapchain acquisition and command buffer submission
https://stackoverflow.com/questions/77871832/sync-hazard-write-after-read-error-with-swapchain-acquisition-and-command-buffer
https://github.com/KhronosGroup/Vulkan-ValidationLayers/issues/7193#issuecomment-1875960974


## Deferred Rendering

### GBuffer 组织

|名称|格式|内容|备注|
|-|-|-|-|
|GBuffer0|R8G8B8A8_UNorm|BaseColor(rgb) + Occlusion(a)||
|GBuffer1|A2R10G10B10_UNormPack32|ViewNormal(rgb10-bit) + 预留标记(a)||
|GBuffer2|R8G8B8A8_UNorm|Metallic(r) + Roughness(g)||
|GBuffer3|R16G16B16A16_SFLOAT|运动信息|xy 为历史 UV 与当前抖动 UV 的差，z 为 `log2(1 + previousClip.w)`，w 为有效标记|

主深度附件同时用于深度测试和 shader 采样，创建时包含 `VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT`。深度采用 Vulkan 的 `[0, 1]` 范围、`LESS` 测试和清除值 `1`。读取方通过 Frame Graph 声明 shader 读取及相应布局转换。

`scene_depth.glsl` 使用点采样和当前相机的 `invProjection` 恢复正的视空间线性深度，背景返回 `0`。启用 TAA 时，该矩阵包含与当前深度一致的投影抖动。延迟光照、SSAO、decal、大气和 TAA 共用此读取约定；TAA 历史中的深度仍使用对数编码。

GBuffer 材质 fragment shader 的输出 location 为：`0` 底色和遮蔽、`1` 视空间法线、`2` 金属度和粗糙度、`3` 运动信息、`4` 线性 HDR 自发光颜色。自定义材质及导入生成的 shader 必须符合此布局并重新编译；无自发光的材质也必须在 location `4` 输出 RGB 零值，以正确覆盖被遮挡表面的自发光。

GBuffer pass 将 `HDRColorManager` 管理的当前 HDR color 作为第五个颜色附件，清除为 `(0, 0, 0, 1)`，随深度测试覆盖写入自发光 RGB 和 alpha `1`。延迟光照通过 Frame Graph 接入该 HDR 资源节点，以 `LOAD` 保留颜色并声明颜色附件读写访问，使用 RGB 加法混合叠加直接光照和间接光照，保持 alpha。自发光不受材质 AO、SSAO 或表面光照阴影衰减；合成后的 HDR 颜色继续参与大气、透明物体和后处理，亮部可产生 Bloom。

`test_render` 中的 `OrangeEmissiveMaterial` 使用 `emissive` 常量的 RGB 表示线性颜色、A 表示强度，默认强度为 `20`。

## TODO

实现 descriptor set 回收


## 资源更新流程规范

资源更新包括以下几个步骤：

- CPU数据更新：更新1份GPU Buffer，设置updateCnt=MAX_FRAMES_IN_FLIGHT
- GPU数据更新(SyncToGPU)：每一帧检查updateCnt，不为0就把数据拷贝到当前帧对应的GPU Buffer里
- 描述符集更新：在onTransientReady回调里更新
- 资源增删(UpdateResources)：每一帧在frameGraph->Sync之后和frameGraph->PrepareForExecute之前进行增删
- framegraph更新(UpdateFrameGraph)：每一帧在资源增删之后和frameGraph->PrepareForExecute之前进行更新