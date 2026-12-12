#include "pattern/automata/life_like.hpp"

#include <array>
#include <limits>
#include <string>
#include <utility>

namespace pattern {
namespace {

constexpr std::size_t max_cell_count = 1000000;
constexpr std::uint16_t valid_rule_mask = 0x01ff;

Diagnostic diagnostic(ErrorCode code, std::string message)
{
    return {code, Severity::error, std::move(message)};
}

bool valid_boundary_mode(AutomatonBoundaryMode mode)
{
    return mode == AutomatonBoundaryMode::closed
        || mode == AutomatonBoundaryMode::periodic;
}

}  // namespace

LifeLikeAutomaton::LifeLikeAutomaton(
    std::size_t columns,
    std::size_t rows,
    std::vector<std::uint8_t> cells,
    LifeLikeConfig config)
    : columns_(columns),
      rows_(rows),
      cells_(std::move(cells)),
      config_(config)
{
}

Result<LifeLikeAutomaton> LifeLikeAutomaton::create(
    std::size_t columns,
    std::size_t rows,
    std::vector<std::uint8_t> initial_cells,
    LifeLikeConfig config)
{
    if (columns == 0 || rows == 0 || columns > max_cell_count / rows) {
        return Result<LifeLikeAutomaton>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Automaton dimensions must be positive and within the cell limit."));
    }
    const std::size_t cell_count = columns * rows;
    if (initial_cells.size() != cell_count) {
        return Result<LifeLikeAutomaton>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Initial cell data does not match the automaton dimensions."));
    }
    if ((config.birth_counts & ~valid_rule_mask) != 0
        || (config.survival_counts & ~valid_rule_mask) != 0
        || config.max_generations_per_advance == 0
        || !valid_boundary_mode(config.boundary_mode)) {
        return Result<LifeLikeAutomaton>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Life-like rule masks, boundary mode, or generation limit are invalid."));
    }
    for (const std::uint8_t cell : initial_cells) {
        if (cell > 1) {
            return Result<LifeLikeAutomaton>::failure(diagnostic(
                ErrorCode::invalid_argument,
                "Life-like automaton cells must be binary."));
        }
    }
    return Result<LifeLikeAutomaton>::success(LifeLikeAutomaton(
        columns, rows, std::move(initial_cells), config));
}

Result<std::uint64_t> LifeLikeAutomaton::advance(std::size_t generations)
{
    if (generations > config_.max_generations_per_advance) {
        return Result<std::uint64_t>::failure(diagnostic(
            ErrorCode::invalid_argument,
            "Requested automaton advance exceeds its configured generation limit."));
    }
    if (generations
        > std::numeric_limits<std::uint64_t>::max() - completed_generations_) {
        return Result<std::uint64_t>::failure(diagnostic(
            ErrorCode::numerical_failure,
            "Automaton generation counter overflowed."));
    }
    if (generations == 0) {
        return Result<std::uint64_t>::success(completed_generations_);
    }

    std::vector<std::uint8_t> current = cells_;
    std::vector<std::uint8_t> next(cells_.size());
    for (std::size_t generation = 0; generation < generations; ++generation) {
        for (std::size_t y = 0; y < rows_; ++y) {
            for (std::size_t x = 0; x < columns_; ++x) {
                next[y * columns_ + x] = next_cell(current, x, y);
            }
        }
        current.swap(next);
    }
    cells_.swap(current);
    completed_generations_ += static_cast<std::uint64_t>(generations);
    return Result<std::uint64_t>::success(completed_generations_);
}

std::uint8_t LifeLikeAutomaton::next_cell(
    const std::vector<std::uint8_t>& cells,
    std::size_t x,
    std::size_t y) const noexcept
{
    constexpr std::array<int, 3> offsets{-1, 0, 1};
    std::size_t neighbors = 0;
    for (const int offset_y : offsets) {
        for (const int offset_x : offsets) {
            if (offset_x == 0 && offset_y == 0) {
                continue;
            }
            const auto signed_x = static_cast<std::ptrdiff_t>(x) + offset_x;
            const auto signed_y = static_cast<std::ptrdiff_t>(y) + offset_y;
            std::size_t neighbor_x = 0;
            std::size_t neighbor_y = 0;
            if (signed_x < 0
                || signed_x >= static_cast<std::ptrdiff_t>(columns_)
                || signed_y < 0
                || signed_y >= static_cast<std::ptrdiff_t>(rows_)) {
                if (config_.boundary_mode == AutomatonBoundaryMode::closed) {
                    continue;
                }
                neighbor_x = signed_x < 0
                    ? columns_ - 1
                    : signed_x >= static_cast<std::ptrdiff_t>(columns_)
                        ? 0
                        : static_cast<std::size_t>(signed_x);
                neighbor_y = signed_y < 0
                    ? rows_ - 1
                    : signed_y >= static_cast<std::ptrdiff_t>(rows_)
                        ? 0
                        : static_cast<std::size_t>(signed_y);
            } else {
                neighbor_x = static_cast<std::size_t>(signed_x);
                neighbor_y = static_cast<std::size_t>(signed_y);
            }
            neighbors += cells[neighbor_y * columns_ + neighbor_x];
        }
    }

    const std::uint8_t state = cells[y * columns_ + x];
    const std::uint16_t mask = state == 0
        ? config_.birth_counts
        : config_.survival_counts;
    return (mask & (1U << neighbors)) != 0 ? 1 : 0;
}

std::size_t LifeLikeAutomaton::columns() const noexcept
{
    return columns_;
}

std::size_t LifeLikeAutomaton::rows() const noexcept
{
    return rows_;
}

const std::vector<std::uint8_t>& LifeLikeAutomaton::cells() const noexcept
{
    return cells_;
}

const LifeLikeConfig& LifeLikeAutomaton::config() const noexcept
{
    return config_;
}

std::uint64_t LifeLikeAutomaton::completed_generations() const noexcept
{
    return completed_generations_;
}

}  // namespace pattern
