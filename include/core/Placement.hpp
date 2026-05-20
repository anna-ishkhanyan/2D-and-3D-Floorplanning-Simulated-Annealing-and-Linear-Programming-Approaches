#pragma once
#include <vector>

struct ModulePlacement {
    int moduleId{};
    int x{};
    int y{};
    int z{};
    int width{};
    int height{};
};

struct Placement {
    std::vector<ModulePlacement> modules;
    int bboxWidth{0};
    int bboxHeight{0};
    int bboxArea{0};
};
