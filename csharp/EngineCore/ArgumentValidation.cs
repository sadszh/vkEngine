using System.Runtime.CompilerServices;

namespace vkEngine.EngineCore
{
    internal static class ArgumentValidation
    {
        internal static float FiniteNonNegative(float value, [CallerArgumentExpression(nameof(value))] string? paramName = null)
        {
            if (!float.IsFinite(value) || value < 0)
                throw new ArgumentOutOfRangeException(paramName);
            return value;
        }
    }
}
