#pragma once

#include "pattern/surface/surface_patch.hpp"

namespace pattern {

class TorusPatch final : public SurfacePatch {
public:
    [[nodiscard]] static Result<TorusPatch> create(
        double major_radius,
        double minor_radius,
        Domain2 domain);

    [[nodiscard]] double major_radius() const noexcept;
    [[nodiscard]] double minor_radius() const noexcept;
    [[nodiscard]] const Domain2& parameter_domain() const noexcept override;
    [[nodiscard]] Result<SurfaceSample> evaluate(
        ParameterPoint point) const override;

private:
    TorusPatch(double major_radius, double minor_radius, Domain2 domain);

    double major_radius_;
    double minor_radius_;
    Domain2 domain_;
};

}  // namespace pattern
