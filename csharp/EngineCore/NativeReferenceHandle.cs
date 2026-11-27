using System.Runtime.InteropServices;

namespace vkEngine.EngineCore
{
    internal sealed unsafe class NativeReferenceHandle : SafeHandle
    {
        private readonly delegate* unmanaged[Cdecl]<nint, void> release;

        internal NativeReferenceHandle(nint ownedReference) : base(IntPtr.Zero, true)
        {
            if (ownedReference == 0)
                throw new InvalidOperationException("Could not acquire the native reference.");
            release = NativeFunctionRegistry.Functions.ReleaseNativeReference;
            SetHandle(ownedReference);
        }

        public override bool IsInvalid => handle == 0;

        protected override bool ReleaseHandle()
        {
            release(handle);
            return true;
        }
    }
}
