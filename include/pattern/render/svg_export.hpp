#pragma once

#include "pattern/core/result.hpp"
#include "pattern/generators/vector_field_generator.hpp"
#include "pattern/surface/domain2.hpp"

#include <cstddef>
#include <iosfwd>

namespace pattern {

struct SvgExportOptions {
    unsigned int width_pixels{1024};
    unsigned int height_pixels{1024};
    double stroke_width{0.0015};
};

[[nodiscard]] Result<std::size_t> write_curves_svg(
    std::ostream& output,
    const CurveSet& curves,
    const Domain2& domain,
    SvgExportOptions options = {});

}  // namespace pattern
