#pragma once

#include "pattern/render/svg_export.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

namespace pattern {

struct SurfaceVisualizerData {
    CurveSet curves;
    std::vector<Polyline> grid_lines;
    std::vector<Polyline> partition_boundaries;
};

struct ReactiveVisualizerAssets {
    std::vector<Polyline> partition_boundaries;
    CurveSet affine_curves;
    SurfaceVisualizerData plane_surface;
    SurfaceVisualizerData cylinder_surface;
    SurfaceVisualizerData sphere_surface;
    SurfaceVisualizerData torus_surface;
    SurfaceVisualizerData polyhedron_surface;
    SurfaceVisualizerData affine_plane_surface;
    SurfaceVisualizerData affine_cylinder_surface;
    SurfaceVisualizerData affine_sphere_surface;
    SurfaceVisualizerData affine_torus_surface;
    SurfaceVisualizerData affine_polyhedron_surface;
    std::size_t gray_scott_columns{};
    std::size_t gray_scott_rows{};
    std::vector<std::vector<double>> gray_scott_frames;
    std::vector<double> gray_scott_feed_values;
    std::vector<double> gray_scott_kill_values;
    std::vector<std::vector<std::vector<double>>> gray_scott_variants;
    std::size_t automata_columns{};
    std::size_t automata_rows{};
    std::vector<std::vector<std::uint8_t>> automata_frames;
    std::string boundary_status;
    bool boundary_endpoint_satisfied{};
    bool boundary_tangent_satisfied{};
};

[[nodiscard]] Result<std::size_t> write_reactive_visualizer_html(
    std::ostream& output,
    const CurveSet& curves,
    const Domain2& domain,
    SvgExportOptions options = {},
    const ReactiveVisualizerAssets& assets = {},
    bool screen_mode = false);

}  // namespace pattern
