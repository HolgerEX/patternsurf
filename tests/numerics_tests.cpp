#include "pattern/numerics/gray_scott.hpp"

#include <cmath>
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

pattern::Domain2 make_domain()
{
    const auto domain = pattern::Domain2::rectangle(-1.0, -1.0, 1.0, 1.0);
    if (!domain) {
        std::cerr << "Test setup failed: " << domain.error().message << '\n';
        std::exit(EXIT_FAILURE);
    }
    return domain.value();
}

pattern::TriangularMesh2D make_mesh(
    std::size_t columns = 9,
    std::size_t rows = 9)
{
    const auto mesh =
        pattern::TriangularMesh2D::rectangular(make_domain(), columns, rows);
    if (!mesh) {
        std::cerr << "Test setup failed: " << mesh.error().message << '\n';
        std::exit(EXIT_FAILURE);
    }
    return mesh.value();
}

void test_triangular_mesh_geometry_and_limits()
{
    const auto mesh =
        pattern::TriangularMesh2D::rectangular(make_domain(), 5, 4);
    expect(mesh.has_value(), "valid rectangular triangular mesh is created");
    if (!mesh) {
        return;
    }

    expect(mesh.value().vertices().size() == 20,
        "mesh has the requested vertex count");
    expect(mesh.value().triangles().size() == 24,
        "each rectangular cell is split into two triangles");

    double area = 0.0;
    for (const double lumped_area : mesh.value().lumped_areas()) {
        area += lumped_area;
    }
    expect(std::abs(area - 4.0) < 1e-12,
        "lumped vertex areas cover the rectangular domain");

    expect(!pattern::TriangularMesh2D::rectangular(make_domain(), 1, 5),
        "mesh dimensions below two are rejected");
    expect(!pattern::TriangularMesh2D::rectangular(
            make_domain(), 1000, 1000),
        "mesh vertex limit is enforced before allocation");
}

void test_uniform_gray_scott_known_step()
{
    using namespace pattern;
    GrayScottConfig config;
    config.diffusion_u = 0.0;
    config.diffusion_v = 0.0;
    config.feed_rate = 0.04;
    config.kill_rate = 0.06;
    config.time_step = 0.1;
    const GrayScottInitialCondition initial{
        0.8, 0.2, 0.8, 0.2, 0.0
    };
    auto simulator = GrayScottSimulator::create(
        make_mesh(3, 3), config, initial);
    expect(simulator.has_value(),
        "uniform Gray-Scott initial state is accepted");
    if (!simulator) {
        return;
    }

    const auto advanced = simulator.value().advance(1);
    expect(advanced.has_value(), "uniform Gray-Scott state advances");
    if (!advanced) {
        return;
    }
    for (std::size_t index = 0;
         index < simulator.value().field_u().size();
         ++index) {
        expect(std::abs(simulator.value().field_u()[index] - 0.7976) < 1e-12,
            "uniform U field matches the explicit Gray-Scott update");
        expect(std::abs(simulator.value().field_v()[index] - 0.2012) < 1e-12,
            "uniform V field matches the explicit Gray-Scott update");
    }
    expect(simulator.value().completed_steps() == 1
            && std::abs(simulator.value().time() - 0.1) < 1e-12,
        "simulation step and time are tracked");
}

void test_no_flux_diffusion_conserves_mass_and_is_repeatable()
{
    using namespace pattern;
    GrayScottConfig config;
    config.diffusion_u = 0.0;
    config.diffusion_v = 0.05;
    config.feed_rate = 0.0;
    config.kill_rate = 0.0;
    config.time_step = 0.0001;
    const GrayScottInitialCondition initial{
        0.0, 0.0, 0.0, 0.1, 0.08
    };
    const TriangularMesh2D mesh = make_mesh();
    auto first = GrayScottSimulator::create(mesh, config, initial);
    auto second = GrayScottSimulator::create(mesh, config, initial);
    expect(first.has_value() && second.has_value(),
        "no-flux diffusion simulations are created");
    if (!first || !second) {
        return;
    }

    const auto initial_v = first.value().field_v();
    const auto initial_mass = [&mesh](const std::vector<double>& field) {
        double mass = 0.0;
        for (std::size_t index = 0; index < field.size(); ++index) {
            mass += field[index] * mesh.lumped_areas()[index];
        }
        return mass;
    };
    const double mass_before = initial_mass(initial_v);
    const auto first_advance = first.value().advance(10);
    const auto second_advance = second.value().advance(10);
    expect(first_advance.has_value() && second_advance.has_value(),
        "stable diffusion advances all requested steps");
    if (!first_advance || !second_advance) {
        return;
    }

    expect(std::abs(initial_mass(first.value().field_v()) - mass_before) < 1e-12,
        "no-flux diffusion conserves area-weighted field mass");
    expect(first.value().field_v() == second.value().field_v(),
        "identical simulation inputs produce identical fields");
}

void test_stability_and_failed_step_do_not_commit()
{
    using namespace pattern;
    GrayScottConfig unstable;
    unstable.time_step = 1.5;
    const auto rejected =
        GrayScottSimulator::create(make_mesh(3, 3), unstable);
    expect(!rejected
            && rejected.error().code == ErrorCode::invalid_argument,
        "timestep above the diffusion stability limit is rejected");

    GrayScottConfig overflowing;
    overflowing.diffusion_u = 0.0;
    overflowing.diffusion_v = 0.0;
    overflowing.feed_rate = 1e308;
    overflowing.kill_rate = 0.0;
    overflowing.time_step = 10.0;
    const GrayScottInitialCondition zero_state{0.0, 0.0, 0.0, 0.0, 0.0};
    auto simulator = GrayScottSimulator::create(
        make_mesh(3, 3), overflowing, zero_state);
    expect(simulator.has_value(),
        "finite but extreme coefficients are accepted for runtime diagnostics");
    if (!simulator) {
        return;
    }

    const auto before_u = simulator.value().field_u();
    const auto before_v = simulator.value().field_v();
    const auto failed_advance = simulator.value().advance(2);
    expect(!failed_advance
            && failed_advance.error().code == ErrorCode::numerical_failure,
        "out-of-range numerical results are reported explicitly");
    expect(simulator.value().field_u() == before_u
            && simulator.value().field_v() == before_v
            && simulator.value().completed_steps() == 0,
        "failed advance leaves all simulation state unchanged");
}

}  // namespace

int main()
{
    test_triangular_mesh_geometry_and_limits();
    test_uniform_gray_scott_known_step();
    test_no_flux_diffusion_conserves_mass_and_is_repeatable();
    test_stability_and_failed_step_do_not_commit();

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All numerical tests passed\n";
    return EXIT_SUCCESS;
}
