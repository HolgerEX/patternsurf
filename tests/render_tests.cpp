#include "pattern/render/svg_export.hpp"

#include <cstdlib>
#include <iostream>
#include <sstream>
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

void test_svg_exports_parameter_curves()
{
    const auto domain = pattern::Domain2::rectangle(-1.0, -2.0, 3.0, 2.0);
    expect(domain.has_value(), "SVG test domain is valid");
    if (!domain) {
        return;
    }

    pattern::CurveSet curves;
    curves.curves.push_back({{{-1.0, -2.0}, {3.0, 2.0}}});
    std::ostringstream output;
    const auto written = pattern::write_curves_svg(
        output, curves, domain.value(), {640, 480, 0.02});
    expect(written.has_value() && written.value() == 1,
        "SVG writer reports the exported curve count");
    const std::string svg = output.str();
    expect(svg.find("width=\"640\" height=\"480\"") != std::string::npos,
        "SVG includes configured pixel dimensions");
    expect(svg.find("viewBox=\"-1 -2 4 4\"") != std::string::npos,
        "SVG viewBox matches the parameter domain");
    expect(svg.find("M -1 2 L 3 -2") != std::string::npos,
        "SVG curve coordinates are vertically mapped into SVG space");
    expect(svg.find("</svg>") != std::string::npos,
        "SVG document is closed");
}

void test_invalid_curve_fails_before_writing()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        expect(false, "invalid-curve test domain is valid");
        return;
    }

    pattern::CurveSet curves;
    curves.curves.push_back({{{0.0, 0.0}, {2.0, 1.0}}});
    std::ostringstream output;
    const auto written =
        pattern::write_curves_svg(output, curves, domain.value());
    expect(!written
            && written.error().code == pattern::ErrorCode::outside_domain,
        "out-of-domain curves return an explicit diagnostic");
    expect(output.str().empty(),
        "invalid geometry is rejected before any output is written");
}

void test_roundoff_at_domain_edge_is_clamped()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        expect(false, "roundoff test domain is valid");
        return;
    }

    pattern::CurveSet curves;
    curves.curves.push_back({{{0.5, 0.5}, {1.0 + 1e-12, 0.5}}});
    std::ostringstream output;
    const auto written =
        pattern::write_curves_svg(output, curves, domain.value());
    expect(written.has_value(),
        "floating-point boundary roundoff is accepted within tolerance");
    expect(output.str().find("L 1 0.5") != std::string::npos,
        "near-boundary points are clamped to the domain edge");
}

}  // namespace

int main()
{
    test_svg_exports_parameter_curves();
    test_invalid_curve_fails_before_writing();
    test_roundoff_at_domain_edge_is_clamped();

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All render tests passed\n";
    return EXIT_SUCCESS;
}
