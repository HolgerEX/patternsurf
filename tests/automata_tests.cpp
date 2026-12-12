#include "pattern/automata/life_like.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, std::string_view message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

std::size_t index(std::size_t x, std::size_t y, std::size_t columns)
{
    return y * columns + x;
}

void test_blinker_is_synchronous_and_deterministic()
{
    using namespace pattern;
    std::vector<std::uint8_t> initial(25, 0);
    initial[index(1, 2, 5)] = 1;
    initial[index(2, 2, 5)] = 1;
    initial[index(3, 2, 5)] = 1;
    auto first = LifeLikeAutomaton::create(5, 5, initial);
    auto second = LifeLikeAutomaton::create(5, 5, initial);
    expect(first.has_value() && second.has_value(),
        "valid binary Life-like automata are created");
    if (!first || !second) {
        return;
    }

    const auto advanced = first.value().advance(1);
    expect(advanced.has_value(), "automaton advances one generation");
    if (!advanced) {
        return;
    }
    std::vector<std::uint8_t> expected(25, 0);
    expected[index(2, 1, 5)] = 1;
    expected[index(2, 2, 5)] = 1;
    expected[index(2, 3, 5)] = 1;
    expect(first.value().cells() == expected,
        "blinker rotates under synchronous B3/S23 updates");

    expect(first.value().advance(1).has_value()
            && second.value().advance(2).has_value(),
        "automata advance reproducibly over multiple generations");
    expect(first.value().cells() == initial
            && first.value().cells() == second.value().cells(),
        "blinker has a deterministic two-generation period");
}

void test_closed_and_periodic_boundaries()
{
    using namespace pattern;
    std::vector<std::uint8_t> initial(9, 0);
    initial[index(0, 1, 3)] = 1;
    LifeLikeConfig config;
    config.birth_counts = 1U << 1U;
    config.survival_counts = 0;
    config.boundary_mode = AutomatonBoundaryMode::closed;
    auto closed = LifeLikeAutomaton::create(3, 3, initial, config);
    config.boundary_mode = AutomatonBoundaryMode::periodic;
    auto periodic = LifeLikeAutomaton::create(3, 3, initial, config);
    expect(closed.has_value() && periodic.has_value(),
        "closed and periodic boundary modes are supported");
    if (!closed || !periodic) {
        return;
    }

    expect(closed.value().advance(1).has_value()
            && periodic.value().advance(1).has_value(),
        "boundary-mode automata advance");
    expect(closed.value().cells()[index(2, 1, 3)] == 0,
        "closed boundaries treat exterior cells as dead");
    expect(periodic.value().cells()[index(2, 1, 3)] == 1,
        "periodic boundaries wrap neighbor lookup across the grid");
}

void test_invalid_input_and_advance_limit()
{
    using namespace pattern;
    expect(!LifeLikeAutomaton::create(2, 2, {0, 0, 0}),
        "initial state dimensions are validated");
    expect(!LifeLikeAutomaton::create(1, 1, {2}),
        "non-binary initial states are rejected");

    LifeLikeConfig config;
    config.max_generations_per_advance = 1;
    auto automaton = LifeLikeAutomaton::create(
        3, 3, std::vector<std::uint8_t>(9, 0), config);
    expect(automaton.has_value(), "valid bounded automaton is created");
    if (!automaton) {
        return;
    }
    const auto before = automaton.value().cells();
    expect(!automaton.value().advance(2),
        "generation work limit rejects excessive requests");
    expect(automaton.value().cells() == before
            && automaton.value().completed_generations() == 0,
        "rejected advance leaves automaton state unchanged");
}

}  // namespace

int main()
{
    test_blinker_is_synchronous_and_deterministic();
    test_closed_and_periodic_boundaries();
    test_invalid_input_and_advance_limit();

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All automata tests passed\n";
    return EXIT_SUCCESS;
}
