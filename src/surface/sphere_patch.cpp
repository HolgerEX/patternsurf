#include "pattern/surface/sphere_patch.hpp"

#include <cmath>
#include <utility>

namespace pattern {

SpherePatch::SpherePatch(double radius, Domain2 domain)
    : radius_(radius),
      domain_(std::move(domain))
{
}

Result<SpherePatch> SpherePatch::create(double radius, Domain2 domain)
{
    if (!std::isfinite(radius) || radius <= 0.0) {
        return Result<SpherePatch>::failure({
            ErrorCode::invalid_argument,
            Severity::error,
            "Sphere radius must be finite and positive."
        });
    }
    return Result<SpherePatch>::success(
        SpherePatch(radius, std::move(domain)));
}

double SpherePatch::radius() const noexcept
{
    return radius_;
}

const Domain2& SpherePatch::parameter_domain() const noexcept
{
    return domain_;
}

Result<SurfaceSample> SpherePatch::evaluate(ParameterPoint point) const
{
    if (!domain_.contains(point)) {
        return Result<SurfaceSample>::failure({
            ErrorCode::outside_domain,
            Severity::error,
            "Point is outside the sphere patch parameter domain."
        });
    }

    constexpr double two_pi = 6.2831853071795864769;
    constexpr double latitude_span = 3.078760800517997;
    const double u_fraction = (point.u - domain_.min_u()) / domain_.width();
    const double v_fraction = (point.v - domain_.min_v()) / domain_.height();
    const double longitude = two_pi * u_fraction;
    const double latitude = latitude_span * (v_fraction - 0.5);
    const double cos_latitude = std::cos(latitude);
    const double sin_latitude = std::sin(latitude);
    const double cos_longitude = std::cos(longitude);
    const double sin_longitude = std::sin(longitude);
    const double longitude_rate = two_pi / domain_.width();
    const double latitude_rate = latitude_span / domain_.height();

    return Result<SurfaceSample>::success({
        {
            radius_ * cos_latitude * cos_longitude,
            radius_ * cos_latitude * sin_longitude,
            radius_ * sin_latitude
        },
        {
            -radius_ * cos_latitude * sin_longitude * longitude_rate,
            radius_ * cos_latitude * cos_longitude * longitude_rate,
            0.0
        },
        {
            -radius_ * sin_latitude * cos_longitude * latitude_rate,
            -radius_ * sin_latitude * sin_longitude * latitude_rate,
            radius_ * cos_latitude * latitude_rate
        }
    });
}

}  // namespace pattern
