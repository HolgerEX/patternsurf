#include "pattern/render/svg_export.hpp"
#include "pattern/render/reactive_visualizer.hpp"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string_view>

namespace {

int failures = 0;

void expect(bool condition, std::string_view message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

void test_svg_exports_parameter_curves()
{
    const auto domain = pattern::Domain2::rectangle(-1.0, -2.0, 3.0, 2.0);
    expect(domain.has_value(), "SVG test domain is valid");
    if (!domain) {
        return;
    }

    pattern::CurveSet curves;
    curves.curves.push_back({{{-1.0, -2.0}, {3.0, 2.0}}});
    std::ostringstream output;
    const auto written = pattern::write_curves_svg(
        output, curves, domain.value(), {640, 480, 0.02});
    expect(written.has_value() && written.value() == 1,
        "SVG writer reports the exported curve count");
    const std::string svg = output.str();
    expect(svg.find("width=\"640\" height=\"480\"") != std::string::npos,
        "SVG includes configured pixel dimensions");
    expect(svg.find("viewBox=\"-1 -2 4 4\"") != std::string::npos,
        "SVG viewBox matches the parameter domain");
    expect(svg.find("M -1 2 L 3 -2") != std::string::npos,
        "SVG curve coordinates are vertically mapped into SVG space");
    expect(svg.find("</svg>") != std::string::npos,
        "SVG document is closed");
}

void test_invalid_curve_fails_before_writing()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        expect(false, "invalid-curve test domain is valid");
        return;
    }

    pattern::CurveSet curves;
    curves.curves.push_back({{{0.0, 0.0}, {2.0, 1.0}}});
    std::ostringstream output;
    const auto written =
        pattern::write_curves_svg(output, curves, domain.value());
    expect(!written
            && written.error().code == pattern::ErrorCode::outside_domain,
        "out-of-domain curves return an explicit diagnostic");
    expect(output.str().empty(),
        "invalid geometry is rejected before any output is written");
}

void test_roundoff_at_domain_edge_is_clamped()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        expect(false, "roundoff test domain is valid");
        return;
    }

    pattern::CurveSet curves;
    curves.curves.push_back({{{0.5, 0.5}, {1.0 + 1e-12, 0.5}}});
    std::ostringstream output;
    const auto written =
        pattern::write_curves_svg(output, curves, domain.value());
    expect(written.has_value(),
        "floating-point boundary roundoff is accepted within tolerance");
    expect(output.str().find("L 1 0.5") != std::string::npos,
        "near-boundary points are clamped to the domain edge");
}

void test_reactive_visualizer_contains_generated_curves_and_audio_controls()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    expect(domain.has_value(), "reactive visualizer domain is valid");
    if (!domain) {
        return;
    }

    pattern::CurveSet curves;
    curves.curves.push_back({{{0.1, 0.5}, {0.5, 0.2}, {0.9, 0.5}}});
    pattern::ReactiveVisualizerAssets assets;
    assets.partition_boundaries.push_back({{{0.0, 0.0}, {1.0, 1.0}}});
    assets.plane_surface.curves = curves;
    assets.plane_surface.grid_lines.push_back({{{0.5, 0.0}, {0.5, 1.0}}});
    assets.cylinder_surface.curves = curves;
    assets.cylinder_surface.grid_lines.push_back({{{0.5, 0.0}, {0.5, 1.0}}});
    assets.cylinder_surface.partition_boundaries =
        assets.partition_boundaries;
    assets.affine_curves = curves;
    assets.affine_plane_surface = assets.plane_surface;
    assets.affine_cylinder_surface = assets.cylinder_surface;
    assets.gray_scott_columns = 2;
    assets.gray_scott_rows = 2;
    assets.gray_scott_frames = {{0.0, 0.2, 0.4, 0.8}};
    assets.gray_scott_feed_values = {0.03, 0.04};
    assets.gray_scott_kill_values = {0.05, 0.06};
    assets.gray_scott_variants = {
        {{0.0, 0.2, 0.4, 0.8}, {0.1, 0.3, 0.5, 0.7}},
        {{0.1, 0.3, 0.5, 0.7}, {0.2, 0.4, 0.6, 0.8}},
        {{0.2, 0.4, 0.6, 0.8}, {0.3, 0.5, 0.7, 0.9}},
        {{0.3, 0.5, 0.7, 0.9}, {0.4, 0.6, 0.8, 1.0}}
    };
    assets.automata_columns = 2;
    assets.automata_rows = 2;
    assets.automata_frames = {{0, 1, 1, 0}};
    assets.boundary_status = "2 <hard> policies & checked";
    std::ostringstream output;
    const auto written =
        pattern::write_reactive_visualizer_html(
            output, curves, domain.value(), {}, assets);
    expect(written.has_value() && written.value() == 1,
        "reactive visualizer reports its generated curve count");
    const std::string html = output.str();
    expect(html.find("<input id=\"audio-file\" type=\"file\"") != std::string::npos
            && html.find("<audio id=\"audio\"") != std::string::npos
            && html.find("id=\"play-toggle\"") != std::string::npos,
        "visualizer exposes local audio selection and playback controls");
    expect(html.find("createAnalyser()") != std::string::npos
            && html.find("getByteFrequencyData") != std::string::npos
            && html.find("getByteTimeDomainData") != std::string::npos,
        "visualizer analyzes audio amplitude and frequency in the browser");
    expect(html.find("<path d=\"M ") != std::string::npos,
        "reactive page embeds the generated vector-field curves");
    expect(html.find("visual.setAttribute(") != std::string::npos
            && html.find("\"transform\",") != std::string::npos,
        "audio features animate the existing SVG geometry");
    expect(html.find("id=\"open-screen\"") != std::string::npos
            && html.find("window.open(") != std::string::npos
            && html.find("displayWindow.postMessage(screenState(), \"*\")")
                != std::string::npos
            && html.find("window.opener.postMessage({") != std::string::npos
            && html.find("event.source === window.opener") != std::string::npos
            && html.find("event.data.screenSessionId === screenSessionId")
                != std::string::npos
            && html.find("BroadcastChannel(") == std::string::npos,
        "the control page syncs a session-validated screen window across file pages");
    expect(html.find("id=\"graph-source\"") != std::string::npos
            && html.find("id=\"graph-analysis\"") != std::string::npos
            && html.find("id=\"graph-mapping\"") != std::string::npos
            && html.find("id=\"graph-geometry\"") != std::string::npos
            && html.find("id=\"graph-geometry-transform\"") != std::string::npos
            && html.find("id=\"graph-partition\"") != std::string::npos
            && html.find("id=\"graph-coordinate-map\"") != std::string::npos
            && html.find("id=\"graph-feature-select\"") != std::string::npos
            && html.find("id=\"graph-signal\"") != std::string::npos
            && html.find("id=\"graph-scalar-math\"") != std::string::npos
            && html.find("id=\"graph-vector-compose\"") != std::string::npos
            && html.find("value=\"vector-math\">Vector Math</option>") != std::string::npos
            && html.find("id=\"port-pde-feed\"") != std::string::npos
            && html.find("id=\"port-pde-kill\"") != std::string::npos
            && html.find("id=\"graph-boundary\"") != std::string::npos
            && html.find("id=\"graph-vector\"") != std::string::npos
            && html.find("id=\"graph-gray-scott\"") != std::string::npos
            && html.find("id=\"graph-automata\"") != std::string::npos
            && html.find("id=\"graph-preview\"") != std::string::npos,
        "node graph presents geometry, constraints, and visual solver nodes");
    expect(html.find("handleGraphPort") != std::string::npos
            && html.find("function createGraphNode(kind)") != std::string::npos
            && html.find("wouldCreateGraphCycle") != std::string::npos
            && html.find("function evaluateGraphOutput") != std::string::npos
            && html.find("drawGraphConnections") != std::string::npos
            && html.find("function scalarInput(portId") != std::string::npos
            && html.find("function vectorInput(portId") != std::string::npos
            && html.find("data-type=\"scalar\"") != std::string::npos
            && html.find("data-type=\"vector\"") != std::string::npos
            && html.find("dragstart") != std::string::npos
            && html.find("graph-legend") != std::string::npos
            && html.find("data-domain=\"music\"") != std::string::npos
            && html.find("data-domain=\"pattern\"") != std::string::npos
            && html.find("data-domain=\"geometry\"") != std::string::npos
            && html.find(".graph-port[data-type=\"scalar\"]") != std::string::npos
            && html.find("cannot connect to") != std::string::npos,
        "typed scalar/vector signal blocks are evaluated and rewired in graph");
    expect(html.find("id=\"master-intensity\"") != std::string::npos
            && html.find("stage.style.setProperty(\"--master-intensity\"")
                != std::string::npos
            && html.find("#stage > svg { filter: brightness(var(--master-intensity, 1)); }")
                != std::string::npos,
        "the lighting desk exposes a master intensity control for rendered output");
    expect(html.find("gray-scott-frame") != std::string::npos
            && html.find("automata-frame") != std::string::npos
            && html.find("data-variant=\"3\"") != std::string::npos
            && html.find("id=\"port-pde-feed\"") != std::string::npos
            && html.find("id=\"port-pde-kill\"") != std::string::npos
            && html.find("surface-plane-svg") != std::string::npos
            && html.find("surface-cylinder-svg") != std::string::npos
            && html.find("surface-sphere-svg") != std::string::npos
            && html.find("surface-torus-svg") != std::string::npos
            && html.find("surface-polyhedron-svg") != std::string::npos
            && html.find("affine-parameter-svg") != std::string::npos
            && html.find("affine-surface-cylinder-svg") != std::string::npos
            && html.find("affine-surface-sphere-svg") != std::string::npos
            && html.find("affine-surface-torus-svg") != std::string::npos
            && html.find("affine-surface-polyhedron-svg") != std::string::npos,
        "generated scene embeds solvers, projected surfaces, and coordinate-map variants");
    expect(html.find("id=\"port-geometry-size\"") != std::string::npos
            && html.find("id=\"surface-size-value\"") != std::string::npos
            && html.find(
                "{ from: \"port-signal-out\", to: \"port-geometry-size\" }")
                != std::string::npos
            && html.find("const scale = geometrySize * transformScale;")
                != std::string::npos,
        "surface size is a signal-driven geometry input that scales the preview");
    expect(html.find("2 &lt;hard&gt; policies &amp; checked") != std::string::npos,
        "boundary diagnostics are escaped before insertion into HTML");
    expect(html.find("</script>") != std::string::npos
            && html.find("</html>") != std::string::npos,
        "generated visualizer is a complete executable HTML document");

    std::ostringstream screen_output;
    const auto screen_written = pattern::write_reactive_visualizer_html(
        screen_output, curves, domain.value(), {}, assets, true);
    expect(screen_written.has_value() && screen_written.value() == 1,
        "screen page reports its generated curve count");
    const std::string screen_html = screen_output.str();
    expect(screen_html.find("<body class=\"screen-mode\">") != std::string::npos
            && screen_html.find("body.screen-mode .topbar") != std::string::npos
            && screen_html.find("body.screen-mode .graph-panel") != std::string::npos
            && screen_html.find("body.screen-mode .sidebar") != std::string::npos,
        "screen page hides controls and supporting interface panels");
    expect(screen_html.find("width: 100vw;") != std::string::npos
            && screen_html.find("height: 100dvh;") != std::string::npos
            && screen_html.find("body.screen-mode #stage") != std::string::npos,
        "screen page fills the viewport with the visual output");
    expect(screen_html.find("Open this screen from the control desk to sync audio and visuals.")
                != std::string::npos
            && screen_html.find("Connecting to control desk...")
                != std::string::npos,
        "standalone screen pages explain how to connect to the live control desk");
}

void test_reactive_visualizer_rejects_malformed_simulation_frames()
{
    const auto domain = pattern::Domain2::rectangle(0.0, 0.0, 1.0, 1.0);
    if (!domain) {
        expect(false, "invalid-frame test domain is valid");
        return;
    }

    pattern::ReactiveVisualizerAssets assets;
    assets.gray_scott_columns = 2;
    assets.gray_scott_rows = 2;
    assets.gray_scott_frames = {{0.0, 0.5}};
    std::ostringstream output;
    const auto written = pattern::write_reactive_visualizer_html(
        output, {}, domain.value(), {}, assets);
    expect(!written
            && written.error().code == pattern::ErrorCode::invalid_argument,
        "simulation frame dimensions are validated before HTML emission");
    expect(output.str().empty(),
        "malformed simulation frames do not produce a success-shaped page");
}

}  // namespace

int main()
{
    test_svg_exports_parameter_curves();
    test_invalid_curve_fails_before_writing();
    test_roundoff_at_domain_edge_is_clamped();
    test_reactive_visualizer_contains_generated_curves_and_audio_controls();
    test_reactive_visualizer_rejects_malformed_simulation_frames();

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All render tests passed\n";
    return EXIT_SUCCESS;
}
