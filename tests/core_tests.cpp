#include "pattern/surface/coordinate_map.hpp"
#include "pattern/surface/cylinder_patch.hpp"
#include "pattern/surface/domain2.hpp"
#include "pattern/surface/plane_patch.hpp"
#include "pattern/surface/polyhedron_patch.hpp"
#include "pattern/surface/sphere_patch.hpp"
#include "pattern/surface/torus_patch.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>

namespace {

int failures = 0;

void expect(bool condition, std::string_view message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

bool close(double lhs, double rhs, double tolerance = 1e-12)
{
    return std::abs(lhs - rhs) <= tolerance;
}

void test_domain_validation()
{
    const auto valid = pattern::Domain2::rectangle(-1.0, 2.0, 3.0, 5.0);
    expect(valid.has_value(), "valid rectangular domain is accepted");
    if (!valid) {
        return;
    }

    expect(valid.value().contains({-1.0, 2.0}), "domain includes its boundary");
    expect(valid.value().contains({1.0, 4.0}), "domain contains interior points");
    expect(!valid.value().contains({3.1, 4.0}), "domain excludes exterior points");
    expect(!valid.value().contains({
        std::numeric_limits<double>::quiet_NaN(), 3.0
    }), "domain excludes non-finite query points");

    const auto zero_extent = pattern::Domain2::rectangle(0.0, 0.0, 0.0, 1.0);
    expect(!zero_extent, "zero-width domain is rejected");

    const auto infinite_bound = pattern::Domain2::rectangle(
        0.0, 0.0, std::numeric_limits<double>::infinity(), 1.0);
    expect(!infinite_bound, "non-finite domain bounds are rejected");

    const auto unrepresentable_area = pattern::Domain2::rectangle(
        0.0, 0.0, 1e200, 1e200);
    expect(!unrepresentable_area, "overflowing domain area is rejected");

    const auto underflowing_area = pattern::Domain2::rectangle(
        0.0, 0.0, 1e-200, 1e-200);
    expect(!underflowing_area, "underflowing domain area is rejected");
}

void test_plane_patch()
{
    auto domain = pattern::Domain2::rectangle(-2.0, -3.0, 2.0, 3.0);
    expect(domain.has_value(), "plane test domain is valid");
    if (!domain) {
        return;
    }

    const pattern::PlanePatch plane(domain.value());
    const auto sample = plane.evaluate({0.25, -0.5});
    expect(sample.has_value(), "plane evaluates points in its domain");
    if (sample) {
        expect(close(sample.value().position.x, 0.25), "plane x position");
        expect(close(sample.value().position.y, -0.5), "plane y position");
        expect(close(sample.value().position.z, 0.0), "plane z position");
        expect(close(sample.value().du.x, 1.0), "plane u tangent");
        expect(close(sample.value().dv.y, 1.0), "plane v tangent");
    }

    expect(!plane.evaluate({3.0, 0.0}), "plane rejects points outside its domain");
}

void test_cylinder_patch()
{
    auto domain = pattern::Domain2::rectangle(0.0, -1.0, 2.0, 1.0);
    expect(domain.has_value(), "cylinder test domain is valid");
    if (!domain) {
        return;
    }

    const auto invalid_radius = pattern::CylinderPatch::create(0.0, domain.value());
    expect(!invalid_radius, "zero cylinder radius is rejected");

    const auto cylinder = pattern::CylinderPatch::create(2.0, domain.value());
    expect(cylinder.has_value(), "positive cylinder radius is accepted");
    if (!cylinder) {
        return;
    }

    const auto sample = cylinder.value().evaluate({0.0, 0.5});
    expect(sample.has_value(), "cylinder evaluates points in its domain");
    if (sample) {
        expect(close(sample.value().position.x, 2.0), "cylinder x position");
        expect(close(sample.value().position.y, 0.0), "cylinder y position");
        expect(close(sample.value().position.z, 0.5), "cylinder z position");
        expect(close(sample.value().du.y, 2.0), "cylinder u tangent");
        expect(close(sample.value().dv.z, 1.0), "cylinder v tangent");
    }

    expect(!cylinder.value().evaluate({3.0, 0.0}),
        "cylinder rejects points outside its domain");
}

void test_sphere_patch()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    expect(domain.has_value(), "sphere test domain is valid");
    if (!domain) return;

    expect(!pattern::SpherePatch::create(0.0, domain.value()),
        "non-positive sphere radius is rejected");
    const auto sphere = pattern::SpherePatch::create(2.0, domain.value());
    expect(sphere.has_value(), "positive sphere radius is accepted");
    if (!sphere) return;

    const auto sample = sphere.value().evaluate({0.0, 0.5});
    expect(sample.has_value(), "sphere evaluates a point in its chart");
    if (sample) {
        expect(close(sample.value().position.x, 2.0), "sphere equator x");
        expect(close(sample.value().position.y, 0.0), "sphere equator y");
        expect(close(sample.value().position.z, 0.0), "sphere equator z");
        expect(std::isfinite(sample.value().du.y),
            "sphere longitude tangent is finite");
        expect(std::isfinite(sample.value().dv.z),
            "sphere latitude tangent is finite");
    }
}

void test_torus_patch()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    expect(domain.has_value(), "torus test domain is valid");
    if (!domain) return;

    expect(!pattern::TorusPatch::create(1.0, 1.0, domain.value()),
        "self-intersecting torus radii are rejected");
    const auto torus = pattern::TorusPatch::create(2.0, 0.5, domain.value());
    expect(torus.has_value(), "ring torus radii are accepted");
    if (!torus) return;

    const auto sample = torus.value().evaluate({0.0, 0.0});
    expect(sample.has_value(), "torus evaluates a point in its chart");
    if (sample) {
        expect(close(sample.value().position.x, 2.5), "torus outer ring x");
        expect(close(sample.value().position.y, 0.0), "torus outer ring y");
        expect(close(sample.value().position.z, 0.0), "torus outer ring z");
        expect(std::isfinite(sample.value().du.y),
            "torus major-circle tangent is finite");
        expect(std::isfinite(sample.value().dv.z),
            "torus tube-circle tangent is finite");
    }
}

void test_polyhedron_patch()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    expect(domain.has_value(), "polyhedron test domain is valid");
    if (!domain) return;

    expect(!pattern::PolyhedronPatch::octahedron(-1.0, domain.value()),
        "non-positive octahedron radius is rejected");
    const auto octahedron =
        pattern::PolyhedronPatch::octahedron(1.5, domain.value());
    expect(octahedron.has_value(), "positive octahedron radius is accepted");
    if (!octahedron) return;

    const auto sample = octahedron.value().evaluate({0.0, 0.5});
    expect(sample.has_value(), "octahedron patch evaluates a point");
    if (sample) {
        expect(close(sample.value().position.x, 1.5),
            "octahedron equator maps to its positive x vertex");
        expect(close(sample.value().position.y, 0.0),
            "octahedron positive x vertex y");
        expect(close(sample.value().position.z, 0.0),
            "octahedron positive x vertex z");
        expect(std::isfinite(sample.value().du.y)
                && std::isfinite(sample.value().dv.z),
            "piecewise polyhedron tangents remain finite");
    }
}

void test_coordinate_maps()
{
    const pattern::IdentityCoordinateMap identity;
    const auto identity_value = identity.evaluate({0.25, -0.5});
    expect(identity_value.has_value(), "identity map evaluates finite coordinates");
    if (identity_value) {
        expect(close(identity_value.value().h, 0.25), "identity h coordinate");
        expect(close(identity_value.value().k, -0.5), "identity k coordinate");
    }

    const auto rotation = pattern::AffineCoordinateMap::create(
        0.0, -1.0, 1.0, 0.0, 2.0, 3.0);
    expect(rotation.has_value(), "invertible affine map is accepted");
    if (rotation) {
        expect(rotation.value().capabilities().globally_invertible,
            "affine map reports its invertibility capability");
        const auto mapped = rotation.value().evaluate({1.0, 2.0});
        expect(mapped.has_value(), "affine map evaluates finite coordinates");
        if (mapped) {
            expect(close(mapped.value().h, 0.0), "affine h coordinate");
            expect(close(mapped.value().k, 4.0), "affine k coordinate");
            const auto inverse = rotation.value().inverse(mapped.value());
            expect(inverse.has_value(), "affine map inverts its output");
            if (inverse) {
                expect(close(inverse.value().u, 1.0), "affine inverse u");
                expect(close(inverse.value().v, 2.0), "affine inverse v");
            }
        }
    }

    const auto singular = pattern::AffineCoordinateMap::create(
        1.0, 2.0, 2.0, 4.0, 0.0, 0.0);
    expect(singular.has_value(), "singular affine map remains evaluable");
    if (singular) {
        expect(!singular.value().capabilities().has_inverse,
            "singular affine map declares that it has no inverse");
        expect(!singular.value().inverse({1.0, 2.0}),
            "singular affine inverse request reports failure");
    }
}

}  // namespace

int main()
{
    test_domain_validation();
    test_plane_patch();
    test_cylinder_patch();
    test_sphere_patch();
    test_torus_patch();
    test_polyhedron_patch();
    test_coordinate_maps();

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All core tests passed\n";
    return EXIT_SUCCESS;
}
