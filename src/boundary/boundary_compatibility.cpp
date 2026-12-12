#include "pattern/boundary/boundary_compatibility.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace pattern {
namespace {

Diagnostic diagnostic(ErrorCode code, std::string message)
{
    return {code, Severity::error, std::move(message)};
}

bool supports(
    std::span<const BoundaryPolicyKind> capabilities,
    BoundaryPolicyKind kind)
{
    return std::find(capabilities.begin(), capabilities.end(), kind)
        != capabilities.end();
}

double endpoint_gap(const CurveEndpointPair& pair)
{
    return std::hypot(
        pair.first_position.u - pair.second_position.u,
        pair.first_position.v - pair.second_position.v);
}

Result<double> tangent_angle(const CurveEndpointPair& pair)
{
    const double first_length =
        std::hypot(pair.first_tangent.x, pair.first_tangent.y);
    const double second_length =
        std::hypot(pair.second_tangent.x, pair.second_tangent.y);
    if (!std::isfinite(first_length) || !std::isfinite(second_length)
        || first_length == 0.0 || second_length == 0.0) {
        return Result<double>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Tangent alignment requires finite, non-zero tangent vectors."));
    }

    const double dot =
        (pair.first_tangent.x / first_length)
            * (pair.second_tangent.x / second_length)
        + (pair.first_tangent.y / first_length)
            * (pair.second_tangent.y / second_length);
    if (!std::isfinite(dot)) {
        return Result<double>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Tangent alignment produced a non-finite direction."));
    }
    return Result<double>::success(
        std::acos(std::clamp(dot, -1.0, 1.0)));
}

bool lies_on_interface(
    ParameterPoint point,
    ParameterPoint start,
    ParameterPoint end)
{
    const double edge_u = end.u - start.u;
    const double edge_v = end.v - start.v;
    const double edge_length = std::hypot(edge_u, edge_v);
    const double tolerance = 1e-9 * std::max(1.0, edge_length);
    if (!std::isfinite(point.u) || !std::isfinite(point.v)
        || !std::isfinite(edge_length) || edge_length == 0.0) {
        return false;
    }

    const double offset_u = point.u - start.u;
    const double offset_v = point.v - start.v;
    const double projection = (offset_u * edge_u + offset_v * edge_v)
        / (edge_length * edge_length);
    if (!std::isfinite(projection)
        || projection < -tolerance / edge_length
        || projection > 1.0 + tolerance / edge_length) {
        return false;
    }
    const double clamped_projection = std::clamp(projection, 0.0, 1.0);
    return std::hypot(
        point.u - (start.u + clamped_projection * edge_u),
        point.v - (start.v + clamped_projection * edge_v)) <= tolerance;
}

}  // namespace

Result<std::vector<BoundaryPolicyResult>> evaluate_boundary_compatibility(
    const Partition& partition,
    BoundaryInterfaceContext interface,
    std::span<const CurveEndpointPair> endpoint_pairs,
    std::span<const BoundaryPolicyDescriptor> policies,
    std::span<const BoundaryPolicyKind> first_generator_capabilities,
    std::span<const BoundaryPolicyKind> second_generator_capabilities)
{
    const auto boundary = partition.boundaries().find(interface.boundary);
    if (boundary == partition.boundaries().end()) {
        return Result<std::vector<BoundaryPolicyResult>>::failure(diagnostic(
            ErrorCode::not_found,
            "Boundary compatibility references a missing interface."));
    }
    const Boundary& shared_boundary = boundary->second;
    const bool matches_regions =
        (shared_boundary.left_region == interface.first_region
            && shared_boundary.right_region == interface.second_region)
        || (shared_boundary.left_region == interface.second_region
            && shared_boundary.right_region == interface.first_region);
    if (!shared_boundary.left_region || !shared_boundary.right_region
        || !matches_regions) {
        return Result<std::vector<BoundaryPolicyResult>>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Boundary compatibility requires the specified adjacent regions "
            "to share the interface."));
    }
    if (endpoint_pairs.empty() || policies.empty()) {
        return Result<std::vector<BoundaryPolicyResult>>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Boundary compatibility requires endpoint pairs and policies."));
    }

    const ParameterPoint interface_start =
        partition.vertices().at(shared_boundary.from);
    const ParameterPoint interface_end =
        partition.vertices().at(shared_boundary.to);
    for (const CurveEndpointPair& pair : endpoint_pairs) {
        if (!lies_on_interface(
                pair.first_position, interface_start, interface_end)
            || !lies_on_interface(
                pair.second_position, interface_start, interface_end)) {
            return Result<std::vector<BoundaryPolicyResult>>::failure(diagnostic(
                ErrorCode::invalid_argument,
                "Curve endpoint positions must lie on the shared interface."));
        }
    }

    std::set<std::string> policy_ids;
    for (const BoundaryPolicyDescriptor& policy : policies) {
        if (policy.policy_id.empty()
            || !policy_ids.insert(policy.policy_id).second) {
            return Result<std::vector<BoundaryPolicyResult>>::failure(diagnostic(
                ErrorCode::invalid_argument,
                "Boundary policy IDs must be non-empty and unique."));
        }
        if (!std::isfinite(policy.tolerance) || policy.tolerance < 0.0
            || !std::isfinite(policy.weight) || policy.weight <= 0.0) {
            return Result<std::vector<BoundaryPolicyResult>>::failure(diagnostic(
                ErrorCode::invalid_argument,
                "Boundary policy tolerance and weight must be finite; "
                "tolerance must be non-negative and weight positive."));
        }
        if (!supports(first_generator_capabilities, policy.kind)
            || !supports(second_generator_capabilities, policy.kind)) {
            return Result<std::vector<BoundaryPolicyResult>>::failure(diagnostic(
                ErrorCode::unsupported_operation,
                "Boundary policy '" + policy.policy_id
                    + "' is not supported by both neighboring generators."));
        }
        if (policy.kind != BoundaryPolicyKind::endpoint_continuity
            && policy.kind != BoundaryPolicyKind::tangent_alignment
            && policy.kind != BoundaryPolicyKind::soft_endpoint_alignment) {
            return Result<std::vector<BoundaryPolicyResult>>::failure(diagnostic(
                ErrorCode::unsupported_operation,
                "Boundary policy '" + policy.policy_id
                    + "' has an unknown policy kind."));
        }
    }

    std::vector<BoundaryPolicyResult> results;
    results.reserve(policies.size());
    for (const BoundaryPolicyDescriptor& policy : policies) {
        double residual = 0.0;
        bool hard = true;
        if (policy.kind == BoundaryPolicyKind::endpoint_continuity) {
            for (const CurveEndpointPair& pair : endpoint_pairs) {
                const double gap = endpoint_gap(pair);
                if (!std::isfinite(gap)) {
                    return Result<std::vector<BoundaryPolicyResult>>::failure(
                        diagnostic(
                            ErrorCode::invalid_argument,
                            "Endpoint continuity received non-finite positions."));
                }
                residual = std::max(residual, gap);
            }
        } else if (policy.kind == BoundaryPolicyKind::tangent_alignment) {
            for (const CurveEndpointPair& pair : endpoint_pairs) {
                const auto angle = tangent_angle(pair);
                if (!angle) {
                    return Result<std::vector<BoundaryPolicyResult>>::failure(
                        angle.error());
                }
                residual = std::max(residual, angle.value());
            }
        } else {
            hard = false;
            double squared_gap_sum = 0.0;
            for (const CurveEndpointPair& pair : endpoint_pairs) {
                const double gap = endpoint_gap(pair);
                if (!std::isfinite(gap)) {
                    return Result<std::vector<BoundaryPolicyResult>>::failure(
                        diagnostic(
                            ErrorCode::invalid_argument,
                            "Soft endpoint alignment received non-finite positions."));
                }
                squared_gap_sum += gap * gap;
                if (!std::isfinite(squared_gap_sum)) {
                    return Result<std::vector<BoundaryPolicyResult>>::failure(
                        diagnostic(
                            ErrorCode::invalid_argument,
                            "Soft endpoint-alignment objective overflowed."));
                }
            }
            residual = policy.weight * squared_gap_sum
                / static_cast<double>(endpoint_pairs.size());
            if (!std::isfinite(residual)) {
                return Result<std::vector<BoundaryPolicyResult>>::failure(
                    diagnostic(
                        ErrorCode::invalid_argument,
                        "Soft endpoint-alignment objective overflowed."));
            }
        }

        const bool satisfied = !hard || residual <= policy.tolerance;
        const BoundaryConstraintState state = hard
            ? (satisfied ? BoundaryConstraintState::satisfied
                         : BoundaryConstraintState::not_satisfied)
            : BoundaryConstraintState::evaluated;
        std::string message;
        if (!hard) {
            message = "Soft endpoint-alignment objective evaluated.";
        } else if (satisfied) {
            message = "Hard boundary constraint is within tolerance.";
        } else {
            message =
                "Hard boundary constraint is not satisfied; no geometry was "
                "modified.";
        }
        results.push_back({
            interface.boundary,
            policy.policy_id,
            policy.kind,
            hard,
            residual,
            0.0,
            policy.tolerance,
            state,
            std::move(message)
        });
    }
    return Result<std::vector<BoundaryPolicyResult>>::success(
        std::move(results));
}

}  // namespace pattern
