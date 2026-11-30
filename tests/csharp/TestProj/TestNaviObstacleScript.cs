using vkEngine.EngineCore;
namespace TestProj;

public sealed class TestNaviObstacleScript(uint entity) : EntityScript(entity)
{
    private NavMeshObstacle obstacle = null!;
    private UIText status = null!;

    public override void Start()
    {
        obstacle = GetComponent<NavMeshObstacle>()!;
        status = (UIText)GetComponent<Canvas>()!.Find("ObstacleStatus")!;
        RefreshStatus();
    }

    public override void Update()
    {
        if (!Input.IsKeyPressed(KeyCode.O)) return;
        obstacle.Enabled = !obstacle.Enabled;
        RefreshStatus();
    }

    private void RefreshStatus()
    {
        status.Text = $"Obstacle: {(obstacle.Enabled ? "ON - walk around" : "OFF - walk through")}\n"
            + "O: toggle obstacle | R: replay left to right\nLeft-click: destination | Esc: exit";
    }
}
