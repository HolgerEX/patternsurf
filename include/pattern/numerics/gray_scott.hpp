#pragma once

#include "pattern/core/result.hpp"
#include "pattern/numerics/triangular_mesh.hpp"

#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

namespace pattern {

struct GrayScottConfig {
    double diffusion_u{0.16};
    double diffusion_v{0.08};
    double feed_rate{0.035};
    double kill_rate{0.06};
    double time_step{0.0001};
    std::size_t max_steps_per_advance{100000};
};

struct GrayScottInitialCondition {
    double background_u{1.0};
    double background_v{};
    double seeded_u{0.5};
    double seeded_v{0.25};
    double seed_radius_fraction{0.05};
};

class GrayScottSimulator {
public:
    [[nodiscard]] static Result<GrayScottSimulator> create(
        TriangularMesh2D mesh,
        GrayScottConfig config,
        GrayScottInitialCondition initial = {});

    [[nodiscard]] Result<std::uint64_t> advance(std::size_t steps);

    [[nodiscard]] const TriangularMesh2D& mesh() const noexcept;
    [[nodiscard]] const std::vector<double>& field_u() const noexcept;
    [[nodiscard]] const std::vector<double>& field_v() const noexcept;
    [[nodiscard]] const GrayScottConfig& config() const noexcept;
    [[nodiscard]] double time() const noexcept;
    [[nodiscard]] std::uint64_t completed_steps() const noexcept;
    [[nodiscard]] double diffusion_stability_limit() const noexcept;

private:
    GrayScottSimulator(
        TriangularMesh2D mesh,
        GrayScottConfig config,
        std::vector<double> field_u,
        std::vector<double> field_v,
        double diffusion_stability_limit);

    [[nodiscard]] Result<std::monostate> advance_one(
        const std::vector<double>& current_u,
        const std::vector<double>& current_v,
        std::vector<double>& next_u,
        std::vector<double>& next_v) const;

    TriangularMesh2D mesh_;
    GrayScottConfig config_;
    std::vector<double> field_u_;
    std::vector<double> field_v_;
    double time_{};
    std::uint64_t completed_steps_{};
    double diffusion_stability_limit_;
};

}  // namespace pattern
