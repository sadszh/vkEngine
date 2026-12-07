using System;

namespace vkEngine.EngineCore
{
    public sealed class Decal
    {
        public UInt32 Entity { get; }
        public Decal(UInt32 entity) { Entity = entity; }
    }
}
