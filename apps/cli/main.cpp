#include "pattern/automata/life_like.hpp"
#include "pattern/boundary/boundary_compatibility.hpp"
#include "pattern/generators/vector_field_generator.hpp"
#include "pattern/numerics/gray_scott.hpp"
#include "pattern/numerics/triangular_mesh.hpp"
#include "pattern/partition/partition.hpp"
#include "pattern/render/reactive_visualizer.hpp"
#include "pattern/render/svg_export.hpp"
#include "pattern/surface/cylinder_patch.hpp"
#include "pattern/surface/domain2.hpp"
#include "pattern/surface/plane_patch.hpp"
#include "pattern/surface/polyhedron_patch.hpp"
#include "pattern/surface/sphere_patch.hpp"
#include "pattern/surface/surface_patch.hpp"
#include "pattern/surface/torus_patch.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef PATTERNSURF_VERSION
#define PATTERNSURF_VERSION "unknown"
#endif

namespace {

struct PrototypeScene {
    pattern::CurveSet curves;
    pattern::ReactiveVisualizerAssets assets;
};

void print_usage(std::ostream& output)
{
    output << "Usage:\n"
           << "  pattern_cli --version\n"
           << "  pattern_cli --help\n"
           << "  pattern_cli --export-svg <output.svg>\n"
           << "  pattern_cli --visualizer <output.html>\n";
}

pattern::Result<pattern::CurveSet> generate_default_curves(
    const pattern::Domain2& domain,
    pattern::VectorFieldConfig config)
{
    const pattern::Partition partition = pattern::Partition::create(domain);
    const auto generator =
        pattern::VectorFieldCurveGenerator::create(config);
    if (!generator) {
        return pattern::Result<pattern::CurveSet>::failure(generator.error());
    }
    return generator.value().generate(partition, pattern::RegionId{1});
}

pattern::Result<pattern::SurfaceVisualizerData> project_surface(
    const pattern::SurfacePatch& surface,
    const pattern::CurveSet& curves,
    const std::vector<pattern::Polyline>& boundaries)
{
    using namespace pattern;
    SurfaceVisualizerData result;
    std::vector<Polyline> grid_lines;
    constexpr std::size_t grid_intervals = 12;
    for (std::size_t index = 0; index <= grid_intervals; ++index) {
        const double fraction =
            static_cast<double>(index) / static_cast<double>(grid_intervals);
        grid_lines.push_back({
            {
                {fraction, 0.0},
                {fraction, 1.0}
            }
        });
        grid_lines.push_back({
            {
                {0.0, fraction},
                {1.0, fraction}
            }
        });
    }

    std::vector<Polyline> projected_inputs = grid_lines;
    projected_inputs.insert(
        projected_inputs.end(), curves.curves.begin(), curves.curves.end());
    projected_inputs.insert(
        projected_inputs.end(), boundaries.begin(), boundaries.end());
    double min_x = std::numeric_limits<double>::infinity();
    double min_y = std::numeric_limits<double>::infinity();
    double max_x = -std::numeric_limits<double>::infinity();
    double max_y = -std::numeric_limits<double>::infinity();
    std::vector<std::vector<ParameterPoint>> projected_points;
    projected_points.reserve(projected_inputs.size());

    for (const Polyline& polyline : projected_inputs) {
        std::vector<ParameterPoint> projected;
        projected.reserve(polyline.points.size());
        for (const ParameterPoint point : polyline.points) {
            if (!std::isfinite(point.u) || !std::isfinite(point.v)
                || point.u < -1e-9 || point.u > 1.0 + 1e-9
                || point.v < -1e-9 || point.v > 1.0 + 1e-9) {
                return Result<SurfaceVisualizerData>::failure({
                    ErrorCode::outside_domain,
                    Severity::error,
                    "Generated geometry falls outside the normalized surface domain."
                });
            }
            const ParameterPoint surface_point{
                surface.parameter_domain().min_u()
                    + std::clamp(point.u, 0.0, 1.0)
                        * surface.parameter_domain().width(),
                surface.parameter_domain().min_v()
                    + std::clamp(point.v, 0.0, 1.0)
                        * surface.parameter_domain().height()
            };
            const auto sample = surface.evaluate(surface_point);
            if (!sample) {
                return Result<SurfaceVisualizerData>::failure(sample.error());
            }
            const double projected_x =
                sample.value().position.x - 0.38 * sample.value().position.y;
            const double projected_y =
                sample.value().position.z
                + 0.22 * sample.value().position.x
                + 0.32 * sample.value().position.y;
            if (!std::isfinite(projected_x) || !std::isfinite(projected_y)) {
                return Result<SurfaceVisualizerData>::failure({
                    ErrorCode::numerical_failure,
                    Severity::error,
                    "Surface projection produced non-finite preview coordinates."
                });
            }
            min_x = std::min(min_x, projected_x);
            min_y = std::min(min_y, projected_y);
            max_x = std::max(max_x, projected_x);
            max_y = std::max(max_y, projected_y);
            projected.push_back({projected_x, projected_y});
        }
        projected_points.push_back(std::move(projected));
    }

    const double extent_x = max_x - min_x;
    const double extent_y = max_y - min_y;
    const double scale = std::max(extent_x, extent_y);
    if (!std::isfinite(scale) || scale <= 0.0) {
        return Result<SurfaceVisualizerData>::failure({
            ErrorCode::numerical_failure,
            Severity::error,
            "Surface projection has a degenerate extent."
        });
    }
    const double offset_x = 0.5 * (1.0 - extent_x / scale);
    const double offset_y = 0.5 * (1.0 - extent_y / scale);
    for (std::size_t index = 0; index < projected_inputs.size(); ++index) {
        Polyline transformed;
        transformed.points.reserve(projected_points[index].size());
        for (const ParameterPoint point : projected_points[index]) {
            transformed.points.push_back({
                offset_x + (point.u - min_x) / scale,
                offset_y + (point.v - min_y) / scale
            });
        }
        if (index < grid_lines.size()) {
            result.grid_lines.push_back(std::move(transformed));
        } else if (index < grid_lines.size() + curves.curves.size()) {
            result.curves.curves.push_back(std::move(transformed));
        } else {
            result.partition_boundaries.push_back(std::move(transformed));
        }
    }
    return Result<SurfaceVisualizerData>::success(std::move(result));
}

pattern::Result<PrototypeScene> build_prototype_scene(
    const pattern::Domain2& domain)
{
    using namespace pattern;
    PrototypeScene scene;
    Partition partition = Partition::create(domain);
    const auto split = partition.split_region(
        RegionId{1}, VertexId{1}, VertexId{3});
    if (!split) {
        return Result<PrototypeScene>::failure(split.error());
    }

    for (const auto& [id, boundary] : partition.boundaries()) {
        static_cast<void>(id);
        const auto first = partition.vertices().find(boundary.from);
        const auto second = partition.vertices().find(boundary.to);
        if (first == partition.vertices().end()
            || second == partition.vertices().end()) {
            return Result<PrototypeScene>::failure({
                ErrorCode::invalid_topology,
                Severity::error,
                "Partition boundary references a missing vertex."
            });
        }
        scene.assets.partition_boundaries.push_back({
            {first->second, second->second}
        });
    }

    VectorFieldConfig vector_config;
    vector_config.seed_spacing = 0.075;
    vector_config.step_size = 0.02;
    vector_config.maximum_length = 1.5;
    vector_config.warp_amplitude = 1.1;
    vector_config.warp_frequency = 6.283185307179586;
    const auto generate_curves = [&partition, &vector_config](
                                     std::shared_ptr<const CoordinateMap2D> map)
        -> Result<CurveSet> {
        const auto generator =
            VectorFieldCurveGenerator::create(vector_config, std::move(map));
        if (!generator) {
            return Result<CurveSet>::failure(generator.error());
        }
        CurveSet result;
        for (const auto& [region_id, region] : partition.regions()) {
            if (region.background) {
                continue;
            }
            const auto region_curves =
                generator.value().generate(partition, region_id);
            if (!region_curves) {
                return Result<CurveSet>::failure(region_curves.error());
            }
            result.curves.insert(
                result.curves.end(),
                region_curves.value().curves.begin(),
                region_curves.value().curves.end());
        }
        return Result<CurveSet>::success(std::move(result));
    };
    const auto identity_curves = generate_curves({});
    if (!identity_curves) {
        return Result<PrototypeScene>::failure(identity_curves.error());
    }
    scene.curves = identity_curves.value();

    const auto affine_map = AffineCoordinateMap::create(
        1.0, 0.25, 0.1, 1.0, 0.0, 0.0);
    if (!affine_map) {
        return Result<PrototypeScene>::failure(affine_map.error());
    }
    const auto affine_curves = generate_curves(
        std::make_shared<AffineCoordinateMap>(affine_map.value()));
    if (!affine_curves) {
        return Result<PrototypeScene>::failure(affine_curves.error());
    }
    scene.assets.affine_curves = affine_curves.value();

    constexpr std::size_t field_columns = 20;
    constexpr std::size_t field_rows = 20;
    const auto mesh =
        TriangularMesh2D::rectangular(domain, field_columns, field_rows);
    if (!mesh) {
        return Result<PrototypeScene>::failure(mesh.error());
    }
    GrayScottInitialCondition initial;
    initial.seed_radius_fraction = 0.13;
    scene.assets.gray_scott_columns = field_columns;
    scene.assets.gray_scott_rows = field_rows;
    scene.assets.gray_scott_feed_values = {0.033, 0.035, 0.037};
    scene.assets.gray_scott_kill_values = {0.058, 0.06, 0.062};
    constexpr std::size_t gray_scott_steps_per_frame = 800;
    constexpr std::size_t gray_scott_frame_count = 6;
    for (const double feed_rate : scene.assets.gray_scott_feed_values) {
        for (const double kill_rate : scene.assets.gray_scott_kill_values) {
            GrayScottConfig config;
            config.feed_rate = feed_rate;
            config.kill_rate = kill_rate;
            const auto simulator =
                GrayScottSimulator::create(mesh.value(), config, initial);
            if (!simulator) {
                return Result<PrototypeScene>::failure(simulator.error());
            }
            GrayScottSimulator gray_scott = simulator.value();
            std::vector<std::vector<double>> frames;
            frames.reserve(gray_scott_frame_count);
            for (std::size_t frame = 0; frame < gray_scott_frame_count; ++frame) {
                frames.push_back(gray_scott.field_v());
                if (frame + 1 < gray_scott_frame_count) {
                    const auto advanced =
                        gray_scott.advance(gray_scott_steps_per_frame);
                    if (!advanced) {
                        return Result<PrototypeScene>::failure(advanced.error());
                    }
                }
            }
            if (feed_rate == 0.035 && kill_rate == 0.06) {
                scene.assets.gray_scott_frames = frames;
            }
            scene.assets.gray_scott_variants.push_back(std::move(frames));
        }
    }

    constexpr std::size_t automata_columns = 32;
    constexpr std::size_t automata_rows = 32;
    std::vector<std::uint8_t> initial_cells(
        automata_columns * automata_rows, 0);
    const auto set_cell = [&](std::size_t x, std::size_t y) {
        initial_cells[y * automata_columns + x] = 1;
    };
    set_cell(15, 15);
    set_cell(16, 15);
    set_cell(17, 15);
    set_cell(17, 14);
    set_cell(16, 13);
    set_cell(8, 8);
    set_cell(9, 8);
    set_cell(10, 8);
    LifeLikeConfig automata_config;
    automata_config.boundary_mode = AutomatonBoundaryMode::closed;
    const auto automaton = LifeLikeAutomaton::create(
        automata_columns,
        automata_rows,
        std::move(initial_cells),
        automata_config);
    if (!automaton) {
        return Result<PrototypeScene>::failure(automaton.error());
    }
    LifeLikeAutomaton life_like = automaton.value();
    scene.assets.automata_columns = automata_columns;
    scene.assets.automata_rows = automata_rows;
    constexpr std::size_t automata_frame_count = 18;
    for (std::size_t generation = 0;
         generation < automata_frame_count;
         ++generation) {
        scene.assets.automata_frames.push_back(life_like.cells());
        if (generation + 1 < automata_frame_count) {
            const auto advanced = life_like.advance(1);
            if (!advanced) {
                return Result<PrototypeScene>::failure(advanced.error());
            }
        }
    }

    const Boundary* shared_boundary = nullptr;
    for (const auto& [id, boundary] : partition.boundaries()) {
        static_cast<void>(id);
        if (boundary.left_region && boundary.right_region) {
            shared_boundary = &boundary;
            break;
        }
    }
    if (shared_boundary == nullptr) {
        return Result<PrototypeScene>::failure({
            ErrorCode::invalid_topology,
            Severity::error,
            "The prototype partition has no shared interface."
        });
    }
    const ParameterPoint first =
        partition.vertices().at(shared_boundary->from);
    const ParameterPoint second =
        partition.vertices().at(shared_boundary->to);
    const CurveEndpointPair endpoint_pair{
        {0.5 * (first.u + second.u), 0.5 * (first.v + second.v)},
        {0.5 * (first.u + second.u), 0.5 * (first.v + second.v)},
        {1.0, 0.0},
        {1.0, 0.0}
    };
    const std::array policies{
        BoundaryPolicyDescriptor{
            "visualizer.endpoint-continuity",
            BoundaryPolicyKind::endpoint_continuity,
            1e-6
        },
        BoundaryPolicyDescriptor{
            "visualizer.tangent-alignment",
            BoundaryPolicyKind::tangent_alignment,
            1e-6
        }
    };
    constexpr auto capabilities =
        VectorFieldCurveGenerator::descriptor().supported_boundary_policies;
    const auto boundary_results = evaluate_boundary_compatibility(
        partition,
        {
            shared_boundary->id,
            *shared_boundary->left_region,
            *shared_boundary->right_region
        },
        std::span<const CurveEndpointPair>(&endpoint_pair, 1),
        policies,
        capabilities,
        capabilities);
    if (!boundary_results) {
        return Result<PrototypeScene>::failure(boundary_results.error());
    }
    for (const BoundaryPolicyResult& result : boundary_results.value()) {
        const bool satisfied =
            result.state == BoundaryConstraintState::satisfied;
        if (result.kind == BoundaryPolicyKind::endpoint_continuity) {
            scene.assets.boundary_endpoint_satisfied = satisfied;
        } else if (result.kind == BoundaryPolicyKind::tangent_alignment) {
            scene.assets.boundary_tangent_satisfied = satisfied;
        }
    }
    scene.assets.boundary_status =
        "Explicit sample pair; no trace auto-matching";

    PlanePatch plane(domain);
    const auto plane_visual =
        project_surface(plane, scene.curves, scene.assets.partition_boundaries);
    if (!plane_visual) {
        return Result<PrototypeScene>::failure(plane_visual.error());
    }
    scene.assets.plane_surface = plane_visual.value();
    const auto affine_plane_visual = project_surface(
        plane, scene.assets.affine_curves, scene.assets.partition_boundaries);
    if (!affine_plane_visual) {
        return Result<PrototypeScene>::failure(affine_plane_visual.error());
    }
    scene.assets.affine_plane_surface = affine_plane_visual.value();

    const auto cylinder_domain =
        Domain2::rectangle(0.0, 0.0, 6.283185307179586, 1.0);
    if (!cylinder_domain) {
        return Result<PrototypeScene>::failure(cylinder_domain.error());
    }
    const auto cylinder = CylinderPatch::create(0.35, cylinder_domain.value());
    if (!cylinder) {
        return Result<PrototypeScene>::failure(cylinder.error());
    }
    const auto cylinder_visual = project_surface(
        cylinder.value(), scene.curves, scene.assets.partition_boundaries);
    if (!cylinder_visual) {
        return Result<PrototypeScene>::failure(cylinder_visual.error());
    }
    scene.assets.cylinder_surface = cylinder_visual.value();
    const auto affine_cylinder_visual = project_surface(
        cylinder.value(),
        scene.assets.affine_curves,
        scene.assets.partition_boundaries);
    if (!affine_cylinder_visual) {
        return Result<PrototypeScene>::failure(affine_cylinder_visual.error());
    }
    scene.assets.affine_cylinder_surface = affine_cylinder_visual.value();

    const auto sphere = SpherePatch::create(0.45, domain);
    if (!sphere) {
        return Result<PrototypeScene>::failure(sphere.error());
    }
    const auto sphere_visual =
        project_surface(sphere.value(), scene.curves, scene.assets.partition_boundaries);
    if (!sphere_visual) {
        return Result<PrototypeScene>::failure(sphere_visual.error());
    }
    scene.assets.sphere_surface = sphere_visual.value();
    const auto affine_sphere_visual = project_surface(
        sphere.value(), scene.assets.affine_curves, scene.assets.partition_boundaries);
    if (!affine_sphere_visual) {
        return Result<PrototypeScene>::failure(affine_sphere_visual.error());
    }
    scene.assets.affine_sphere_surface = affine_sphere_visual.value();

    const auto torus = TorusPatch::create(0.55, 0.2, domain);
    if (!torus) {
        return Result<PrototypeScene>::failure(torus.error());
    }
    const auto torus_visual =
        project_surface(torus.value(), scene.curves, scene.assets.partition_boundaries);
    if (!torus_visual) {
        return Result<PrototypeScene>::failure(torus_visual.error());
    }
    scene.assets.torus_surface = torus_visual.value();
    const auto affine_torus_visual = project_surface(
        torus.value(), scene.assets.affine_curves, scene.assets.partition_boundaries);
    if (!affine_torus_visual) {
        return Result<PrototypeScene>::failure(affine_torus_visual.error());
    }
    scene.assets.affine_torus_surface = affine_torus_visual.value();

    const auto polyhedron = PolyhedronPatch::octahedron(0.55, domain);
    if (!polyhedron) {
        return Result<PrototypeScene>::failure(polyhedron.error());
    }
    const auto polyhedron_visual = project_surface(
        polyhedron.value(), scene.curves, scene.assets.partition_boundaries);
    if (!polyhedron_visual) {
        return Result<PrototypeScene>::failure(polyhedron_visual.error());
    }
    scene.assets.polyhedron_surface = polyhedron_visual.value();
    const auto affine_polyhedron_visual = project_surface(
        polyhedron.value(),
        scene.assets.affine_curves,
        scene.assets.partition_boundaries);
    if (!affine_polyhedron_visual) {
        return Result<PrototypeScene>::failure(affine_polyhedron_visual.error());
    }
    scene.assets.affine_polyhedron_surface = affine_polyhedron_visual.value();
    return Result<PrototypeScene>::success(std::move(scene));
}

int export_default_svg(const std::string& path)
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        std::cerr << "Failed to create export domain: "
                  << domain.error().message << '\n';
        return 1;
    }

    const auto curves = generate_default_curves(domain.value(), {});
    if (!curves) {
        std::cerr << "Failed to generate curves: "
                  << curves.error().message << '\n';
        return 1;
    }

    std::ofstream output(path, std::ios::binary);
    if (!output) {
        std::cerr << "Cannot open SVG output path: " << path << '\n';
        return 1;
    }
    const auto written =
        pattern::write_curves_svg(output, curves.value(), domain.value());
    if (!written) {
        std::cerr << "Failed to write SVG: " << written.error().message << '\n';
        return 1;
    }
    output.close();
    if (!output) {
        std::cerr << "Failed to finish SVG output: " << path << '\n';
        return 1;
    }
    std::cout << "Wrote " << written.value() << " curves to " << path << '\n';
    return 0;
}

int create_reactive_visualizer(const std::string& path)
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        std::cerr << "Failed to create visualizer domain: "
                  << domain.error().message << '\n';
        return 1;
    }

    const auto scene = build_prototype_scene(domain.value());
    if (!scene) {
        std::cerr << "Failed to build visualizer scene: "
                  << scene.error().message << '\n';
        return 1;
    }

    const std::filesystem::path control_path(path);
    std::filesystem::path screen_path(control_path);
    if (control_path.has_extension()) {
        screen_path.replace_filename(
            control_path.stem().string() + "-screen"
            + control_path.extension().string());
    } else {
        screen_path += "-screen.html";
    }

    std::ofstream output(control_path, std::ios::binary);
    if (!output) {
        std::cerr << "Cannot open visualizer output path: " << path << '\n';
        return 1;
    }
    const auto written = pattern::write_reactive_visualizer_html(
        output,
        scene.value().curves,
        domain.value(),
        {900, 900, 0.0015},
        scene.value().assets);
    if (!written) {
        std::cerr << "Failed to create visualizer: "
                  << written.error().message << '\n';
        return 1;
    }
    output.close();
    if (!output) {
        std::cerr << "Failed to finish visualizer output: " << path << '\n';
        return 1;
    }

    std::ofstream screen_output(screen_path, std::ios::binary);
    if (!screen_output) {
        std::cerr << "Cannot open screen output path: "
                  << screen_path.string() << '\n';
        return 1;
    }
    const auto screen_written = pattern::write_reactive_visualizer_html(
        screen_output,
        scene.value().curves,
        domain.value(),
        {900, 900, 0.0015},
        scene.value().assets,
        true);
    if (!screen_written) {
        std::cerr << "Failed to create screen output: "
                  << screen_written.error().message << '\n';
        return 1;
    }
    screen_output.close();
    if (!screen_output) {
        std::cerr << "Failed to finish screen output: "
                  << screen_path.string() << '\n';
        return 1;
    }

    std::cout << "Created " << written.value()
              << " identity-map curves with plane, cylinder, sphere, torus, "
                 "and octahedron projections, "
                 "affine-map curves, partition boundaries, Gray-Scott "
                 "snapshots, and Life-like generations in "
              << path << " and full-screen output in "
              << screen_path.string()
              << ". Open the control page, choose an audio file, then open "
                 "the screen from its toolbar.\n";
    return 0;
}

}  // namespace

int main(int argc, char* argv[])
{
    if (argc == 2 && std::string_view(argv[1]) == "--version") {
        std::cout << "PatternSurface " << PATTERNSURF_VERSION << '\n';
        return 0;
    }

    if (argc == 3 && std::string_view(argv[1]) == "--export-svg") {
        return export_default_svg(argv[2]);
    }

    if (argc == 3 && std::string_view(argv[1]) == "--visualizer") {
        return create_reactive_visualizer(argv[2]);
    }

    if (argc == 1 || (argc == 2 && std::string_view(argv[1]) == "--help")) {
        print_usage(std::cout);
        return 0;
    }

    print_usage(std::cerr);
    return 2;
}
