#pragma once
#include <string>
#include "core/Problem.hpp"

class Parser {
public:
    static Problem parseProblem(const std::string& blockFile,
                                const std::string& netsFile);
};