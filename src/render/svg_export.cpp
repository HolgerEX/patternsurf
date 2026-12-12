#include "pattern/render/svg_export.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>

namespace pattern {
namespace {

Diagnostic diagnostic(ErrorCode code, std::string message)
{
    return {code, Severity::error, std::move(message)};
}

}  // namespace

Result<std::size_t> write_curves_svg(
    std::ostream& output,
    const CurveSet& curves,
    const Domain2& domain,
    SvgExportOptions options)
{
    if (options.width_pixels == 0 || options.height_pixels == 0
        || options.width_pixels > 100000 || options.height_pixels > 100000
        || !std::isfinite(options.stroke_width) || options.stroke_width <= 0.0) {
        return Result<std::size_t>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "SVG dimensions and stroke width must be positive and within limits."));
    }
    const double tolerance = 1e-10 * std::max({
        1.0,
        std::abs(domain.min_u()),
        std::abs(domain.max_u()),
        std::abs(domain.min_v()),
        std::abs(domain.max_v()),
        domain.width(),
        domain.height()
    });
    for (const Polyline& curve : curves.curves) {
        if (curve.points.size() < 2) {
            return Result<std::size_t>::failure(diagnostic(
                ErrorCode::invalid_argument,
                "SVG curve output requires at least two points per polyline."));
        }
        for (const ParameterPoint point : curve.points) {
            if (!std::isfinite(point.u) || !std::isfinite(point.v)
                || point.u < domain.min_u() - tolerance
                || point.u > domain.max_u() + tolerance
                || point.v < domain.min_v() - tolerance
                || point.v > domain.max_v() + tolerance) {
                return Result<std::size_t>::failure(diagnostic(
                    ErrorCode::outside_domain,
                    "SVG curve contains a point outside the parameter domain."));
            }
        }
    }

    std::ostringstream document;
    document.imbue(std::locale::classic());
    document << std::setprecision(17)
             << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""
             << options.width_pixels << "\" height=\"" << options.height_pixels
             << "\" viewBox=\"" << domain.min_u() << ' ' << domain.min_v()
             << ' ' << domain.width() << ' ' << domain.height()
             << "\" preserveAspectRatio=\"xMidYMid meet\">\n"
             << "  <g fill=\"none\" stroke=\"#202020\" stroke-width=\""
             << options.stroke_width
             << "\" stroke-linecap=\"round\" stroke-linejoin=\"round\">\n";
    for (const Polyline& curve : curves.curves) {
        document << "    <path d=\"";
        bool first = true;
        for (const ParameterPoint point : curve.points) {
            const double u =
                std::clamp(point.u, domain.min_u(), domain.max_u());
            const double v =
                std::clamp(point.v, domain.min_v(), domain.max_v());
            const double svg_v = domain.min_v() + (domain.max_v() - v);
            document << (first ? "M " : " L ") << u << ' ' << svg_v;
            first = false;
        }
        document << "\"/>\n";
    }
    document << "  </g>\n</svg>\n";

    output << document.str();
    if (!output) {
        return Result<std::size_t>::failure(diagnostic(
            ErrorCode::io_failure,
            "Failed while writing SVG curve output."));
    }
    return Result<std::size_t>::success(curves.curves.size());
}

}  // namespace pattern
