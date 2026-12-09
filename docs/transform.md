# Transform 更新与刚体显示插值

`SceneTransformSystem` 负责场景变换的层级传播与组件通知。逻辑 Transform 保存当前场景姿态，显示组件可以使用单独计算的刚体插值姿态。

## 更新标志与组件通知

SceneTransformSystem 的变换接口通过 `TransformUpdateFlags updateFlags` 控制组件通知，标志沿子树传播；逻辑 Transform 与导航组件照常更新。可使用以下宏，并通过按位或 `|` 组合：

| 宏 | 通知范围 |
| --- | --- |
| `VKE_TRANSFORM_UPDATE_NONE` | 不通知物理与显示组件 |
| `VKE_TRANSFORM_UPDATE_PHYSICS` | 物理组件 |
| `VKE_TRANSFORM_UPDATE_PRESENTATION` | 显示组件，接口默认值 |
| `VKE_TRANSFORM_UPDATE_ALL` | 物理与显示组件，等于以上两个标志按位或 |

刚体物理回写使用 `VKE_TRANSFORM_UPDATE_NONE`，显示组件在本帧的 `UpdateRigidBodyPresentation` 中统一同步，包括关闭插值的刚体。脚本变换操作与编辑模式下的变换修改使用 `VKE_TRANSFORM_UPDATE_ALL`。传感器和角色控制器的回写使用默认标志，保留即时显示同步。其他调用方若省略显示标志，须自行安排后续显示同步。

## 刚体显示姿态

RigidBody 的可选 JSON 字段 `interpolate` 默认为 `false`，编辑器通过 `Interpolate` 复选框设置，并随场景和预制体保存。关闭时显示最新物理姿态；开启时，在运行帧的 LateUpdate 和音频更新之后，按固定更新余量与步长之比对最近两步的位置线性插值、旋转球面插值。没有固定更新的运行帧也更新显示姿态。插值引入一个固定步长的显示时间偏移，不改变 Jolt 状态或供脚本读取、场景导出的 Transform。

显示姿态应用于模型、阴影、贴花、相机和灯光，普通子节点继承显示变换；带独立 RigidBody 的子节点按自己的世界姿态与插值开关显示。插值不会修改导航或物理组件。暂停时保持最近的显示姿态。脚本自行跟随目标的相机仍读取最新逻辑 Transform，本选项不会自动改变跟随脚本。骨骼关节姿态和 CharacterController 自身的插值不包含在此选项中。

## 相机逻辑查询与显示姿态

相机显示姿态参与刚体插值，`Renderer::GetCameraInfo()` 返回用于显示的相机数据。`Renderer::GetLogicalCameraInfo()` 通过当前相机的注册回调，使用相机实体的最新逻辑 Transform 和当前投影参数生成查询快照，不修改显示数据。回调按 registry 与实体 ID 定位组件，不持有可能因紧凑存储搬移而失效的组件指针。

`Input.TryGetMouseRay` 使用逻辑相机快照，因此在 FixedUpdate、LateUpdate 中及显示插值之后，射线均对应最新逻辑相机姿态。开启插值时，逻辑射线与延迟显示的画面可能存在偏移；此接口用于当前物理世界查询。编辑器自由相机等未注册逻辑查询回调的相机使用当前显示姿态。相机切换、移除和场景 Reset 与相机注册表共用生命周期。

## 插值开关与历史重置

C++ 通过 `RigidBody::SetInterpolationEnabled(bool)` 切换，`IsInterpolationEnabled()` 查询。切换和通过 SceneTransformSystem 同步到物理的变换修改会重置插值历史；原生代码直接通过 Jolt 传送刚体时，须同步场景 Transform 并调用 `ResetInterpolation(position, rotation)`，避免跨越传送路径插值。

整体调用顺序见[组件与系统的生命周期](script/lifecycle.md)。实现入口：[scene_transform_system.hpp](../include/scene_transform_system.hpp)、[scene_transform_system.cpp](../src/scene_transform_system.cpp)、[rigidbody.hpp](../include/component/rigidbody.hpp)。
