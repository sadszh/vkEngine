using vkEngine.EngineCore;
namespace TestProj;

public sealed class TestNaviScript(uint entity) : EntityScript(entity)
{
    private NavMeshAgent agent = null!;
    private Transform transform = null!;
    private readonly NVec3 extent = new(1, 3, 1);
    private NavPath path = new(NavPathStatus.Failed, []);
    private int waypoint;
    private NVec3? destination;

    public override void Start()
    {
        agent = GetComponent<NavMeshAgent>()!;
        transform = GetComponent<Transform>()!;
        Input.CursorMode = CursorMode.Normal;
        Console.WriteLine("Left-click to move; O: toggle obstacle; R: replay left to right; Escape: exit.");
    }

    // Obstacle scripts apply their switches during Update before we query the mesh.
    public override void LateUpdate()
    {
        if (Input.IsKeyPressed(KeyCode.R))
        {
            transform.LocalPosition = new NVec3(-12, 0, 0);
            destination = new NVec3(12, 0, 0);
            Replan();
        }
        else if (Input.IsKeyPressed(KeyCode.O))
            Replan();
        if (Input.IsMouseButtonPressed(MouseButton.Left))
            SetClickedDestination();
        float step = Time.DeltaTime * 3;
        while (waypoint < path.Points.Length && step > 0)
        {
            var delta = path.Points[waypoint] - transform.LocalPosition;
            float distance = MathF.Sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
            if (distance <= step)
            {
                transform.LocalPosition = path.Points[waypoint++];
                step -= distance;
            }
            else
            {
                transform.LocalPosition += delta * (step / distance);
                break;
            }
        }
        if (Input.IsKeyDown(KeyCode.Escape)) EngineStateManager.SetState(EngineState.Terminated);
    }

    private void SetClickedDestination()
    {
        if (!Input.TryGetMouseRay(out var origin, out var direction) || direction.y >= -0.0001f)
            return;
        // The sample's walkable floors lie on the world-space Y=0 plane.
        float distance = -origin.y / direction.y;
        if (distance < 0)
            return;
        destination = origin + direction * distance;
        Replan();
    }

    private void Replan()
    {
        if (destination is not NVec3 target) return;
        var nextPath = agent.FindPath(target, extent);
        if (nextPath.Status != NavPathStatus.Complete)
        {
            path = new(NavPathStatus.Failed, []);
            waypoint = 0;
            Console.WriteLine("Destination is not reachable.");
            return;
        }
        path = nextPath;
        waypoint = 0;
    }
}
