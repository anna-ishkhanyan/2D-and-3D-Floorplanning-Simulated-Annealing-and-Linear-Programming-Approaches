#pragma once
#include <vector>
#include "Module.hpp"
#include "Net.hpp"

struct Problem {
    std::vector<Module> modules;
    std::vector<Net> nets;
    int numLayers{1};
    int outlineWidth{0};
    int outlineHeight{0};
};
