#include "pattern/numerics/triangular_mesh.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string>
#include <utility>

namespace pattern {
namespace {

constexpr std::size_t max_mesh_vertices = 250000;

Diagnostic diagnostic(ErrorCode code, std::string message)
{
    return {code, Severity::error, std::move(message)};
}

double cross(
    ParameterPoint origin,
    ParameterPoint first,
    ParameterPoint second)
{
    return (first.u - origin.u) * (second.v - origin.v)
        - (first.v - origin.v) * (second.u - origin.u);
}

void add_cotangent_weight(
    std::map<std::pair<std::size_t, std::size_t>, double>& weights,
    std::size_t first,
    std::size_t second,
    double cotangent)
{
    if (first > second) {
        std::swap(first, second);
    }
    weights[{first, second}] += 0.5 * cotangent;
}

}  // namespace

TriangularMesh2D::TriangularMesh2D(
    Domain2 domain,
    std::vector<ParameterPoint> vertices,
    std::vector<Triangle2D> triangles,
    std::vector<MeshEdge2D> edges,
    std::vector<double> lumped_areas)
    : domain_(std::move(domain)),
      vertices_(std::move(vertices)),
      triangles_(std::move(triangles)),
      edges_(std::move(edges)),
      lumped_areas_(std::move(lumped_areas))
{
}

Result<TriangularMesh2D> TriangularMesh2D::rectangular(
    Domain2 domain,
    std::size_t columns,
    std::size_t rows)
{
    if (columns < 2 || rows < 2) {
        return Result<TriangularMesh2D>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "A rectangular triangular mesh needs at least two rows and columns."));
    }
    if (columns > max_mesh_vertices / rows) {
        return Result<TriangularMesh2D>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Requested triangular mesh exceeds the vertex-count limit."));
    }

    const std::size_t vertex_count = columns * rows;
    const double column_intervals = static_cast<double>(columns - 1);
    const double row_intervals = static_cast<double>(rows - 1);
    const double step_u = domain.width() / column_intervals;
    const double step_v = domain.height() / row_intervals;
    if (!std::isfinite(step_u) || !std::isfinite(step_v)
        || step_u <= 0.0 || step_v <= 0.0) {
        return Result<TriangularMesh2D>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Mesh spacing must be finite and positive."));
    }

    std::vector<ParameterPoint> vertices;
    vertices.reserve(vertex_count);
    for (std::size_t row = 0; row < rows; ++row) {
        const double v = row + 1 == rows
            ? domain.max_v()
            : domain.min_v() + static_cast<double>(row) * step_v;
        for (std::size_t column = 0; column < columns; ++column) {
            const double u = column + 1 == columns
                ? domain.max_u()
                : domain.min_u() + static_cast<double>(column) * step_u;
            vertices.push_back({u, v});
        }
    }

    std::vector<Triangle2D> triangles;
    triangles.reserve((columns - 1) * (rows - 1) * 2);
    std::vector<double> lumped_areas(vertex_count, 0.0);
    std::map<std::pair<std::size_t, std::size_t>, double> edge_weights;
    for (std::size_t row = 0; row + 1 < rows; ++row) {
        for (std::size_t column = 0; column + 1 < columns; ++column) {
            const std::size_t lower_left = row * columns + column;
            const std::size_t lower_right = lower_left + 1;
            const std::size_t upper_left = lower_left + columns;
            const std::size_t upper_right = upper_left + 1;
            const std::array<Triangle2D, 2> cell_triangles{
                Triangle2D{{lower_left, lower_right, upper_right}},
                Triangle2D{{lower_left, upper_right, upper_left}}
            };
            for (const Triangle2D& triangle : cell_triangles) {
                const std::size_t first = triangle.vertices[0];
                const std::size_t second = triangle.vertices[1];
                const std::size_t third = triangle.vertices[2];
                const ParameterPoint a = vertices[first];
                const ParameterPoint b = vertices[second];
                const ParameterPoint c = vertices[third];
                const double twice_area = cross(a, b, c);
                if (!std::isfinite(twice_area) || twice_area <= 0.0) {
                    return Result<TriangularMesh2D>::failure(diagnostic(
                        ErrorCode::invalid_argument,
                        "Mesh generation produced a degenerate triangle."));
                }
                const double area = twice_area * 0.5;
                for (const std::size_t vertex : triangle.vertices) {
                    lumped_areas[vertex] += area / 3.0;
                }

                const double cotangent_a =
                    ((b.u - a.u) * (c.u - a.u)
                        + (b.v - a.v) * (c.v - a.v))
                    / twice_area;
                const double cotangent_b =
                    ((a.u - b.u) * (c.u - b.u)
                        + (a.v - b.v) * (c.v - b.v))
                    / twice_area;
                const double cotangent_c =
                    ((a.u - c.u) * (b.u - c.u)
                        + (a.v - c.v) * (b.v - c.v))
                    / twice_area;
                add_cotangent_weight(
                    edge_weights, second, third, cotangent_a);
                add_cotangent_weight(
                    edge_weights, first, third, cotangent_b);
                add_cotangent_weight(
                    edge_weights, first, second, cotangent_c);
                triangles.push_back(triangle);
            }
        }
    }

    for (const double area : lumped_areas) {
        if (!std::isfinite(area) || area <= 0.0) {
            return Result<TriangularMesh2D>::failure(diagnostic(
                ErrorCode::invalid_argument,
                "Mesh generation produced an invalid lumped vertex area."));
        }
    }

    std::vector<MeshEdge2D> edges;
    edges.reserve(edge_weights.size());
    for (const auto& [indices, weight] : edge_weights) {
        if (!std::isfinite(weight) || weight < 0.0) {
            return Result<TriangularMesh2D>::failure(diagnostic(
                ErrorCode::invalid_argument,
                "Mesh generation produced an invalid cotangent edge weight."));
        }
        edges.push_back({indices.first, indices.second, weight});
    }

    return Result<TriangularMesh2D>::success(TriangularMesh2D(
        std::move(domain),
        std::move(vertices),
        std::move(triangles),
        std::move(edges),
        std::move(lumped_areas)));
}

const Domain2& TriangularMesh2D::domain() const noexcept
{
    return domain_;
}

const std::vector<ParameterPoint>& TriangularMesh2D::vertices() const noexcept
{
    return vertices_;
}

const std::vector<Triangle2D>& TriangularMesh2D::triangles() const noexcept
{
    return triangles_;
}

const std::vector<MeshEdge2D>& TriangularMesh2D::edges() const noexcept
{
    return edges_;
}

const std::vector<double>& TriangularMesh2D::lumped_areas() const noexcept
{
    return lumped_areas_;
}

}  // namespace pattern
