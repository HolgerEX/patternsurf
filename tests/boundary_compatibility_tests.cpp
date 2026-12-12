#include "pattern/boundary/boundary_compatibility.hpp"
#include "pattern/generators/vector_field_generator.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, std::string_view message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

pattern::Partition make_partition()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        std::cerr << "Test setup failed: " << domain.error().message << '\n';
        std::exit(EXIT_FAILURE);
    }
    pattern::Partition partition = pattern::Partition::create(domain.value());
    const auto split = partition.split_region(
        pattern::RegionId{1}, pattern::VertexId{1}, pattern::VertexId{3});
    if (!split) {
        std::cerr << "Test setup failed: " << split.error().message << '\n';
        std::exit(EXIT_FAILURE);
    }
    return partition;
}

pattern::BoundaryId shared_boundary(const pattern::Partition& partition)
{
    for (const auto& [id, boundary] : partition.boundaries()) {
        if (boundary.left_region && boundary.right_region) {
            return id;
        }
    }
    std::cerr << "Test setup failed: shared boundary not found\n";
    std::exit(EXIT_FAILURE);
}

void test_supported_constraints_and_soft_objective()
{
    using namespace pattern;
    const Partition partition = make_partition();
    const BoundaryId boundary = shared_boundary(partition);
    const std::array pairs{
        CurveEndpointPair{
            {0.5, 0.5}, {0.5, 0.5}, {1.0, 0.0}, {1.0, 0.0}
        },
        CurveEndpointPair{
            {0.6, 0.6}, {0.61, 0.61}, {1.0, 0.0}, {1.0, 0.0}
        }
    };
    const std::array policies{
        BoundaryPolicyDescriptor{
            "curves.endpoints", BoundaryPolicyKind::endpoint_continuity, 0.02
        },
        BoundaryPolicyDescriptor{
            "curves.tangents", BoundaryPolicyKind::tangent_alignment, 1e-9
        },
        BoundaryPolicyDescriptor{
            "curves.soft_alignment",
            BoundaryPolicyKind::soft_endpoint_alignment,
            0.0,
            2.0
        }
    };
    constexpr auto capabilities =
        VectorFieldCurveGenerator::descriptor().supported_boundary_policies;
    const auto result = evaluate_boundary_compatibility(
        partition,
        {boundary, RegionId{1}, RegionId{2}},
        pairs,
        policies,
        capabilities,
        capabilities);

    expect(result.has_value(), "supported neighboring generators are evaluated");
    if (!result) {
        return;
    }
    expect(result.value().size() == 3, "one diagnostic is returned per policy");
    if (result.value().size() != 3) {
        return;
    }
    expect(result.value()[0].state == BoundaryConstraintState::satisfied,
        "matching curve endpoints satisfy hard endpoint continuity");
    expect(result.value()[1].state == BoundaryConstraintState::satisfied,
        "matching directions satisfy hard tangent alignment");
    expect(result.value()[2].state == BoundaryConstraintState::evaluated
            && !result.value()[2].hard
            && std::abs(result.value()[2].measured_residual - 0.0002) < 1e-12,
        "soft endpoint alignment reports its inspectable objective value");
    expect(result.value()[0].boundary == boundary
            && result.value()[0].policy_id == "curves.endpoints"
            && result.value()[0].target == 0.0,
        "diagnostics identify the interface, policy, and target");
}

void test_hard_failure_is_reported_without_repair()
{
    using namespace pattern;
    const Partition partition = make_partition();
    const BoundaryId boundary = shared_boundary(partition);
    const std::array pairs{
        CurveEndpointPair{
            {0.5, 0.5}, {0.51, 0.51}, {1.0, 0.0}, {-1.0, 0.0}
        }
    };
    const std::array policies{
        BoundaryPolicyDescriptor{
            "curves.endpoints", BoundaryPolicyKind::endpoint_continuity, 1e-6
        },
        BoundaryPolicyDescriptor{
            "curves.tangents", BoundaryPolicyKind::tangent_alignment, 0.1
        }
    };
    constexpr auto capabilities =
        VectorFieldCurveGenerator::descriptor().supported_boundary_policies;
    const auto result = evaluate_boundary_compatibility(
        partition,
        {boundary, RegionId{1}, RegionId{2}},
        pairs,
        policies,
        capabilities,
        capabilities);

    expect(result.has_value(), "infeasible hard constraints produce diagnostics");
    if (!result) {
        return;
    }
    expect(result.value()[0].state == BoundaryConstraintState::not_satisfied
            && result.value()[0].measured_residual > result.value()[0].tolerance,
        "endpoint gap beyond tolerance is explicitly reported as unsatisfied");
    expect(result.value()[1].state == BoundaryConstraintState::not_satisfied,
        "opposed tangents are reported as a hard mismatch");
    expect(result.value()[0].message.find("no geometry was modified")
            != std::string::npos,
        "hard failures do not silently repair or mutate curves");
}

void test_unsupported_policy_and_invalid_interface()
{
    using namespace pattern;
    const Partition partition = make_partition();
    const BoundaryId boundary = shared_boundary(partition);
    const std::array pairs{
        CurveEndpointPair{
            {0.5, 0.5}, {0.5, 0.5}, {1.0, 0.0}, {1.0, 0.0}
        }
    };
    const std::array policy{
        BoundaryPolicyDescriptor{
            "fields.flux", BoundaryPolicyKind::endpoint_continuity, 1e-6
        }
    };
    constexpr std::array<BoundaryPolicyKind, 0> no_capabilities{};
    const auto unsupported = evaluate_boundary_compatibility(
        partition,
        {boundary, RegionId{1}, RegionId{2}},
        pairs,
        policy,
        no_capabilities,
        no_capabilities);
    expect(!unsupported
            && unsupported.error().code == ErrorCode::unsupported_operation,
        "policies unsupported by either neighbor are rejected");

    constexpr auto capabilities =
        VectorFieldCurveGenerator::descriptor().supported_boundary_policies;
    const auto wrong_regions = evaluate_boundary_compatibility(
        partition,
        {boundary, RegionId{1}, RegionId{99}},
        pairs,
        policy,
        capabilities,
        capabilities);
    expect(!wrong_regions
            && wrong_regions.error().code == ErrorCode::invalid_argument,
        "non-adjacent regions cannot claim an interface");
}

}  // namespace

int main()
{
    test_supported_constraints_and_soft_objective();
    test_hard_failure_is_reported_without_repair();
    test_unsupported_policy_and_invalid_interface();

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All boundary compatibility tests passed\n";
    return EXIT_SUCCESS;
}
