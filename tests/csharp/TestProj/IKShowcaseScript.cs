using System;
using vkEngine.EngineCore;

namespace TestProj;

// Markers are children of their animator entity, so both use the same model-space target.
public sealed class IKShowcaseScript : EntityScript
{
    [Export] public int Aim = 0;
    [Export] public int Marker = 0;
    private SkeletonAnimator? animator;
    private Transform? transform;
    private uint constraint;

    public IKShowcaseScript(uint entity) : base(entity) { }

    public override void Start()
    {
        if (Marker != 0)
            transform = GetComponent<Transform>();
        else
        {
            animator = GetComponent<SkeletonAnimator>();
            constraint = animator!.AddIK(Aim != 0 ? "HeadLook" : "RightHandReach");
        }
    }

    public override void LateUpdate()
    {
        float t = Time.TimeSinceStartup;
        NVec3 target = Aim != 0
            ? new NVec3(0.48f * MathF.Sin(t * 0.8f), 1.24f + 0.12f * MathF.Sin(t * 1.1f), 0.65f)
            : new NVec3(-0.32f + 0.08f * MathF.Sin(t), 1.02f + 0.1f * MathF.Sin(t * 1.3f), 0.22f + 0.06f * MathF.Cos(t));
        if (Marker != 0)
            transform!.LocalPosition = target;
        else if (Aim != 0)
            animator!.SetAimIK(constraint, target, new NVec3(0, 1, 0), 1f);
        else
            animator!.SetTwoBoneIK(constraint, target, new NVec3(0, -1, 0), 1f, 0.95f);
    }
}
