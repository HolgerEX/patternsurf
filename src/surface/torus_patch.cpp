#include "pattern/surface/torus_patch.hpp"

#include <cmath>
#include <utility>

namespace pattern {

TorusPatch::TorusPatch(
    double major_radius,
    double minor_radius,
    Domain2 domain)
    : major_radius_(major_radius),
      minor_radius_(minor_radius),
      domain_(std::move(domain))
{
}

Result<TorusPatch> TorusPatch::create(
    double major_radius,
    double minor_radius,
    Domain2 domain)
{
    if (!std::isfinite(major_radius) || !std::isfinite(minor_radius)
        || minor_radius <= 0.0 || major_radius <= minor_radius) {
        return Result<TorusPatch>::failure({
            ErrorCode::invalid_argument,
            Severity::error,
            "A ring torus requires finite radii with major radius greater "
            "than a positive minor radius."
        });
    }
    return Result<TorusPatch>::success(
        TorusPatch(major_radius, minor_radius, std::move(domain)));
}

double TorusPatch::major_radius() const noexcept
{
    return major_radius_;
}

double TorusPatch::minor_radius() const noexcept
{
    return minor_radius_;
}

const Domain2& TorusPatch::parameter_domain() const noexcept
{
    return domain_;
}

Result<SurfaceSample> TorusPatch::evaluate(ParameterPoint point) const
{
    if (!domain_.contains(point)) {
        return Result<SurfaceSample>::failure({
            ErrorCode::outside_domain,
            Severity::error,
            "Point is outside the torus patch parameter domain."
        });
    }

    constexpr double two_pi = 6.2831853071795864769;
    const double u_fraction = (point.u - domain_.min_u()) / domain_.width();
    const double v_fraction = (point.v - domain_.min_v()) / domain_.height();
    const double theta = two_pi * u_fraction;
    const double phi = two_pi * v_fraction;
    const double cos_theta = std::cos(theta);
    const double sin_theta = std::sin(theta);
    const double cos_phi = std::cos(phi);
    const double sin_phi = std::sin(phi);
    const double ring_radius = major_radius_ + minor_radius_ * cos_phi;
    const double theta_rate = two_pi / domain_.width();
    const double phi_rate = two_pi / domain_.height();

    return Result<SurfaceSample>::success({
        {
            ring_radius * cos_theta,
            ring_radius * sin_theta,
            minor_radius_ * sin_phi
        },
        {
            -ring_radius * sin_theta * theta_rate,
            ring_radius * cos_theta * theta_rate,
            0.0
        },
        {
            -minor_radius_ * sin_phi * cos_theta * phi_rate,
            -minor_radius_ * sin_phi * sin_theta * phi_rate,
            minor_radius_ * cos_phi * phi_rate
        }
    });
}

}  // namespace pattern
