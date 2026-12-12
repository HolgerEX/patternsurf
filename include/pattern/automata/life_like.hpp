#pragma once

#include "pattern/core/result.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace pattern {

enum class AutomatonBoundaryMode {
    closed,
    periodic
};

struct LifeLikeConfig {
    std::uint16_t birth_counts{1U << 3U};
    std::uint16_t survival_counts{(1U << 2U) | (1U << 3U)};
    AutomatonBoundaryMode boundary_mode{AutomatonBoundaryMode::closed};
    std::size_t max_generations_per_advance{100000};
};

class LifeLikeAutomaton {
public:
    [[nodiscard]] static Result<LifeLikeAutomaton> create(
        std::size_t columns,
        std::size_t rows,
        std::vector<std::uint8_t> initial_cells,
        LifeLikeConfig config = {});

    [[nodiscard]] Result<std::uint64_t> advance(std::size_t generations);

    [[nodiscard]] std::size_t columns() const noexcept;
    [[nodiscard]] std::size_t rows() const noexcept;
    [[nodiscard]] const std::vector<std::uint8_t>& cells() const noexcept;
    [[nodiscard]] const LifeLikeConfig& config() const noexcept;
    [[nodiscard]] std::uint64_t completed_generations() const noexcept;

private:
    LifeLikeAutomaton(
        std::size_t columns,
        std::size_t rows,
        std::vector<std::uint8_t> cells,
        LifeLikeConfig config);

    [[nodiscard]] std::uint8_t next_cell(
        const std::vector<std::uint8_t>& cells,
        std::size_t x,
        std::size_t y) const noexcept;

    std::size_t columns_;
    std::size_t rows_;
    std::vector<std::uint8_t> cells_;
    LifeLikeConfig config_;
    std::uint64_t completed_generations_{};
};

}  // namespace pattern
