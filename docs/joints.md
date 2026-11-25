# 物理约束组件

每种物理约束对应独立组件，例如 `FixedJoint`、`HingeJoint` 和 `SliderJoint`。同一实体可以同时持有不同类型的约束组件，每个组件表示一条连接，同类型组件最多一个。组件通过显式实体引用连接两个 `RigidBody`，场景父子关系不决定连接关系。同一个刚体可以被多个 Joint 引用。Joint 不改变碰撞过滤；需要时通过物理层配置连接刚体之间的碰撞。

支持 `fixedJoint`、`pointJoint`、`hingeJoint`、`sliderJoint`、`distanceJoint`、`coneJoint`、`swingTwistJoint`、`sixDOFJoint`、`gearJoint`、`rackAndPinionJoint`、`pulleyJoint`。Path 和车辆组件尚未接入。

## 场景格式与引用

组件的 `type` 指定具体组件，例如 `hingeJoint`、`sliderJoint`。`body1`、`body2`、`joint1`、`joint2` 使用当前场景文件 `objects[].id`。`0` 表示空引用：`body1 = 0` 连接世界；`body2 = 0` 表示尚未配置第二端，此时不创建运行时约束。

```json
{
  "type": "hingeJoint",
  "body1": 10,
  "body2": 20,
  "settings": {
    "point1": [0, 1, 0],
    "point2": [-0.5, 0, 0],
    "hingeAxis1": [0, 1, 0],
    "hingeAxis2": [0, 1, 0],
    "normalAxis1": [1, 0, 0],
    "normalAxis2": [1, 0, 0],
    "limitsMin": -1.5707963,
    "limitsMax": 1.5707963,
    "maxFrictionTorque": 0.5
  }
}
```

文件中必须存在 ID 为 10、20 的对象。引用在解析时转换为 SceneData registry 的实体；Clone、预制体展开、实例化分别重映射到目标 registry。运行时 C++ 的各类型 `JointData<Settings>` 使用实际实体，导出时转换回文件内部 ID。保存子树时，引用目标必须也位于子树内；指向已删除实体或子树外实体的引用会使导出返回错误，调用方需要清除或重新绑定引用。

所有连接点与坐标轴均相对于各端刚体的**物体原点**，不应用实体缩放；创建约束时转换到 Jolt 质心局部空间。世界端的坐标直接为世界坐标。`pulleyJoint` 的 `fixedPoint1/2` 始终为世界坐标，实例化的根变换不会改变它们。

轴必须归一化，同一参考坐标系的两个轴必须垂直。角度为弧度，长度为米，力为 N，力矩为 N·m。运行时配置不提供 `space` 或自动连接点开关，连接点显式存储在上述坐标系中。

## 配置属性

`settings` 中的公共属性：

| 属性 | 默认值 | 含义 |
| --- | --- | --- |
| `enabled` | `true` | 参与约束求解 |
| `constraintPriority` | `0` | 求解优先级 |
| `numVelocityStepsOverride` | `0` | 速度迭代数，0 使用全局值，最大 255 |
| `numPositionStepsOverride` | `0` | 位置迭代数，0 使用全局值，最大 255 |
| `drawConstraintSize` | `1` | Jolt 调试绘制尺寸 |
| `userData` | `0` | uint64 用户数据 |

以下 `1/2` 表示两个分别命名的属性。

| 组件 type | 专有 settings 属性 |
| --- | --- |
| `fixedJoint` | `point1/2`、`axisX1/2`、`axisY1/2` |
| `pointJoint` | `point1/2` |
| `hingeJoint` | `point1/2`、`hingeAxis1/2`、`normalAxis1/2`、`limitsMin/Max`、`limitsSpringSettings`、`maxFrictionTorque`、`motorSettings` |
| `sliderJoint` | `point1/2`、`sliderAxis1/2`、`normalAxis1/2`、`limitsMin/Max`、`limitsSpringSettings`、`maxFrictionForce`、`motorSettings` |
| `distanceJoint` | `point1/2`、`minDistance`、`maxDistance`、`limitsSpringSettings` |
| `coneJoint` | `point1/2`、`twistAxis1/2`、`halfConeAngle` |
| `swingTwistJoint` | `position1/2`、`twistAxis1/2`、`planeAxis1/2`、`swingType`、`normalHalfConeAngle`、`planeHalfConeAngle`、`twistMinAngle`、`twistMaxAngle`、`maxFrictionTorque`、`swingMotorSettings`、`twistMotorSettings` |
| `sixDOFJoint` | `position1/2`、`axisX1/2`、`axisY1/2`、`swingType`、`limitMin[6]`、`limitMax[6]`、`maxFriction[6]`、`limitsSpringSettings[3]`、`motorSettings[6]` |
| `gearJoint` | `hingeAxis1/2`、`ratio` |
| `rackAndPinionJoint` | `hingeAxis`、`sliderAxis`、`ratio` |
| `pulleyJoint` | `bodyPoint1/2`、`fixedPoint1/2`、`ratio`、`minLength`、`maxLength` |

默认值见 `include/component/joint.hpp`。SixDOF 数组顺序为平移 X/Y/Z、旋转 X/Y/Z，软限位数组仅包含三个平移轴。所有轴都可用 `[-FLT_MAX, FLT_MAX]` 表示自由轴，用 `[FLT_MAX, -FLT_MAX]` 锁定到零。

平移轴的两个端点相等时固定在该位移，例如 `[2, 2]` 固定在 2 米。最小值大于最大值时锁定到零。旋转轴除上述两种特殊写法外，两个端点都必须在 `[-π, π]` 内。相等的端点指定固定角度，允许的反向区间锁定到零。`swingType` 为 0（Cone）或 1（Pyramid）。Cone 的旋转 Y/Z 端点必须关于零对称，因此这两个轴只接受零作为固定角度。

Distance 的距离或 Pulley 的长度为 `-1` 时，在创建约束时根据当前端点计算。若计算后的最小值大于最大值，配置保留但运行时约束不创建。两个端点都不是 Dynamic 时，运行时约束也保持未加载。

弹簧属性为 `mode`（0：频率/阻尼比，1：刚度/阻尼系数）、`frequency` 或 `stiffness`、`damping`。频率或刚度为零时，限位为硬限位。

电机配置包含 `springSettings`、`minForceLimit`、`maxForceLimit`、`minTorqueLimit`、`maxTorqueLimit`。默认位置弹簧为 2 Hz、阻尼比 1，输出范围为 ±FLT_MAX。

## 电机目标

支持电机的 Joint 在组件顶层保存 `motor`：

```json
{
  "states": [2, 0, 0, 0, 0, 0],
  "targetPosition": [0.5, 0, 0],
  "targetOrientation": [0, 0, 0, 1],
  "targetVelocity": [0, 0, 0],
  "targetAngularVelocity": [0, 0, 0]
}
```

各类型使用的状态和目标见下表。状态为 0（Off）、1（Velocity）、2（Position）。SwingTwist 和 SixDOF 的目标四元数顺序为 x/y/z/w，必须归一化。批量设置 Hinge 或 Slider 的 `Motor` 时可省略 `TargetOrientation`。

| 类型 | 状态与目标 |
| --- | --- |
| Hinge | `states[0]`；`targetPosition.x` 为角度；`targetAngularVelocity.x` 为角速度 |
| Slider | `states[0]`；`targetPosition.x` 为位移；`targetVelocity.x` 为速度 |
| SwingTwist | `states[0]` 为 swing，`states[1]` 为 twist；使用目标四元数和角速度 |
| SixDOF | 六个状态依次控制 TX/TY/TZ/RX/RY/RZ；使用全部目标向量和四元数 |

C++ 构造配置 `JointData<Settings>` 时，通过 `SetMotor` 提交 `JointMotorData`，通过 `GetMotor()` 读取已保存的目标。校验失败时保留原配置。未使用的状态槽保持 Off，未使用的向量分量保持零，未使用的四元数保持单位旋转。

SwingTwist 和 SixDOF 的 `*CS` 目标使用约束空间。C++ 组件通过 `SetMotorState`、`SetTargetAngle`、`SetTargetPosition` 和对应的 `*CS` 方法更新电机；C# 暴露同名属性。电机修改会唤醒关联刚体。`SetMotor` / `Motor` 也支持批量提交电机目标。`Joint.Enabled` 控制启用状态，`Joint.Info` 提供类型与端点，`Joint.IsLoaded` 表示运行时约束是否已创建。

```csharp
var joint = new HingeJoint(jointEntity);
joint.MotorState = JointMotorMode.Position;
joint.TargetAngle = 0.5f;
```

## 传动依赖与生命周期

Gear 的 `joint1/2` 可引用两个 Hinge；RackAndPinion 的 `joint1` 可引用 Hinge，`joint2` 可引用 Slider。两个引用要同时提供或同时为空。被引用 joint 的 `body2` 必须分别等于传动约束的 `body1/2`，用于明确角度/位移的正方向。传动轴需与对应 Hinge/Slider 轴保持一致。

没有 joint 引用时，传动约束只执行速度耦合；提供引用后，还会修正累计位置误差。Gear 的关系为 `angle1 = -ratio * angle2`；RackAndPinion 为 `angle = ratio * translation`。

PhysicsManager 维护 `bodyJoints` 和 `jointDependents` 两个反向索引。约束身份包含实体 ID 和组件类型；刚体索引按实体查找，传动依赖索引按具体约束身份查找。正向引用以 Joint 配置为准，索引不序列化。当前 SceneManager 使用单一运行时 registry。

创建时先登记所有 Joint，再创建普通约束与传动约束。删除或重建刚体前，先卸载关联约束及其传动依赖者。删除 Joint 组件会卸载依赖它的传动约束，但保留依赖者配置；在同一实体上补回兼容的组件后，关联约束重新创建。被依赖组件的第二端不能直接修改，需先解除传动引用。

编辑器更换刚体运动类型或碰撞形状时，关联约束会重新创建。各具体组件的 `ApplyData` 校验完整构造配置、更新索引并重建约束。属性读写及场景结构变更必须在主线程物理更新之外执行。

## C++ 与 C# 类型

C++ 的 `Joint` 是公共运行时基类，负责启用状态和约束卸载；`JointComponent<Settings>` 实现强类型配置、加载和应用。`HingeJoint` 等名称是不同模板实例的别名，对应独立的 EnTT 组件存储。配置继承 `JointReferences`，各类型的 settings 继承 `JointCommonSettings`。更换类型需要删除相应组件并添加目标组件。

C# 的 `Joint` 提供 `Entity`、`Type`、`Info`、`Enabled`、`IsLoaded` 和公共属性。`Joint<TSettings>.Settings` 返回完整配置的只读快照。各具体组件提供直接属性或方法，互操作层只传递对应参数，由 C++ 组件校验、更新保存数据并调用 Jolt 接口。通过 `GetComponent<HingeJoint>()` 等具体类型查找组件。

## 直接属性接口

| 组件 | 属性或方法 |
| --- | --- |
| 全部 | `Enabled`、`ConstraintPriority`、`NumVelocityStepsOverride`、`NumPositionStepsOverride`、`DrawConstraintSize`、`UserData` |
| Point | `Point1`、`Point2` |
| Hinge | `Limits` / `SetLimits`、`LimitsSpringSettings`、`MaxFrictionTorque`、`MotorSettings`、`MotorState`、`TargetAngle`、`TargetAngularVelocity` |
| Slider | `Limits` / `SetLimits`、`LimitsSpringSettings`、`MaxFrictionForce`、`MotorSettings`、`MotorState`、`TargetPosition`、`TargetVelocity` |
| Distance | `Distance` / `SetDistance`、`LimitsSpringSettings` |
| Cone | `HalfConeAngle` |
| SwingTwist | `NormalHalfConeAngle`、`PlaneHalfConeAngle`、`TwistLimits` / `SetTwistLimits`、`MaxFrictionTorque`、`SwingMotorSettings`、`TwistMotorSettings`、`SwingMotorState`、`TwistMotorState`、`TargetOrientationCS`、`TargetAngularVelocityCS` |
| SixDOF | `TranslationLimits` / `SetTranslationLimits`、`RotationLimits` / `SetRotationLimits`、按轴 `Get/SetLimitsSpringSettings`、`Get/SetMaxFriction`、`Get/SetMotorSettings`、`Get/SetMotorState`，以及 `TargetPositionCS`、`TargetVelocityCS`、`TargetOrientationCS`、`TargetAngularVelocityCS` |
| Pulley | `Length` / `SetLength` |
| Gear、RackAndPinion | `SetConstraints(joint1, joint2)` |

C++ 使用对应的 `GetX` / `SetX` 方法。`Limits`、`Distance`、`Length`、`TwistLimits` 是包含 `Min` / `Max` 的 `JointLimits`；SixDOF 的向量范围使用 `JointVectorLimits`。C# 的轴索引使用 `JointAxis`，限位弹簧仅接受三个平移轴。C++ 按轴 getter 要求调用方传入有效轴，互操作入口会检查外部轴索引。

直接属性 setter 保持已加载的 constraint 对象，物理参数修改会唤醒关联刚体。组件未加载时保存修改，待依赖恢复后应用。验证失败时配置及约束保持不变，C# 抛出 `InvalidOperationException`。`DrawConstraintSize` 保存绘制尺寸，并在启用 Jolt 调试绘制的构建中同步到约束。

Distance 和 Pulley 的直接范围 setter 接受有限的非负值，且最小值不能大于最大值。构造配置中的 `-1` 表示创建时自动计算；约束已加载时，直接范围 getter 返回 Jolt 解析后的值。电机目标 getter 在已加载时返回 Jolt 接受的目标值，包括角度、位置或旋转限位产生的钳制。

```csharp
var hinge = new HingeJoint(jointEntity);
hinge.Enabled = true;
hinge.SetLimits(-1.0f, 1.0f);
hinge.MaxFrictionTorque = 0.5f;
var motorSettings = hinge.MotorSettings;
motorSettings.MaxTorqueLimit = 10.0f;
hinge.MotorSettings = motorSettings;
hinge.MotorState = JointMotorMode.Position;
hinge.TargetAngle = 0.5f;
```

`SetConstraints` 更新传动依赖索引，并通过 Jolt `SetConstraints` 原位绑定已加载的 Hinge / Slider。所引用组件尚未加载时，传动约束保持未加载，等待依赖恢复。两端均为空时使用速度耦合。

## 连接配置与编辑器

`SetBodies(body1, body2)` 修改刚体连接并重建约束。多数局部锚点、坐标轴、传动比以及 SwingTwist / SixDOF 的 `SwingType` 属于构造参数，通过 `Configure(settings)` 提交完整配置。Point 的锚点有专用 Jolt setter，可直接修改。运行时 C# 的空实体使用 `Joint.World` / `Joint.Unassigned`（`uint.MaxValue`）；JSON 文件的空引用使用 `0`。

```csharp
var settings = hinge.Settings;
settings.Point1 = new JointPoint(0, 1, 0);
hinge.Configure(settings);
```

连接点在 C# 使用双精度 `JointPoint`，轴向使用 `NVec3`。完整配置的 SixDOF 数组使用固定长度内联数组。`Configure` 校验配置与引用后重建约束及传动依赖，适用于构造参数的成组修改。

编辑器 Inspector 在字段变化时调用对应的组件接口。修改刚体端点或构造参数会重建约束。修改坐标轴方向时，编辑器将方向归一化，并同步旋转同一坐标系的配对轴。传动引用通过两级菜单选择，选定第二个关节时绑定整对引用，选择 None 清空绑定。校验失败时保留组件当前值，并在日志中显示原因。
