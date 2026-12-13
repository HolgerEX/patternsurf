#include "pattern/surface/polyhedron_patch.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace pattern {
namespace {

Vector3 subtract(Vector3 first, Vector3 second)
{
    return {first.x - second.x, first.y - second.y, first.z - second.z};
}

Vector3 divide(Vector3 value, double divisor)
{
    return {value.x / divisor, value.y / divisor, value.z / divisor};
}

}  // namespace

PolyhedronPatch::PolyhedronPatch(double radius, Domain2 domain)
    : radius_(radius),
      domain_(std::move(domain))
{
}

Result<PolyhedronPatch> PolyhedronPatch::octahedron(
    double radius,
    Domain2 domain)
{
    if (!std::isfinite(radius) || radius <= 0.0) {
        return Result<PolyhedronPatch>::failure({
            ErrorCode::invalid_argument,
            Severity::error,
            "Octahedron radius must be finite and positive."
        });
    }
    return Result<PolyhedronPatch>::success(
        PolyhedronPatch(radius, std::move(domain)));
}

double PolyhedronPatch::radius() const noexcept
{
    return radius_;
}

const Domain2& PolyhedronPatch::parameter_domain() const noexcept
{
    return domain_;
}

Vector3 PolyhedronPatch::position(ParameterPoint point) const noexcept
{
    constexpr double two_pi = 6.2831853071795864769;
    constexpr double pi = 3.1415926535897932385;
    const double u_fraction = (point.u - domain_.min_u()) / domain_.width();
    const double v_fraction = (point.v - domain_.min_v()) / domain_.height();
    const double longitude = two_pi * u_fraction;
    const double latitude = pi * (v_fraction - 0.5);
    const Vector3 direction{
        std::cos(latitude) * std::cos(longitude),
        std::cos(latitude) * std::sin(longitude),
        std::sin(latitude)
    };
    const double l1_norm =
        std::abs(direction.x) + std::abs(direction.y) + std::abs(direction.z);
    return divide(direction, l1_norm / radius_);
}

Result<SurfaceSample> PolyhedronPatch::evaluate(ParameterPoint point) const
{
    if (!domain_.contains(point)) {
        return Result<SurfaceSample>::failure({
            ErrorCode::outside_domain,
            Severity::error,
            "Point is outside the polyhedron parameter domain."
        });
    }

    const double step_u = domain_.width() * 1e-6;
    const double step_v = domain_.height() * 1e-6;
    const double left_u = std::max(domain_.min_u(), point.u - step_u);
    const double right_u = std::min(domain_.max_u(), point.u + step_u);
    const double lower_v = std::max(domain_.min_v(), point.v - step_v);
    const double upper_v = std::min(domain_.max_v(), point.v + step_v);
    const Vector3 du = divide(
        subtract(position({right_u, point.v}), position({left_u, point.v})),
        right_u - left_u);
    const Vector3 dv = divide(
        subtract(position({point.u, upper_v}), position({point.u, lower_v})),
        upper_v - lower_v);
    return Result<SurfaceSample>::success({position(point), du, dv});
}

}  // namespace pattern
