#pragma once

#include <expected>
#include <string>

namespace vke_common
{
    template <typename T, typename E = std::string>
    using Result = std::expected<T, E>;
}
