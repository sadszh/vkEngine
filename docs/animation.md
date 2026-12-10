# 动画系统

动画系统使用 ozz-animation 在 CPU 上采样和混合骨骼姿态，生成蒙皮矩阵，再由顶点着色器执行 GPU 蒙皮。`SkeletonAnimator` 同时管理实体的播放状态、骨骼遮罩、根运动增量、事件通知和蒙皮渲染资源。游戏逻辑通过播放参数和权重控制动画切换与叠加。

## 资产与播放实例

- `vke_common::Skeleton` 保存 ozz 骨架，包括关节层级、名称和静止姿态（rest pose），以及已绑定骨骼索引的挂点。关节和挂点索引属于该骨架。
- `vke_common::Animation` 保存 ozz 动画、`isAdditive`、`hasRootMotion`、可选根运动轨道和资产事件轨道。资产由 `AssetManager` 缓存并共享。
- `SkeletonAnimatorData` 是场景和预制体的数据表示，引用材质、网格、骨架及动画资产；资源解析完成后验证它们的兼容性。
- `SkeletonAnimator::AnimationState` 是一个片段的独立播放实例，保存时间、速度、权重、循环及播放开关、事件轨道、关节权重，并独占采样上下文和局部姿态缓冲。同一动画资产可以用于多个播放状态，实例参数互不影响。

骨架必须非空，动画轨道数必须等于骨架关节数，动画时长必须有限且大于零。轨道数检查不能识别同数量但关节顺序不同的骨架，导入资产时必须保证动画轨道与骨架的关节顺序一致。

网格的 `joints` 将蒙皮调色板索引映射到骨架索引。其长度必须在 `1..256` 内，各索引必须有效；`invBindMatrices` 可以为空，否则数量必须与 `joints` 相同。256 限制针对网格使用的蒙皮关节数。

## 场景配置与保存

组件 JSON 示例（资产 ID 仅作示意）：

```json
{
  "type": "animator",
  "material": 101,
  "mesh": 102,
  "skeleton": 103,
  "castsShadow": true,
  "animations": [
    {
      "animation": 104,
      "weight": 1.0,
      "speed": 1.0,
      "timeRatio": 0.0,
      "playing": true,
      "loop": true,
      "eventsEnabled": true
    }
  ]
}
```

`material`、`mesh`、`skeleton` 为必需字段。`animations` 可为空；只有 additive 输入或没有有效普通输入时，基础姿态由 rest pose 提供。首个 `animations` 项省略 `weight` 时权重为 `1`，其余项默认为 `0`；`speed` 默认为 `1`，`timeRatio` 默认为 `0`，`playing`、`loop`、`eventsEnabled` 和组件的 `castsShadow` 默认为 `true`。兼容的单片段 `animation` 字段仅在没有 `animations` 字段时生效。

每个播放状态还可以配置 `jointMask` 和 `events`，见下文。`FillData` / `ToJSON` 保存当前播放参数、实例事件和遮罩；已解析的非空遮罩按骨架索引数组保存。采样缓存、通知队列和本步根运动增量属于运行时数据。

## 骨骼挂点与实体附着

骨骼资产 JSON 的可选 `sockets` 数组定义命名挂点，`.ozz` 文件保存骨架本体。每个挂点的 `transform` 使用场景变换格式，表示相对于骨骼的偏移；`rot` 为 `[x, y, z, w]` 四元数。

```json
{
  "type": 5,
  "id": 1024,
  "name": "CharacterSkeleton",
  "path": "animation/character_skeleton.ozz",
  "sockets": [
    {
      "name": "Weapon",
      "bone": "hand_r",
      "transform": {
        "pos": [0, 0, 0],
        "rot": [0, 0, 0, 1],
        "scl": [1, 1, 1]
      }
    }
  ]
}
```

挂点名称必须非空且唯一，骨骼名称必须非空。JSON 读取时校验格式，加载骨架后解析骨骼名称；名称缺失或歧义导致资源加载失败。省略 `sockets` 表示没有挂点。`Skeleton::FindSocket(name)` 返回索引，找不到时返回 `-1`；`SkeletonAnimator::GetSocketTransform(index)` 要求传入当前骨架的有效挂点索引，返回当前模型空间变换，不包含 inverse bind 矩阵。

附着实体使用 `SocketAttachment` 组件：

```json
{
  "type": "socketAttachment",
  "socketName": "Weapon"
}
```

`SocketAttachment` 绑定实体直接父实体上的挂点，组件只保存 `socketName`，空名称表示未绑定。有效绑定要求直接父实体具有 `SkeletonAnimator` 且包含指定挂点；场景加载和 C++ 绑定接口会校验这两个条件。场景父子层级决定附着依赖。

组件驱动附着实体的位置、旋转与缩放，将父实体的挂点模型空间变换写入局部 Transform，世界变换为父实体世界变换乘以挂点模型空间变换。挂点矩阵应可分解为不含剪切的有效 TRS。更新通过 `SceneTransformSystem` 传播到子实体和组件；各附着实体的局部姿态独立求值，嵌套附着通过父子变换传播。附着实体应由该组件驱动，避免同时由动态刚体或移动脚本写入姿态。

附着更新在原生及 C# `LateUpdate` 完成后执行。物理插值后的渲染姿态沿父子层级传播。暂停及编辑状态在展示更新前跟随现有骨骼姿态。更换父实体后，下次附着更新在新父实体上解析同名挂点；父实体缺少动画器、挂点不存在或实体成为根节点时清除绑定，保留当前 Transform。父实体销毁时，附着实体随子树销毁。移除附着组件保留当前 Transform，实体继续遵守场景父子关系。

编辑器支持添加／移除 `SocketAttachment`，Inspector 显示直接父实体并提供该父实体的挂点列表。骨骼资产的挂点定义通过资产 JSON 配置。C++ 使用 `SceneManager::AddComponent(entity, SocketAttachmentData)` 添加绑定，使用组件的公开成员函数 `SocketAttachment::BindSocket(registry, entity, data)` 修改绑定。添加组件时也调用 `BindSocket()` 校验并保存绑定；调用时，`entity` 必须是该组件所属的有效实体且具有 `Transform`。编辑器直接调用该成员函数，并在实体等待销毁时禁用挂点选择。绑定失败保持原有绑定，传入默认数据解除绑定；实体姿态在附着更新时同步。导出的附着配置需要连同持有挂点的父实体保存，才能作为有效绑定加载。C# 当前仅注册组件类型，尚无专用绑定和查询接口。

## 固定步求值与播放控制

每次 `SkeletonAnimator::FixedUpdate(deltaTime)` 执行以下流程：

1. 清空上步通知，将根运动输出重置为零位移和单位旋转。
2. 对 `playing` 的状态推进 `timeRatio += deltaTime * playbackSpeed / Duration()`，收集越过的事件及完成通知。
3. 采样参与混合的片段局部姿态，分别构建普通层与 additive 层，并计算普通层的根运动增量。
4. 使用 `BlendingJob` 混合局部姿态，再用 `LocalToModelJob` 沿骨架层级生成模型空间矩阵。
5. 按网格关节映射生成蒙皮矩阵；通知按本步发生时间稳定排序，等待脚本阶段分发。

循环状态将时间环绕到 `[0, 1)`；非循环状态将时间限制到 `[0, 1]`。负速度用于倒放。零权重状态仍推进时间；`playing=false` 停止推进，但有权重的暂停状态仍以当前姿态参与混合。非循环片段抵达终点后保持终点姿态和当前 `playing` 值。

构造和 `Start()` 使用零时间求值建立初始姿态。播放参数和遮罩的 setter 修改状态，姿态在后续求值时更新。`SetAnimationTimeRatio` 按循环模式环绕或限制输入，不为跳转区间产生事件或根运动。

C# `SkeletonAnimator` 提供 `AnimationCount` 及以下接口：

- `SetAnimationSpeed` / `GetAnimationSpeed`：播放速度。
- `SetAnimationTimeRatio` / `GetAnimationTimeRatio`：归一化时间。
- `SetAnimationLoop` / `GetAnimationLoop`：循环开关。
- `SetAnimationPlaying` / `GetAnimationPlaying`：播放开关。
- `SetAnimationWeight` / `GetAnimationWeight`、`SetBlendWeights`：混合权重。批量设置只修改传入的前若干个状态，数量不能超过 `AnimationCount`。

这些 C# 单片段接口检查播放状态索引，越界抛出 `ArgumentOutOfRangeException`。调用者应提供有限的速度、时间和混合权重。C++ `AddAnimation` 返回 `Result<void>`，检查资产及骨架兼容性后追加一个独立播放状态。

## 姿态混合与骨骼遮罩

普通动画以正权重参与混合，零权重和负权重普通层不采样。ozz 根据输入权重归一化混合，并在权重不足其混合阈值时补入 rest pose；因此权重不必相加等于 `1`。游戏逻辑可以逐步调整多个状态的权重实现过渡。

`isAdditive=true` 的资产作为相对于参考姿态的增量层，在基础姿态上叠加，支持正、负权重。该标记描述资产内容，普通姿态数据必须先转换为增量数据才能作为 additive 资产使用。

每个播放状态可以独立设置关节权重，范围为有限的 `[0, 1]`。未设置遮罩时所有关节权重为 `1`，有效混合权重由片段权重与关节权重共同决定。遮罩同时适用于普通层与 additive 层。

场景的 `jointMask` 支持两种表示：

```json
"jointMask": {
  "defaultWeight": 0.0,
  "joints": { "Spine": 1.0, "Chest": 1.0 }
}
```

命名形式默认 `defaultWeight=1`，`joints` 逐个覆盖指定关节，不自动覆盖其后代。加载时解析名称，不存在或重名的关节导致加载失败。也可使用按骨架索引排列的数组；非空数组长度必须等于骨架关节数，空数组表示默认全权重。

C# 通过 `JointCount`、`FindJoint` 查询骨架，使用 `SetJointWeight`、`SetSubtreeWeight`、`SetJointWeights`、`ResetJointWeights` 和 `GetJointWeight` 管理遮罩。`SetSubtreeWeight` 包含指定根关节及全部后代；`ResetJointWeights` 恢复全权重。`FindJoint` 对不存在的名称返回 `-1`，名称歧义抛出 `ArgumentException`，动画器不可用抛出 `InvalidOperationException`。遮罩读写的无效目标或参数抛出 `ArgumentException`；C++ 对应读写接口返回 `Result`。

## 根运动

带根运动的动画归档依次保存 ozz 动画、`Float3Track` 位移轨道、`QuaternionTrack` 旋转轨道，资产元数据以 `hasRootMotion=true` 声明。加载时计算整圈刚体变换 `C = M(1) * inverse(M(0))`，其中 `M(t)` 是根运动轨道在归一化时间 `t` 的变换。

每步输出的是相对于前一时刻的局部增量：

```text
inverse(M(previous)) * C^loops * M(current)
```

循环累计同时合成位移和旋转，支持倒放及单步跨越多圈。整圈变换使用平方求幂计算，复杂度为 `O(log(1 + |loops|))`；转弯片段的后续位移随整圈旋转一起变换。

根运动仅由参与混合的普通层贡献。位移按片段权重混合，旋转对齐四元数半球后加权并归一化；低于混合阈值时补入单位运动。暂停片段及没有根运动的普通片段仍以自身权重贡献单位运动，因此会稀释移动片段的结果。additive 层不贡献根运动，关节遮罩不影响根运动权重。

C++ 输出为 `rootMotionDeltaPosition`、`rootMotionDeltaRotation`，C# 对应 `RootMotionDeltaPosition`、`RootMotionDeltaRotation`。它们表示最近一次动画求值的增量，读取不会消费或清空。游戏逻辑应在 `FixedUpdate` 中按实体朝向转换局部位移，并将位移及旋转增量交给 Transform、角色控制器或物理逻辑应用；动画器本身不移动实体。多次读取同一步结果时应避免重复应用。

## GPU 蒙皮与渲染

CPU 为网格调色板的每一项计算 `models[mesh.joints[i]] * invBindMatrices[i]`；没有逆绑定矩阵时直接使用模型空间关节矩阵。`GetSkinningMatrices()` 返回组件内部矩阵的只读 span，调用者不应跨组件销毁持有它，其内容随动画求值更新。

每个在途渲染帧拥有骨骼缓冲及 descriptor set。渲染更新回调上传当前调色板，并保留前一渲染帧的调色板供运动矢量计算；历史无效时用当前矩阵初始化历史。默认蒙皮顶点着色器按每顶点四个关节索引及权重变换位置和法线，阴影渲染使用相同的当前骨骼数据。姿态按固定步求值，上传发生在渲染更新阶段；当前未实现固定步之间的显示插值。

## 离线转换与能力边界

`tools/gltf_anim_conv.exe` 将 glTF/GLB 蒙皮资源转换为引擎网格及 ozz 资源。动画相关选项：

- `--anim` 导出第一个动画，`--all` 导出全部动画。
- `--additive` 生成相对于首帧的增量动画，同时启用动画导出；注册资产时设置 `isAdditive=true`。参考姿态的缩放分量必须非零。
- `--root-motion` 提取模型空间 XZ 平移和 yaw，并将剩余姿态烘焙回选定关节；导出动画时配合 `--anim` 或 `--all` 使用，注册资产时设置 `hasRootMotion=true`。
- `--root-joint <name>` 指定唯一的根运动关节，默认选择 skin 根关节。选定关节须覆盖全部蒙皮关节，其祖先在整个片段中必须保持恒定变换且具有正的均匀缩放；不满足时需预先烘焙源资产。

运行时提供片段播放、混合、遮罩和事件等基础能力，状态转换与权重曲线由游戏逻辑控制。Socket、IK 以及 ragdoll 与动画集成尚未实现，见 [项目路线图](../readme.md#roadmap)。

## 动画事件与完成通知

动画时间轴由 `AnimationEventTrack` 保存。每个标记包含 `[0, 1]` 范围内的有限 `timeRatio` 和非空 `name`。同一时间可以有多个标记，按创建顺序分发；倒放时同一时间的标记仍保持该顺序。

### 资产与实例

Animation 资产 JSON 可以包含事件：

```json
"events": [
  { "timeRatio": 0.18, "name": "FootstepLeft" },
  { "timeRatio": 0.42, "name": "HitBegin" },
  { "timeRatio": 0.58, "name": "HitEnd" }
]
```

每个 `SkeletonAnimator::AnimationState` 创建时复制资产事件轨道。运行时编辑只影响该播放状态，其他实体或其他播放状态不受影响。场景中 `animations` 项可以通过 `events` 覆盖资产轨道；空数组表示无事件，省略字段表示使用资产轨道。`eventsEnabled` 默认为 `true`。

`FillData` / `ToJSON` 保存当前轨道及开关，因此保存场景或预制体可以保留运行时编辑结果。事件修改不会写回共享资产或 ozz 文件。ID 在当前轨道生命周期内稳定，移动、重命名不改变 ID，删除及清空后不复用 ID；JSON 重新加载时重新生成 ID。脚本应使用添加接口返回的 ID，或通过读取接口获取当前 ID。

### C# 时间轴编辑

```csharp
ulong hit = animator.AddAnimationEvent(0, 0.42f, "HitBegin");
animator.UpdateAnimationEvent(0, hit, 0.45f, "HitBegin");
AnimationEventMarker[] markers = animator.GetAnimationEvents(0);
bool removed = animator.RemoveAnimationEvent(0, hit);
animator.ClearAnimationEvents(0);
animator.SetAnimationEventsEnabled(0, false);
bool enabled = animator.GetAnimationEventsEnabled(0);
```

`GetAnimationEvents` 返回按时间排序的快照，包含 `ID`、`TimeRatio`、`Name`。编辑接口对无效动画器、索引或标记数据抛出参数异常；`RemoveAnimationEvent` 对无效目标或不存在的 ID 返回 `false`。`name` 支持 UTF-8。C++ 通过 `animator.animations[index].events` 的 `Add`、`Update`、`Remove`、`Clear`、`GetMarkers` 编辑轨道；`Add` 和 `Update` 返回 `Result`，调用者负责取得有效的播放状态索引。

新增和编辑只影响后续动画固定步，不补发已越过的标记。已生成的本步通知保存标记内容快照；回调中修改或删除标记不撤销该步剩余通知。

### 触发规则

- 正放检测 `(previous, current]`，倒放检测 `[current, previous)`。事件依据时间区间而非某个采样帧触发。
- 循环时每次越过标记都会通知，包括一个固定步跨过多圈。正放边界先发送上一圈的 `1`，再发送下一圈的 `0`；倒放顺序相反。两端是独立标记，重复配置会产生两次通知。
- 暂停、零速度、构造和 Start 的零时间求值不产生通知。初次播放不自动发送起点标记；`SetAnimationTimeRatio` 不补发跳转区间的事件。
- 普通事件要求 `eventsEnabled` 为真且片段权重大于零。多个混合片段可以各自通知；负权重 additive 片段不发送普通事件，骨骼遮罩不影响事件开关。
- 非循环片段从内部自然到达 `1`（正放）或 `0`（倒放）时产生一次完成通知。停留终点不重复，循环、暂停、手动跳到终点不算完成。重新进入片段内部后再次抵达终点可以再次完成。
- 完成通知不受权重和 `eventsEnabled` 影响，不改变 `playing`、权重或终点姿态。同一片段的终点事件先于完成通知。
- 同一个动画器的通知按本步发生时间排序，同一时刻按播放状态索引和轨道顺序排列。不同实体之间不保证通知顺序。一次固定步的绝对目标周期必须小于 `2^52`，超出范围或非有限值会记录错误并跳过该播放状态本步推进。

### 订阅与更新时序

```csharp
animator.AnimationEvent += e =>
{
    if (e.Name == "HitBegin") attackActive = true;
    else if (e.Name == "HitEnd") attackActive = false;
};
animator.AnimationCompleted += e =>
{
    if (e.AnimationIndex == attackIndex) attackFinished = true;
};
```

两种回调参数均为 `AnimationEvent`，包含 `AnimationIndex`、`AnimationAsset`、`EventID`、`TimeRatio`、`Name`、`Weight`、`Direction`。方向为 `+1` 或 `-1`；权重是产生通知时的快照。完成通知的 `EventID` 为 `0`、`Name` 为空、`TimeRatio` 为抵达的端点。

每个固定步先求值全部动画器，然后分发物理接触事件、动画通知，最后调用 C# `FixedUpdate` 和角色控制器等原生固定更新。动画通知先完整复制到托管快照，再执行用户回调。回调修改的动画参数影响下一动画固定步；设置的物理参数可以参与本步后续物理更新。

订阅按实体登记，多个 C# 包装对象共享订阅。组件移除、实体卸载、场景卸载和 Reset 会清理登记。原生通知转入托管快照时丢弃待销毁实体的通知；托管分发对每条通知按实体查找当前订阅，无订阅时跳过。每条通知取得委托后依次调用其中的回调，回调异常记录后继续分发。回调执行期间注销订阅、替换动画器或暂停运行，不撤销已取得的委托；同一实体上的新订阅可能收到本步快照中的后续通知。

事件不会细分物理时间步。一个固定步同时跨过 `HitBegin` 与 `HitEnd` 时，两者依次通知，但中间不执行额外碰撞检测。短攻击窗口需要游戏逻辑使用扫掠检测或区间判定。

## IK 姿态后处理

Skeleton 资产 JSON 的 `ik` 数组保存命名约束，`.ozz` 文件保存骨架本体。加载时解析骨骼名称并验证 Two Bone 的祖先关系。关节名称必须唯一匹配，三关节可以间隔辅助骨骼。

```json
"ik": [
  { "name": "RightHandReach", "type": "twoBone",
    "start": "mixamorig:RightArm", "middle": "mixamorig:RightForeArm",
    "end": "mixamorig:RightHand", "midAxis": [0, 0, 1] },
  { "name": "HeadLook", "type": "aim", "start": "mixamorig:Head",
    "forward": [0, 0, 1], "up": [0, 1, 0], "offset": [0, 0, 0] }
]
```

`midAxis` 位于中间关节局部空间，正向旋转应使两骨夹角张开，具体方向取决于骨架。Aim 的 forward、up、offset 位于目标关节局部空间。轴向须为单位向量，Aim 的 forward 和 up 不得平行。

Animator 的 IK 列表是运行时状态，初始为空，不参与组件 JSON、FillData 或场景保存。通过 `AddIK(name)` 引用 Skeleton 资产上的命名约束，按添加顺序求解；同名约束只能添加一次。新增约束的 weight 为 0，需要设置参数后才参与求解。

`AddIK` 返回当前 Animator 内稳定的 32 位运行时 ID（C++ 为 `Result<vke_ds::id32_t>`，C# 为 `uint`）。ID 从 1 开始单调递增，0 表示无效 ID；删除或清空不会重置分配器。其他约束的增删不影响已有 ID，删除后重新添加同名约束会获得新的 ID。调用方保存 AddIK 的返回值，用于后续读写和删除；ID 只适用于创建它的 Animator。

C++ `RemoveIK(id)` 返回 `Result<void>`，`ClearIK()` 清空约束，`GetIK(id)` 返回只读状态指针（不存在时为 nullptr），`GetIKStates()` 返回以 ID 为键的只读 map 引用。状态指针在对应约束被删除、清空或 Animator 被销毁时失效。C# 提供 `RemoveIK`、`ClearIK`、`IKCount` 和 `GetIK(id)`，GetIK 返回目标、pole、权重、soften、twist、类型及最近一次求解的 reached 快照。新增时定义不存在或同名约束已存在，以及删除或更新时 ID 无效，均不修改已有状态；C++ 返回 Result 错误，C# 抛出 ArgumentException。C# 的 GetIK 在 ID 无效时抛出 ArgumentException。

`target` 和非零 `poleDirection` 均位于骨架模型空间；pole 是方向而非位置。weight 和 soften 范围为 `[0,1]`，默认分别为 0 和 1；twist 为弧度，默认为 0。目标默认原点，pole 默认模型空间 +Y。参数在运行时持续生效，重新创建 Animator 时需要重新添加约束。世界坐标输入应由调用方用角色模拟世界矩阵的逆矩阵转换，位置使用齐次分量 1，方向使用 0。

每个固定步推进动画、事件和根运动。场景在原生 LateUpdate 后调用 PrepareIK，从基础混合姿态重建模型矩阵；C# LateUpdate 增删约束或设置本帧目标；随后 SolveIK 从基础混合姿态复制工作姿态，按添加顺序执行 ozz IKTwoBoneJob / IKAimJob，修正局部旋转并刷新受影响的模型矩阵子树，最后生成蒙皮矩阵并同步 Socket 附着。每帧从基础姿态开始，无固定更新的帧也不会累加修正。LateUpdate 首次添加的约束可在本帧求解，删除最后一个约束后本帧恢复基础姿态。IK 不修改根运动或实体 Transform，不参与物理步碰撞判定。

```csharp
// Start 中创建运行时约束并保存 ID。
uint handIK = animator.AddIK("RightHandReach");
uint headIK = animator.AddIK("HeadLook");
// LateUpdate 中分别向对应类型的约束提交模型空间目标。
animator.SetTwoBoneIK(handIK, new NVec3(-0.32f, 1.02f, 0.22f),
                     new NVec3(0, -1, 0), weight: 1f, soften: 0.95f, twist: 0f);
animator.SetAimIK(headIK, new NVec3(0.3f, 1.24f, 0.65f),
                 new NVec3(0, 1, 0), weight: 1f, twist: 0f);
```

C# GetJointModelPosition 在 LateUpdate 中读取 IK 前的基础姿态位置，求解后读取最终位置。C++ GetJointModelTransform 提供矩阵。`SetTwoBoneIK` 接受 target、poleDirection、weight、soften（默认 1）和 twist（默认 0）；`SetAimIK` 接受 target、poleDirection、weight 和 twist（默认 0）。两者均检查 ID 对应的约束类型。参数非法或约束类型不匹配时保留原值，C++ 返回 Result 错误，C# 抛出 ArgumentException。禁用约束可将 weight 设为 0。目标与起点重合或 pole 与目标方向共线时，该约束保留输入姿态。Inspector 可添加、删除和清空运行时约束，调整目标、pole、权重和 twist，Two Bone 还可调整 soften，显示求解器的 reached 输出；Two Bone 在权重不足 1 或目标处于软化区时可能返回未到达。

Two Bone 调整 start 和 middle 的旋转以定位 end；末端朝向、关节角度限制、脚底接触与锁脚策略由上层实现。Aim 为单关节求解。刚体显示插值在 IK 和挂点同步之后执行；使用插值刚体作为角色或目标时，视觉精确贴合需要对齐表现阶段空间。

`test_anim` 展示三个角色：中间为原始动画，左侧为右手 Two Bone 追踪，右侧为头部 Aim。红色小立方体表示运动目标，左侧手持物使用 SocketAttachment 跟随最终骨骼姿态。演示脚本在 LateUpdate 中更新目标。
