using vkEngine.EngineCore;
namespace TestProj;

public sealed class TestNaviScript(uint entity) : EntityScript(entity)
{
    private const uint MeshId = 7, LinkId = 701;
    private static readonly NVec3 BodyOffset = new(0, 0.6f, 0);
    private static readonly NVec3[] Starts = [new(-15, 0, 8), new(-15, 0, 0), new(-15, 0, 5), new(4, 0, 0)];
    private static readonly NVec3[] Goals = [new(5, 0, 8), new(5, 0, 0), new(5, 0, 5), new(17, 0, 0)];
    private static readonly string[] Names = ["Ground + obstacle", "Area cost", "Flag filtering", "Off-mesh crossing"];
    private const int CrowdScenario = 4;
    private readonly NavQueryFilter filter = new();
    private readonly List<UIImage> dots = [];
    private readonly NVec3 extent = new(0.75f, 2, 0.75f);
    private Transform model = null!;
    private Canvas canvas = null!;
    private UIText status = null!;
    private NavPath path = null!;
    private NVec3 destination;
    private int scenario;
    private bool initialized, expensive = true, restricted, linkEnabled = true, paused, avoidance = true;
    private bool startOnNextStep;
    private float distance, jumpHeight;
    private NVec3? pendingGoal;
    private string lastStatus = "";
    private NVec2 viewSize;

    public override void Start()
    {
        model = GetComponent<Transform>()!;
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
        for (int i = 0; i <= CrowdScenario; ++i)
            if (Input.IsKeyPressed((KeyCode)((int)KeyCode.D1 + i))) { scenario = i; replay = true; }
        replay |= Input.IsKeyPressed(KeyCode.R);
        if (Input.IsKeyPressed(KeyCode.Space)) paused = !paused;
        if (Input.IsKeyDown(KeyCode.Escape)) EngineStateManager.SetState(EngineState.Terminated);

        if (scenario == CrowdScenario)
        {
            if (Input.IsKeyPressed(KeyCode.V)) { avoidance = !avoidance; replay = true; }
            if (replay) StartCrowd();
            int arrived = 0, unreachable = 0;
            foreach (var member in TestNaviAgentScript.Crowd)
            {
                switch (member.Agent.MoveState)
                {
                    case NavAgentMoveState.Arrived: ++arrived; break;
                    case NavAgentMoveState.Unreachable: ++unreachable; break;
                }
            }
            ShowStatus($"5 Crowd | Local avoidance {(avoidance ? "ON" : "OFF")} | {arrived}/{TestNaviAgentScript.Crowd.Count} arrived | {unreachable} unreachable{(paused ? " | PAUSED" : "")}\nAmber and pink swap sides. V replays the same crossing with avoidance toggled.");
            return;
        }

        if (Input.IsKeyPressed(KeyCode.C)) { expensive = !expensive; replay = true; }
        if (Input.IsKeyPressed(KeyCode.F)) { restricted = !restricted; replay = true; }
        if (Input.IsKeyPressed(KeyCode.L))
        {
            if (Navigation.SetLinkEnabled(MeshId, LinkId, !linkEnabled)) linkEnabled = !linkEnabled;
            replay = true;
        }
        replay |= Input.IsKeyPressed(KeyCode.O);
        var solo = TestNaviAgentScript.Solo;
        if (replay)
        {
            foreach (var member in TestNaviAgentScript.Crowd) member.Park();
            solo.Root.LocalPosition = Starts[scenario];
            solo.Agent.Stop();
            jumpHeight = 0;
            pendingGoal = null;
            filter.SetAreaCost(1, expensive ? 6 : 1);
            filter.ExcludeFlags = restricted ? (ushort)2 : (ushort)0;
            Preview(Goals[scenario]);
            startOnNextStep = true;
        }
        model.LocalPosition = solo.Root.LocalPosition + BodyOffset + new NVec3(0, jumpHeight, 0);
        if (pendingGoal is NVec3 goal && jumpHeight == 0)
        {
            pendingGoal = null;
            Replan(goal);
        }
        if (Input.IsMouseButtonPressed(MouseButton.Left)) SetClickedDestination();
        if (resized && !replay) DrawPath();
        RefreshStatus();
    }

    private void StartCrowd()
    {
        TestNaviAgentScript.Solo.Park();
        model.LocalPosition = TestNaviAgentScript.Solo.Root.LocalPosition;
        foreach (var dot in dots) dot.Color = new(0, 0, 0, 0);
        foreach (var member in TestNaviAgentScript.Crowd)
        {
            member.Root.LocalPosition = member.StartPosition;
            member.Agent.Stop();
            member.Agent.AvoidanceEnabled = avoidance;
        }
        startOnNextStep = true;
    }

    public override void FixedUpdate(float deltaTime)
    {
        if (!initialized) return;
        // Let navigation sample the reset positions before requesting movement.
        if (startOnNextStep)
        {
            startOnNextStep = false;
            if (scenario == CrowdScenario)
                foreach (var member in TestNaviAgentScript.Crowd)
                {
                    var start = member.StartPosition;
                    // The two plazas are mirrored around x = -5.
                    if (!member.Agent.SetDestination(new(-10 - start.x, start.y, start.z), extent))
                        Console.WriteLine($"Crowd destination rejected for {start}");
                }
            else if (!TestNaviAgentScript.Solo.Agent.SetDestination(destination, extent, filter))
                Console.WriteLine($"Solo destination rejected for {destination}");
            return;
        }
        if (paused) return;
        if (scenario == CrowdScenario)
        {
            foreach (var member in TestNaviAgentScript.Crowd) member.Follow();
            return;
        }
        var solo = TestNaviAgentScript.Solo;
        solo.Follow();
        jumpHeight = 0;
        // Apply the jump arc to the model while the agent follows the link on its navigation root.
        for (int i = 0; i < path.TraversalCount; ++i)
        {
            var link = path.GetTraversal(i);
            var entry = path.GetPoint(link.EntryPointIndex);
            var exit = path.GetPoint(link.ExitPointIndex);
            var delta = exit - entry;
            var offset = solo.Root.LocalPosition - entry;
            float lengthSquared = delta.x * delta.x + delta.z * delta.z;
            if (lengthSquared == 0) continue;
            float t = (delta.x * offset.x + delta.z * offset.z) / lengthSquared;
            if (t <= 0 || t >= 1) continue;
            float dx = offset.x - t * delta.x, dz = offset.z - t * delta.z;
            if (dx * dx + dz * dz < 0.25f) jumpHeight = 2 * MathF.Sin(MathF.PI * t);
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
        if (jumpHeight > 0) pendingGoal = clicked;
        else Replan(clicked);
    }

    private void Replan(NVec3 goal)
    {
        if (!TestNaviAgentScript.Solo.Agent.SetDestination(goal, extent, filter)) return;
        startOnNextStep = false;
        Preview(goal);
    }

    private void Preview(NVec3 goal)
    {
        destination = goal;
        path = Navigation.FindPath(MeshId, TestNaviAgentScript.Solo.Root.LocalPosition, goal, extent, filter);
        distance = 0;
        for (int i = 1; i < path.PointCount; ++i) distance += Length(path.GetPoint(i) - path.GetPoint(i - 1));
        DrawPath();
    }

    private void RefreshStatus()
    {
        string movement = paused ? "PAUSED" : jumpHeight > 0 ? "JUMPING" : TestNaviAgentScript.Solo.Agent.MoveState.ToString();
        string value = $"{scenario + 1} {Names[scenario]} | Obstacle {(TestNaviObstacleScript.Active ? "ON" : "OFF")} | Amber x{(expensive ? 6 : 1)} | Purple {(restricted ? "BLOCKED" : "ALLOWED")} | Link {(linkEnabled ? "ON" : "OFF")}\n"
            + $"{path.Status} | {distance:F1}m | {path.TraversalCount} crossing(s) | {movement}  -  Green dots: ground path; pink dots: jump; yellow square: goal";
        ShowStatus(value);
    }

    private void ShowStatus(string value)
    {
        if (value == lastStatus) return;
        status.Text = lastStatus = value;
        Console.WriteLine(value);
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
