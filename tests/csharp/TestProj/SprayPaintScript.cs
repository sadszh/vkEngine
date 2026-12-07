using System;
using System.Numerics;
using vkEngine.EngineCore;

namespace TestProj;

public sealed class SprayPaintScript : EntityScript
{
    [Export] public long SprayPrefab = 1024;
    [Export] public float MaxDistance = 6.0f;
    [Export] public float SpraySize = 1.2f;
    [Export] public float ProjectionDepth = 2.4f;

    private Transform? cameraTransform;

    public SprayPaintScript(UInt32 entity) : base(entity) { }

    public override void Start()
    {
        cameraTransform = GetComponent<Transform>();
    }

    public override void LateUpdate()
    {
        if (cameraTransform == null || !Input.IsKeyPressed(KeyCode.T))
            return;

        // The test_render camera is a root entity, so its local transform is world space.
        NQuat rotation = cameraTransform.LocalRotation;
        Quaternion cameraRotation = Quaternion.Normalize(new Quaternion(rotation.x, rotation.y, rotation.z, rotation.w));
        Vector3 forward = Vector3.Transform(-Vector3.UnitZ, cameraRotation);
        if (!Physics.Raycast(cameraTransform.LocalPosition, new NVec3(forward.X, forward.Y, forward.Z),
            MaxDistance, out RaycastHit hit, ignoreEntity: Entity, includeSensors: false))
            return;

        // Sprays belong to static scenery; moving bodies still occlude the ray.
        if (hit.Entity == UInt32.MaxValue || new RigidBody(hit.Entity, hit.BodyID).MotionType != MotionType.Static)
            return;

        // Project along the spray ray so adjacent faces share continuous texture coordinates.
        // Depth spans both sides of the hit to include surfaces around a corner.
        if (!SceneManager.InstantiatePrefab((UInt64)SprayPrefab, hit.Point,
            new NQuat(cameraRotation.X, cameraRotation.Y, cameraRotation.Z, cameraRotation.W),
            new NVec3(SpraySize, SpraySize, ProjectionDepth)))
            Console.WriteLine("SprayPaintScript could not queue the spray prefab.");
    }
}
