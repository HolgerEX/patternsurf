#pragma once

#include "pattern/surface/surface_patch.hpp"

namespace pattern {

class PolyhedronPatch final : public SurfacePatch {
public:
    [[nodiscard]] static Result<PolyhedronPatch> octahedron(
        double radius,
        Domain2 domain);

    [[nodiscard]] double radius() const noexcept;
    [[nodiscard]] const Domain2& parameter_domain() const noexcept override;
    [[nodiscard]] Result<SurfaceSample> evaluate(
        ParameterPoint point) const override;

private:
    PolyhedronPatch(double radius, Domain2 domain);

    [[nodiscard]] Vector3 position(ParameterPoint point) const noexcept;

    double radius_;
    Domain2 domain_;
};

}  // namespace pattern
