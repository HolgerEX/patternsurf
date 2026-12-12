#include "pattern/generators/vector_field_generator.hpp"
#include "pattern/partition/partition.hpp"
#include "pattern/render/svg_export.hpp"
#include "pattern/surface/domain2.hpp"

#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

#ifndef PATTERNSURF_VERSION
#define PATTERNSURF_VERSION "unknown"
#endif

namespace {

void print_usage(std::ostream& output)
{
    output << "Usage:\n"
           << "  pattern_cli --version\n"
           << "  pattern_cli --help\n"
           << "  pattern_cli --export-svg <output.svg>\n";
}

int export_default_svg(const std::string& path)
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        std::cerr << "Failed to create export domain: "
                  << domain.error().message << '\n';
        return 1;
    }

    const pattern::Partition partition =
        pattern::Partition::create(domain.value());
    const auto generator = pattern::VectorFieldCurveGenerator::create({});
    if (!generator) {
        std::cerr << "Failed to configure vector-field generator: "
                  << generator.error().message << '\n';
        return 1;
    }
    const auto curves = generator.value().generate(
        partition, pattern::RegionId{1});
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

    if (argc == 1 || (argc == 2 && std::string_view(argv[1]) == "--help")) {
        print_usage(std::cout);
        return 0;
    }

    print_usage(std::cerr);
    return 2;
}
