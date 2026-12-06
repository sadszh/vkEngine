using vkEngine.EngineCore;
namespace TestProj;

public sealed class TestNaviAgentScript(uint entity) : EntityScript(entity)
{
    [Export] public byte IsSolo;
    internal static TestNaviAgentScript Solo { get; private set; } = null!;
    internal static readonly List<TestNaviAgentScript> Crowd = [];
    internal NavMeshAgent Agent { get; private set; } = null!;
    internal Transform Root { get; private set; } = null!;
    internal NVec3 StartPosition { get; private set; }

    public override void Start()
    {
        Root = GetComponent<Transform>()!;
        Agent = GetComponent<NavMeshAgent>()!;
        StartPosition = Root.LocalPosition;
        if (IsSolo != 0) Solo = this;
        else
        {
            Crowd.Add(this);
            Park();
        }
    }

    internal void Park()
    {
        Agent.Stop();
        Root.LocalPosition = StartPosition + new NVec3(80, 0, 0);
    }

    internal void Follow()
    {
        if (Agent.TryGetSuggestedPosition(out var position))
            Root.LocalPosition = position;
    }

    public override void Unload()
    {
        if (IsSolo != 0) Solo = null!;
        else Crowd.Remove(this);
    }
}
