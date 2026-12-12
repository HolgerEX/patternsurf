#pragma once

#include "pattern/core/id.hpp"
#include "pattern/core/result.hpp"
#include "pattern/partition/partition.hpp"
#include "pattern/surface/coordinate_map.hpp"

#include <span>
#include <string>
#include <vector>

namespace pattern {

enum class BoundaryPolicyKind {
    endpoint_continuity,
    tangent_alignment,
    soft_endpoint_alignment
};

enum class BoundaryConstraintState {
    satisfied,
    not_satisfied,
    evaluated
};

struct BoundaryInterfaceContext {
    BoundaryId boundary;
    RegionId first_region;
    RegionId second_region;
};

struct CurveEndpointPair {
    ParameterPoint first_position;
    ParameterPoint second_position;
    Vector2 first_tangent;
    Vector2 second_tangent;
};

struct BoundaryPolicyDescriptor {
    std::string policy_id;
    BoundaryPolicyKind kind;
    double tolerance{1e-6};
    double weight{1.0};
};

struct BoundaryPolicyResult {
    BoundaryId boundary;
    std::string policy_id;
    BoundaryPolicyKind kind;
    bool hard;
    double measured_residual;
    double target;
    double tolerance;
    BoundaryConstraintState state;
    std::string message;
};

[[nodiscard]] Result<std::vector<BoundaryPolicyResult>>
evaluate_boundary_compatibility(
    const Partition& partition,
    BoundaryInterfaceContext interface,
    std::span<const CurveEndpointPair> endpoint_pairs,
    std::span<const BoundaryPolicyDescriptor> policies,
    std::span<const BoundaryPolicyKind> first_generator_capabilities,
    std::span<const BoundaryPolicyKind> second_generator_capabilities);

}  // namespace pattern
