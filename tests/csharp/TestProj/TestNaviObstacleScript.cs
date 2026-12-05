using vkEngine.EngineCore;
namespace TestProj;

public sealed class TestNaviObstacleScript(uint entity) : EntityScript(entity)
{
    public static bool Active { get; private set; } = true;
    private NavMeshObstacle obstacle = null!;
    private Transform transform = null!;
    private NVec3 position;

    public override void Start()
    {
        obstacle = GetComponent<NavMeshObstacle>()!;
        transform = GetComponent<Transform>()!;
        position = transform.LocalPosition;
        Active = obstacle.Enabled;
    }

    public override void Update()
    {
        if (!Input.IsKeyPressed(KeyCode.O)) return;
        Active = !Active;
        // Move the visible block with its navigation state; restore before inserting it.
        if (Active)
        {
            transform.LocalPosition = position;
            obstacle.Enabled = true;
        }
        else
        {
            obstacle.Enabled = false;
            transform.LocalPosition = position + new NVec3(0, -6, 0);
        }
    }

    public override void Unload() { Active = true; }
}
