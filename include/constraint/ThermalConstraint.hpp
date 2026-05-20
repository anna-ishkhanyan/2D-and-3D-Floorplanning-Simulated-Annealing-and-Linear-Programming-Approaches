#pragma once
#include "Constraint.hpp"

// ThermalConstraint models heat dissipation in a stacked 3D IC.
//
// Assumption: the heat sink is attached to the bottom of the chip (layer 0).
// Heat generated on higher layers must travel through more silicon before
// reaching the heat sink, so those layers run hotter.
//
// Penalty = sum over layers z of:
//               z * sum of (module_area) for modules on layer z
//
// This penalises placing large (high-power) modules on upper layers.
// For single-layer designs (z == 0 for all modules) the penalty is always 0.
class ThermalConstraint : public Constraint {
public:
    std::string name() const override;
    double computePenalty(const Problem&   problem,
                          const Placement& placement) const override;

    static double computeRaw(const Problem& problem, const Placement& placement);
};
