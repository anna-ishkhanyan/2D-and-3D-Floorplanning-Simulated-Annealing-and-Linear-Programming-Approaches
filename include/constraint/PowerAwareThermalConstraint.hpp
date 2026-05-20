#pragma once
#include "Constraint.hpp"
#include <vector>

// Power-aware thermal constraint.
//
// Replaces the area-proxy in ThermalConstraint with a connectivity-based
// power proxy: a module's power is proportional to the number of nets it
// participates in (more connections → more switching → more heat).
//
// Penalty = sum over modules m: z_m * power_m
//   where  power_m = number of nets containing module m
//          z_m     = layer index (0 = heat sink, higher = hotter)
//
// The module power weights are precomputed from Problem.nets in main.cpp
// and passed at construction so computePenalty stays O(modules).
class PowerAwareThermalConstraint : public Constraint {
    std::vector<double> modulePower_; // modulePower_[id] = net-degree of module id
public:
    explicit PowerAwareThermalConstraint(std::vector<double> modulePower)
        : modulePower_(std::move(modulePower)) {}

    std::string name() const override { return "PowerAwareThermal"; }
    double computePenalty(const Problem& problem,
                          const Placement& placement) const override;

    // Compute raw score from an externally supplied power vector — used in
    // main.cpp to report the unweighted metric regardless of which mode is on.
    static double computeRaw(const std::vector<double>& modulePower,
                             const Placement& placement);
};
