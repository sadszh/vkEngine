using vkEngine.EngineCore;
namespace TestProj;

public sealed class TestNaviScript(uint entity) : EntityScript(entity)
{
    private const uint MeshId = 7, LinkId = 701;
    private static readonly NVec3 BodyOffset = new(0, 0.6f, 0);
    private static readonly NVec3[] Starts = [new(-15, 0, 8), new(-15, 0, 0), new(-15, 0, 5), new(4, 0, 0)];
    private static readonly NVec3[] Goals = [new(5, 0, 8), new(5, 0, 0), new(5, 0, 5), new(17, 0, 0)];
    private static readonly string[] Names = ["Ground + obstacle", "Area cost", "Flag filtering", "Off-mesh crossing"];
    private readonly NavQueryFilter filter = new();
    private readonly List<UIImage> dots = [];
    private readonly NVec3 extent = new(0.75f, 2, 0.75f);
    private NavMeshAgent agent = null!;
    private Transform transform = null!;
    private Canvas canvas = null!;
    private UIText status = null!;
    private NavPath path = null!;
    private NVec3 destination;
    private int scenario, waypoint, traversal;
    private bool initialized, expensive = true, restricted, linkEnabled = true, paused, jumping, pendingReplan;
    private float jumpTime, distance;
    private NVec3 jumpStart, jumpEnd;
    private string lastStatus = "";
    private NVec2 viewSize;

    public override void Start()
    {
        agent = GetComponent<NavMeshAgent>()!;
        transform = GetComponent<Transform>()!;
        canvas = GetComponent<Canvas>()!;
        status = (UIText)canvas.Find("Status")!;
        filter.IncludeFlags = 1 | 2 | 4;
        Input.CursorMode = CursorMode.Normal;
    }

    // All components and obstacle scripts have started before the first LateUpdate query.
    public override void LateUpdate()
    {
        // Canvas layout is established by the first rendered frame.
        var size = canvas.ResolvedSize;
        if (size.x <= 0 || size.y <= 0) return;
        bool resized = size.x != viewSize.x || size.y != viewSize.y;
        viewSize = size;
        bool replay = !initialized;
        initialized = true;
        for (int i = 0; i < Starts.Length; ++i)
            if (Input.IsKeyPressed((KeyCode)((int)KeyCode.D1 + i))) { scenario = i; replay = true; }
        if (Input.IsKeyPressed(KeyCode.C)) { expensive = !expensive; replay = true; }
        if (Input.IsKeyPressed(KeyCode.F)) { restricted = !restricted; replay = true; }
        if (Input.IsKeyPressed(KeyCode.L))
        {
            if (Navigation.SetLinkEnabled(MeshId, LinkId, !linkEnabled)) linkEnabled = !linkEnabled;
            replay = true;
        }
        replay |= Input.IsKeyPressed(KeyCode.R) || Input.IsKeyPressed(KeyCode.O);
        if (Input.IsKeyPressed(KeyCode.Space)) paused = !paused;
        filter.SetAreaCost(1, expensive ? 6 : 1);
        filter.ExcludeFlags = restricted ? (ushort)2 : (ushort)0;
        if (replay)
        {
            jumping = pendingReplan = false;
            transform.LocalPosition = Starts[scenario] + BodyOffset;
            destination = Goals[scenario];
            Replan();
        }
        if (Input.IsMouseButtonPressed(MouseButton.Left)) SetClickedDestination();
        if (resized && !replay) DrawPath();
        if (!paused) Advance(Time.DeltaTime);
        RefreshStatus();
        if (Input.IsKeyDown(KeyCode.Escape)) EngineStateManager.SetState(EngineState.Terminated);
    }

    private void Advance(float deltaTime)
    {
        if (jumping)
        {
            jumpTime = MathF.Min(1, jumpTime + deltaTime / 1.2f);
            var position = jumpStart + (jumpEnd - jumpStart) * jumpTime;
            position.y += 2 * MathF.Sin(MathF.PI * jumpTime);
            transform.LocalPosition = position + BodyOffset;
            if (jumpTime >= 1)
            {
                jumping = false;
                ++traversal;
                ++waypoint;
                if (pendingReplan) { pendingReplan = false; Replan(); }
            }
            return;
        }
        float step = deltaTime * 5;
        while (waypoint < path.PointCount && step > 0)
        {
            // Crossing starts only after reaching its entry, and resumes after its exit.
            if (traversal < path.TraversalCount && waypoint == path.GetTraversal(traversal).ExitPointIndex)
            {
                var crossing = path.GetTraversal(traversal);
                jumpStart = path.GetPoint(crossing.EntryPointIndex);
                jumpEnd = path.GetPoint(crossing.ExitPointIndex);
                jumpTime = 0;
                jumping = true;
                break;
            }
            var target = path.GetPoint(waypoint) + BodyOffset;
            var delta = target - transform.LocalPosition;
            float length = Length(delta);
            if (length <= step)
            {
                transform.LocalPosition = target;
                ++waypoint;
                step -= length;
            }
            else { transform.LocalPosition += delta * (step / length); break; }
        }
    }

    private void SetClickedDestination()
    {
        if (!Input.TryGetMouseRay(out var origin, out var direction) || direction.y >= -0.0001f) return;
        float t = -origin.y / direction.y;
        if (t < 0) return;
        var clicked = origin + direction * t;
        var screen = Project(clicked);
        if (screen.y < 200 || screen.y > 998) return;
        destination = clicked;
        if (jumping) pendingReplan = true;
        else Replan();
    }

    private void Replan()
    {
        path = agent.FindPath(destination, extent, filter);
        waypoint = traversal = 0;
        distance = 0;
        for (int i = 1; i < path.PointCount; ++i) distance += Length(path.GetPoint(i) - path.GetPoint(i - 1));
        DrawPath();
        Console.WriteLine($"Navigation: {Names[scenario]}, {path.Status}, {distance:F1}m, {path.TraversalCount} crossing(s)");
    }

    private void RefreshStatus()
    {
        string movement = paused ? "PAUSED" : jumping ? "JUMPING" : waypoint < path.PointCount ? "MOVING" : "STOPPED";
        string value = $"{scenario + 1} {Names[scenario]} | Obstacle {(TestNaviObstacleScript.Active ? "ON" : "OFF")} | Amber x{(expensive ? 6 : 1)} | Purple {(restricted ? "BLOCKED" : "ALLOWED")} | Link {(linkEnabled ? "ON" : "OFF")}\n"
            + $"{path.Status} | {distance:F1}m | {path.TraversalCount} crossing(s) | {movement}  -  Green dots: ground path; pink dots: jump; yellow square: goal";
        if (value == lastStatus) return;
        status.Text = lastStatus = value;
    }

    private static float Length(NVec3 v) => MathF.Sqrt(v.x * v.x + v.y * v.y + v.z * v.z);

    // Projection matches this fixture's fixed overview camera: (0,38,28), FOV 55.
    private NVec2 Project(NVec3 p)
    {
        float length = MathF.Sqrt(38 * 38 + 28 * 28), sin = 38 / length, cos = 28 / length;
        float depth = -sin * (p.y - 38) - cos * (p.z - 28);
        float up = cos * (p.y - 38) - sin * (p.z - 28);
        float tangent = MathF.Tan(55 * MathF.PI / 360);
        var size = viewSize;
        return new((0.5f + p.x / (depth * tangent * size.x / size.y) * 0.5f) * size.x,
                   (0.5f - up / (depth * tangent) * 0.5f) * size.y);
    }

    private void DrawPath()
    {
        int used = 0, crossing = 0;
        void Dot(NVec3 position, NVec4 color, float radius)
        {
            if (used == dots.Count)
            {
                var image = canvas.CreateImage($"PathDot{used}");
                image.HitTestEnabled = false;
                dots.Add(image);
            }
            var dot = dots[used++];
            var point = Project(position);
            dot.Color = color;
            dot.RectTransform = new RectTransform { OffsetMin = new(point.x - radius, point.y - radius), OffsetMax = new(point.x + radius, point.y + radius), Pivot = NVec2.Zero };
        }
        for (int i = 1; i < path.PointCount; ++i)
        {
            bool jump = crossing < path.TraversalCount && path.GetTraversal(crossing).ExitPointIndex == i;
            var start = path.GetPoint(i - 1);
            var end = path.GetPoint(i);
            int steps = Math.Max(1, (int)MathF.Ceiling(Length(end - start) / 0.45f));
            for (int j = 0; j <= steps; ++j)
            {
                float t = (float)j / steps;
                var p = start + (end - start) * t;
                p.y += jump ? 2 * MathF.Sin(MathF.PI * t) : 0.12f;
                Dot(p, jump ? new(1, 0.2f, 0.65f, 1) : new(0.2f, 1, 0.3f, 1), 3);
            }
            if (jump) ++crossing;
        }
        Dot(destination, new(1, 0.95f, 0.15f, 1), 7);
        for (int i = used; i < dots.Count; ++i) dots[i].Color = new(0, 0, 0, 0);
    }
}
