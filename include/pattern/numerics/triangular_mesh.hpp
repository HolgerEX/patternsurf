#pragma once

#include "pattern/core/result.hpp"
#include "pattern/surface/domain2.hpp"

#include <array>
#include <cstddef>
#include <vector>

namespace pattern {

struct Triangle2D {
    std::array<std::size_t, 3> vertices;
};

struct MeshEdge2D {
    std::size_t first;
    std::size_t second;
    double cotangent_weight;
};

class TriangularMesh2D {
public:
    [[nodiscard]] static Result<TriangularMesh2D> rectangular(
        Domain2 domain,
        std::size_t columns,
        std::size_t rows);

    [[nodiscard]] const Domain2& domain() const noexcept;
    [[nodiscard]] const std::vector<ParameterPoint>& vertices() const noexcept;
    [[nodiscard]] const std::vector<Triangle2D>& triangles() const noexcept;
    [[nodiscard]] const std::vector<MeshEdge2D>& edges() const noexcept;
    [[nodiscard]] const std::vector<double>& lumped_areas() const noexcept;

private:
    TriangularMesh2D(
        Domain2 domain,
        std::vector<ParameterPoint> vertices,
        std::vector<Triangle2D> triangles,
        std::vector<MeshEdge2D> edges,
        std::vector<double> lumped_areas);

    Domain2 domain_;
    std::vector<ParameterPoint> vertices_;
    std::vector<Triangle2D> triangles_;
    std::vector<MeshEdge2D> edges_;
    std::vector<double> lumped_areas_;
};

}  // namespace pattern
