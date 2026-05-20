#pragma once
#include <variant>

struct SwapMove {
    int a{};
    int b{};
};

struct RotateMove {
    int moduleId{};
};

using Move = std::variant<SwapMove, RotateMove>;
