#include "pattern/numerics/gray_scott.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

namespace pattern {
namespace {

Diagnostic diagnostic(ErrorCode code, std::string message)
{
    return {code, Severity::error, std::move(message)};
}

bool in_unit_interval(double value)
{
    return std::isfinite(value) && value >= 0.0 && value <= 1.0;
}

double stability_limit(const TriangularMesh2D& mesh, double maximum_diffusion)
{
    if (maximum_diffusion == 0.0) {
        return std::numeric_limits<double>::infinity();
    }
    std::vector<double> row_sums(mesh.vertices().size(), 0.0);
    for (const MeshEdge2D& edge : mesh.edges()) {
        row_sums[edge.first] += edge.cotangent_weight;
        row_sums[edge.second] += edge.cotangent_weight;
    }
    double maximum_rate = 0.0;
    for (std::size_t index = 0; index < row_sums.size(); ++index) {
        maximum_rate = std::max(
            maximum_rate, row_sums[index] / mesh.lumped_areas()[index]);
    }
    if (maximum_rate == 0.0) {
        return std::numeric_limits<double>::infinity();
    }
    return 0.9 / (maximum_diffusion * maximum_rate);
}

}  // namespace

GrayScottSimulator::GrayScottSimulator(
    TriangularMesh2D mesh,
    GrayScottConfig config,
    std::vector<double> field_u,
    std::vector<double> field_v,
    double diffusion_stability_limit)
    : mesh_(std::move(mesh)),
      config_(config),
      field_u_(std::move(field_u)),
      field_v_(std::move(field_v)),
      diffusion_stability_limit_(diffusion_stability_limit)
{
}

Result<GrayScottSimulator> GrayScottSimulator::create(
    TriangularMesh2D mesh,
    GrayScottConfig config,
    GrayScottInitialCondition initial)
{
    if (!std::isfinite(config.diffusion_u) || config.diffusion_u < 0.0
        || !std::isfinite(config.diffusion_v) || config.diffusion_v < 0.0
        || !std::isfinite(config.feed_rate) || config.feed_rate < 0.0
        || !std::isfinite(config.kill_rate) || config.kill_rate < 0.0
        || !std::isfinite(config.time_step) || config.time_step <= 0.0
        || config.max_steps_per_advance == 0) {
        return Result<GrayScottSimulator>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Gray-Scott coefficients and timestep must be finite and "
            "non-negative; the timestep and advance limit must be positive."));
    }
    if (!in_unit_interval(initial.background_u)
        || !in_unit_interval(initial.background_v)
        || !in_unit_interval(initial.seeded_u)
        || !in_unit_interval(initial.seeded_v)
        || !std::isfinite(initial.seed_radius_fraction)
        || initial.seed_radius_fraction < 0.0
        || initial.seed_radius_fraction > 0.5) {
        return Result<GrayScottSimulator>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Gray-Scott initial concentrations must be in [0,1] and the "
            "seed radius fraction must be in [0,0.5]."));
    }

    const double max_diffusion =
        std::max(config.diffusion_u, config.diffusion_v);
    const double limit = stability_limit(mesh, max_diffusion);
    if (config.time_step > limit) {
        return Result<GrayScottSimulator>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Explicit timestep exceeds the mesh-based diffusion stability "
            "limit (" + std::to_string(limit) + ")."));
    }

    std::vector<double> field_u;
    std::vector<double> field_v;
    field_u.reserve(mesh.vertices().size());
    field_v.reserve(mesh.vertices().size());
    const Domain2& domain = mesh.domain();
    const double center_u = domain.min_u() + domain.width() * 0.5;
    const double center_v = domain.min_v() + domain.height() * 0.5;
    for (const ParameterPoint point : mesh.vertices()) {
        const bool seeded =
            initial.seed_radius_fraction > 0.0
            && std::abs((point.u - center_u) / domain.width())
                <= initial.seed_radius_fraction
            && std::abs((point.v - center_v) / domain.height())
                <= initial.seed_radius_fraction;
        field_u.push_back(seeded ? initial.seeded_u : initial.background_u);
        field_v.push_back(seeded ? initial.seeded_v : initial.background_v);
    }

    return Result<GrayScottSimulator>::success(GrayScottSimulator(
        std::move(mesh),
        config,
        std::move(field_u),
        std::move(field_v),
        limit));
}

Result<std::uint64_t> GrayScottSimulator::advance(std::size_t steps)
{
    if (steps > config_.max_steps_per_advance) {
        return Result<std::uint64_t>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Requested Gray-Scott advance exceeds its configured step limit."));
    }
    if (steps == 0) {
        return Result<std::uint64_t>::success(completed_steps_);
    }
    if (steps > std::numeric_limits<std::uint64_t>::max() - completed_steps_) {
        return Result<std::uint64_t>::failure(diagnostic(
            ErrorCode::numerical_failure,
            "Gray-Scott step counter overflowed."));
    }
    const double final_time =
        time_ + config_.time_step * static_cast<double>(steps);
    if (!std::isfinite(final_time)) {
        return Result<std::uint64_t>::failure(diagnostic(
            ErrorCode::numerical_failure,
            "Gray-Scott simulation time overflowed."));
    }

    std::vector<double> current_u = field_u_;
    std::vector<double> current_v = field_v_;
    std::vector<double> next_u(current_u.size());
    std::vector<double> next_v(current_v.size());
    for (std::size_t step = 0; step < steps; ++step) {
        const auto result = advance_one(current_u, current_v, next_u, next_v);
        if (!result) {
            return Result<std::uint64_t>::failure(result.error());
        }
        current_u.swap(next_u);
        current_v.swap(next_v);
    }

    field_u_.swap(current_u);
    field_v_.swap(current_v);
    time_ = final_time;
    completed_steps_ += static_cast<std::uint64_t>(steps);
    return Result<std::uint64_t>::success(completed_steps_);
}

Result<std::monostate> GrayScottSimulator::advance_one(
    const std::vector<double>& current_u,
    const std::vector<double>& current_v,
    std::vector<double>& next_u,
    std::vector<double>& next_v) const
{
    const std::size_t count = current_u.size();
    std::vector<double> laplacian_u(count, 0.0);
    std::vector<double> laplacian_v(count, 0.0);
    for (const MeshEdge2D& edge : mesh_.edges()) {
        const double flux_u = edge.cotangent_weight
            * (current_u[edge.second] - current_u[edge.first]);
        const double flux_v = edge.cotangent_weight
            * (current_v[edge.second] - current_v[edge.first]);
        laplacian_u[edge.first] += flux_u / mesh_.lumped_areas()[edge.first];
        laplacian_u[edge.second] -= flux_u / mesh_.lumped_areas()[edge.second];
        laplacian_v[edge.first] += flux_v / mesh_.lumped_areas()[edge.first];
        laplacian_v[edge.second] -= flux_v / mesh_.lumped_areas()[edge.second];
    }

    for (std::size_t index = 0; index < count; ++index) {
        const double u = current_u[index];
        const double v = current_v[index];
        const double reaction = u * v * v;
        const double derivative_u =
            config_.diffusion_u * laplacian_u[index] - reaction
            + config_.feed_rate * (1.0 - u);
        const double derivative_v =
            config_.diffusion_v * laplacian_v[index] + reaction
            - (config_.feed_rate + config_.kill_rate) * v;
        const double updated_u = u + config_.time_step * derivative_u;
        const double updated_v = v + config_.time_step * derivative_v;
        if (!in_unit_interval(updated_u) || !in_unit_interval(updated_v)) {
            return Result<std::monostate>::failure(diagnostic(
                ErrorCode::numerical_failure,
                "Gray-Scott explicit step produced a non-finite or "
                "out-of-range concentration; state was not committed."));
        }
        next_u[index] = updated_u;
        next_v[index] = updated_v;
    }
    return Result<std::monostate>::success(std::monostate{});
}

const TriangularMesh2D& GrayScottSimulator::mesh() const noexcept
{
    return mesh_;
}

const std::vector<double>& GrayScottSimulator::field_u() const noexcept
{
    return field_u_;
}

const std::vector<double>& GrayScottSimulator::field_v() const noexcept
{
    return field_v_;
}

const GrayScottConfig& GrayScottSimulator::config() const noexcept
{
    return config_;
}

double GrayScottSimulator::time() const noexcept
{
    return time_;
}

std::uint64_t GrayScottSimulator::completed_steps() const noexcept
{
    return completed_steps_;
}

double GrayScottSimulator::diffusion_stability_limit() const noexcept
{
    return diffusion_stability_limit_;
}

}  // namespace pattern
