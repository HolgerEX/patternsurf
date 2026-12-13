#include "pattern/render/reactive_visualizer.hpp"

#include <cmath>
#include <iomanip>
#include <locale>
#include <ostream>
#include <sstream>
#include <string>

namespace pattern {
namespace {

bool valid_frames(
    const std::vector<std::vector<double>>& frames,
    std::size_t columns,
    std::size_t rows)
{
    if (frames.empty()) {
        return true;
    }
    if (columns == 0 || rows == 0) {
        return false;
    }
    for (const auto& frame : frames) {
        if (frame.size() != columns * rows) {
            return false;
        }
        for (const double value : frame) {
            if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
                return false;
            }
        }
    }
    return true;
}

std::string escape_html(const std::string& value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (const char character : value) {
        switch (character) {
        case '&':
            escaped += "&amp;";
            break;
        case '<':
            escaped += "&lt;";
            break;
        case '>':
            escaped += "&gt;";
            break;
        case '"':
            escaped += "&quot;";
            break;
        case '\'':
            escaped += "&#39;";
            break;
        default:
            escaped += character;
            break;
        }
    }
    return escaped;
}

bool valid_frames(
    const std::vector<std::vector<std::uint8_t>>& frames,
    std::size_t columns,
    std::size_t rows)
{
    if (frames.empty()) {
        return true;
    }
    if (columns == 0 || rows == 0) {
        return false;
    }
    for (const auto& frame : frames) {
        if (frame.size() != columns * rows) {
            return false;
        }
        for (const std::uint8_t cell : frame) {
            if (cell > 1) {
                return false;
            }
        }
    }
    return true;
}

bool valid_gray_scott_assets(const ReactiveVisualizerAssets& assets)
{
    if (assets.gray_scott_variants.empty()) {
        return valid_frames(
            assets.gray_scott_frames,
            assets.gray_scott_columns,
            assets.gray_scott_rows);
    }
    if (assets.gray_scott_feed_values.empty()
        || assets.gray_scott_kill_values.empty()
        || assets.gray_scott_variants.size()
            != assets.gray_scott_feed_values.size()
                * assets.gray_scott_kill_values.size()) {
        return false;
    }
    for (const auto& variant : assets.gray_scott_variants) {
        if (!valid_frames(
                variant,
                assets.gray_scott_columns,
                assets.gray_scott_rows)
            || variant.empty()) {
            return false;
        }
    }
    for (const double value : assets.gray_scott_feed_values) {
        if (!std::isfinite(value) || value < 0.0) return false;
    }
    for (const double value : assets.gray_scott_kill_values) {
        if (!std::isfinite(value) || value < 0.0) return false;
    }
    return true;
}

void write_paths(
    std::ostream& output,
    const std::vector<Polyline>& polylines,
    double min_u,
    double min_v,
    double width,
    double height)
{
    output << std::setprecision(10);
    for (const Polyline& polyline : polylines) {
        if (polyline.points.size() < 2) {
            continue;
        }
        output << "<path d=\"";
        bool first = true;
        for (const ParameterPoint point : polyline.points) {
            const double x = (point.u - min_u) / width;
            const double y = 1.0 - (point.v - min_v) / height;
            output << (first ? "M " : " L ") << x << ' ' << y;
            first = false;
        }
        output << "\"/>\n";
    }
}

void write_surface_svg(
    std::ostream& output,
    const SurfaceVisualizerData& surface,
    const std::string& id,
    const std::string& surfaceKind,
    const std::string& coordinateMap)
{
    output << "<svg id=\"" << id
           << "\" class=\"surface-view\" data-surface-kind=\""
           << surfaceKind << "\" data-coordinate-map=\"" << coordinateMap
           << "\" xmlns=\"http://www.w3.org/2000/svg\" "
              "viewBox=\"0 0 1 1\" preserveAspectRatio=\"xMidYMid meet\" "
              "aria-label=\"Projected surface preview\">\n"
           << "<g id=\"" << id << "-grid\" fill=\"none\" stroke=\"#76849d\" "
              "stroke-opacity=\"0.36\" stroke-width=\"0.0015\">\n";
    write_paths(output, surface.grid_lines, 0.0, 0.0, 1.0, 1.0);
    output << "</g>\n"
           << "<g id=\"" << id << "-partition\" fill=\"none\" stroke=\"#ffcf78\" "
              "stroke-width=\"0.004\" stroke-linecap=\"round\">\n";
    write_paths(output, surface.partition_boundaries, 0.0, 0.0, 1.0, 1.0);
    output << "</g>\n"
           << "<g id=\"" << id << "-curves\" fill=\"none\" stroke=\"#73efd3\" "
              "stroke-width=\"0.0025\" stroke-linecap=\"round\" "
              "stroke-linejoin=\"round\" filter=\"drop-shadow(0 0 0.004 "
              "rgba(90,239,213,0.55))\">\n";
    write_paths(output, surface.curves.curves, 0.0, 0.0, 1.0, 1.0);
    output << "</g>\n</svg>\n";
}

void write_svg_document(
    std::ostream& output,
    const std::string& svg,
    const std::string& id,
    bool hidden)
{
    std::string markup = svg;
    const std::string opening = "<svg ";
    const std::size_t position = markup.find(opening);
    if (position == std::string::npos) {
        return;
    }
    markup.insert(
        position + opening.size(),
        "id=\"" + id + "\" "
            + (hidden ? "style=\"display:none\" " : ""));
    output << markup;
}

void write_parameter_layers(
    std::ostream& output,
    const ReactiveVisualizerAssets& assets,
    const Domain2& domain)
{
    output << "<svg id=\"simulation-overlay\" xmlns=\"http://www.w3.org/2000/svg\" "
              "viewBox=\""
           << std::setprecision(17) << domain.min_u() << ' ' << domain.min_v()
           << ' ' << domain.width() << ' ' << domain.height()
           << "\" preserveAspectRatio=\"xMidYMid meet\" aria-hidden=\"true\" "
              "data-gray-scott-feed-values=\"";
    if (assets.gray_scott_feed_values.empty()) {
        output << "0.035";
    } else {
        for (std::size_t index = 0;
             index < assets.gray_scott_feed_values.size();
             ++index) {
            if (index != 0) output << ',';
            output << assets.gray_scott_feed_values[index];
        }
    }
    output << "\" data-gray-scott-kill-values=\"";
    if (assets.gray_scott_kill_values.empty()) {
        output << "0.06";
    } else {
        for (std::size_t index = 0;
             index < assets.gray_scott_kill_values.size();
             ++index) {
            if (index != 0) output << ',';
            output << assets.gray_scott_kill_values[index];
        }
    }
    output << "\">\n"
           << "<g id=\"partition-layer\" fill=\"none\" stroke=\"#ffd17a\" "
              "stroke-width=\"0.003\" stroke-linecap=\"round\">\n";
    write_paths(
        output,
        assets.partition_boundaries,
        domain.min_u(),
        domain.min_v(),
        domain.width(),
        domain.height());
    output << "</g>\n";

    const double cell_width = assets.gray_scott_columns == 0
        ? 0.0
        : domain.width() / static_cast<double>(assets.gray_scott_columns);
    const double cell_height = assets.gray_scott_rows == 0
        ? 0.0
        : domain.height() / static_cast<double>(assets.gray_scott_rows);
    const std::vector<std::vector<std::vector<double>>> default_variant{
        assets.gray_scott_frames
    };
    const auto& variants = assets.gray_scott_variants.empty()
        ? default_variant
        : assets.gray_scott_variants;
    for (std::size_t variant_index = 0;
         variant_index < variants.size();
         ++variant_index) {
        for (std::size_t frame_index = 0;
             frame_index < variants[variant_index].size();
             ++frame_index) {
            output << "<g class=\"gray-scott-frame\" data-variant=\""
                   << variant_index << "\" data-frame=\"" << frame_index
                   << "\" style=\"display:none\">\n";
            const auto& frame = variants[variant_index][frame_index];
            for (std::size_t row = 0; row < assets.gray_scott_rows; ++row) {
                for (std::size_t column = 0;
                     column < assets.gray_scott_columns;
                     ++column) {
                    const double value =
                        frame[row * assets.gray_scott_columns + column];
                    const double x = domain.min_u()
                        + static_cast<double>(column) * cell_width;
                    const double y = domain.max_v()
                        - static_cast<double>(row + 1) * cell_height;
                    output << "<rect x=\"" << x << "\" y=\"" << y
                           << "\" width=\"" << cell_width
                           << "\" height=\"" << cell_height
                           << "\" fill=\"hsl("
                           << 190.0 + value * 95.0
                           << " 85% 58%)\" fill-opacity=\""
                           << 0.62 * value << "\"/>\n";
                }
            }
            output << "</g>\n";
        }
    }

    const double automata_cell_width = assets.automata_columns == 0
        ? 0.0
        : domain.width() / static_cast<double>(assets.automata_columns);
    const double automata_cell_height = assets.automata_rows == 0
        ? 0.0
        : domain.height() / static_cast<double>(assets.automata_rows);
    for (std::size_t frame_index = 0;
         frame_index < assets.automata_frames.size();
         ++frame_index) {
        output << "<g class=\"automata-frame\" data-frame=\""
               << frame_index << "\" style=\"display:none\" fill=\"#ffb86b\">\n";
        const auto& frame = assets.automata_frames[frame_index];
        for (std::size_t row = 0; row < assets.automata_rows; ++row) {
            for (std::size_t column = 0;
                 column < assets.automata_columns;
                 ++column) {
                if (frame[row * assets.automata_columns + column] == 0) {
                    continue;
                }
                const double x = domain.min_u()
                    + static_cast<double>(column) * automata_cell_width;
                const double y = domain.max_v()
                    - static_cast<double>(row + 1) * automata_cell_height;
                output << "<rect x=\"" << x << "\" y=\"" << y
                       << "\" width=\"" << automata_cell_width
                       << "\" height=\"" << automata_cell_height
                       << "\"/>\n";
            }
        }
        output << "</g>\n";
    }
    output << "</svg>\n";
}

}  // namespace

Result<std::size_t> write_reactive_visualizer_html(
    std::ostream& output,
    const CurveSet& curves,
    const Domain2& domain,
    SvgExportOptions options,
    const ReactiveVisualizerAssets& assets,
    bool screen_mode)
{
    if (!valid_gray_scott_assets(assets)
        || !valid_frames(
            assets.automata_frames,
            assets.automata_columns,
            assets.automata_rows)) {
        return Result<std::size_t>::failure({
            ErrorCode::invalid_argument,
            Severity::error,
            "Visualizer simulation frames must match their grid dimensions "
            "and contain valid normalized values."
        });
    }

    std::ostringstream svg;
    const auto rendered = write_curves_svg(svg, curves, domain, options);
    if (!rendered) {
        return Result<std::size_t>::failure(rendered.error());
    }
    std::ostringstream affine_svg;
    const CurveSet& affine_curves = assets.affine_curves.curves.empty()
        ? curves
        : assets.affine_curves;
    const auto affine_rendered =
        write_curves_svg(affine_svg, affine_curves, domain, options);
    if (!affine_rendered) {
        return Result<std::size_t>::failure(affine_rendered.error());
    }

    std::ostringstream document;
    document.imbue(std::locale::classic());
    document << R"HTML(<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#090b12">
  <title>PatternSurface | Audio Visualizer</title>
  <style>
    :root {
      color-scheme: dark;
      font-family: Inter, ui-sans-serif, system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
      background: #090b12;
      color: #f3f5fb;
      font-synthesis: none;
      text-rendering: optimizeLegibility;
      --panel: #11141e;
      --panel-raised: #171b27;
      --line: rgba(179, 192, 220, 0.12);
      --muted: #8d96aa;
      --mint: #73efd3;
    }

    * { box-sizing: border-box; }

    body {
      margin: 0;
      min-width: 320px;
      min-height: 100vh;
      background:
        radial-gradient(ellipse at 18% 0%, rgba(52, 124, 125, 0.12), transparent 36rem),
        radial-gradient(ellipse at 100% 100%, rgba(88, 63, 135, 0.11), transparent 35rem),
        #090b12;
    }

    button, input { font: inherit; }
    button { color: inherit; }
    button:focus-visible, input:focus-visible {
      outline: 2px solid #73efd3;
      outline-offset: 3px;
    }

    .app-shell { width: min(1500px, 100%); margin: 0 auto; padding: 22px 28px 20px; }
    .topbar {
      min-height: 54px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 20px;
      margin-bottom: 20px;
    }

    .brand { display: flex; align-items: center; gap: 12px; }
    .brand-mark {
      width: 38px;
      height: 38px;
      display: grid;
      place-items: center;
      border: 1px solid rgba(115, 239, 211, 0.28);
      border-radius: 12px;
      background: linear-gradient(145deg, rgba(115, 239, 211, 0.16), rgba(115, 239, 211, 0.03));
      color: var(--mint);
    }
    .brand-mark svg { width: 22px; height: 22px; }
    .brand-name { font-size: 13px; font-weight: 750; letter-spacing: 0.13em; }
    .brand-caption { margin-top: 3px; color: var(--muted); font-size: 11px; }
    .topbar-right { display: flex; align-items: center; gap: 10px; }
    #open-screen {
      min-height: 30px;
      padding: 0 11px;
      border: 1px solid rgba(115, 239, 211, 0.3);
      border-radius: 8px;
      background: rgba(67, 160, 143, 0.12);
      color: #a9f3e4;
      cursor: pointer;
      font-size: 10px;
      font-weight: 700;
    }
    #open-screen:hover { border-color: rgba(115, 239, 211, 0.6); }
    .mode-pill, .ready-pill {
      display: inline-flex;
      align-items: center;
      gap: 8px;
      min-height: 30px;
      padding: 0 11px;
      border: 1px solid var(--line);
      border-radius: 99px;
      color: #bdc5d6;
      font-size: 10px;
      font-weight: 700;
      letter-spacing: 0.09em;
    }
    .ready-pill { color: #a6b0c2; }
    .ready-dot { width: 7px; height: 7px; border-radius: 50%; background: #6b7485; }
    .ready-pill.playing .ready-dot { background: var(--mint); box-shadow: 0 0 10px var(--mint); }

    .graph-panel {
      margin-bottom: 16px;
      overflow: hidden;
      border: 1px solid var(--line);
      border-radius: 15px;
      background: linear-gradient(155deg, rgba(22, 26, 38, 0.96), rgba(15, 18, 27, 0.97));
      box-shadow: 0 15px 44px rgba(0, 0, 0, 0.18);
    }
    .graph-toolbar {
      min-height: 47px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      padding: 0 14px;
      border-bottom: 1px solid var(--line);
    }
    .graph-toolbar-title { color: #d7dceb; font-size: 11px; font-weight: 720; }
    .graph-toolbar-hint { margin-left: 8px; color: #7d899d; font-size: 9px; }
    .graph-toolbar-actions { display: flex; align-items: center; gap: 7px; flex-wrap: wrap; }
    #graph-status { color: #929db0; font-size: 9px; }
    #graph-status.ready { color: #8debd5; }
    #run-graph, #reset-layout {
      min-height: 27px;
      padding: 0 9px;
      border: 1px solid var(--line);
      border-radius: 7px;
      background: rgba(255, 255, 255, 0.025);
      color: #c4cede;
      cursor: pointer;
      font-size: 9px;
      font-weight: 680;
    }
    #run-graph:hover:not(:disabled), #reset-layout:hover {
      border-color: rgba(115, 239, 211, 0.42);
      color: var(--mint);
    }
    #run-graph:disabled { cursor: not-allowed; opacity: 0.42; }
    #add-node-type { width: 122px; min-height: 29px; font-size: 9px; }
    #add-node { min-height: 29px; padding: 0 9px; }
    .graph-scroll { overflow-x: auto; scrollbar-color: #3a4455 #11151e; }
    #node-graph {
      position: relative;
      display: grid;
      grid-template-columns: repeat(3, minmax(180px, 1fr));
      grid-auto-rows: minmax(105px, auto);
      align-items: center;
      gap: 14px 20px;
      min-width: 750px;
      min-height: 510px;
      padding: 16px 12px;
      background:
        radial-gradient(circle, rgba(137, 158, 189, 0.14) 1px, transparent 1.15px);
      background-size: 18px 18px;
    }
    .graph-legend {
      display: flex;
      align-items: center;
      flex-wrap: wrap;
      gap: 8px 16px;
      padding: 9px 13px;
      border-bottom: 1px solid rgba(179, 192, 220, 0.08);
      background: rgba(7, 10, 16, 0.38);
    }
    .graph-legend-item {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      color: #aab5c8;
      font-size: 8px;
      font-weight: 720;
      letter-spacing: 0.06em;
      text-transform: uppercase;
      white-space: nowrap;
    }
    .graph-legend-item span {
      width: 7px;
      height: 7px;
      border-radius: 50%;
      background: var(--domain-color);
      box-shadow: 0 0 8px color-mix(in srgb, var(--domain-color) 45%, transparent);
    }
    #graph-wires { position: absolute; inset: 0; width: 100%; height: 100%; overflow: visible; }
    .graph-wire { fill: none; stroke: #63b6a4; stroke-width: 2; opacity: 0.78; pointer-events: none; marker-end: url(#graph-arrow); }
    .graph-wire-hit { fill: none; stroke: rgba(255, 255, 255, 0.025); stroke-width: 12; pointer-events: stroke; cursor: pointer; }
    .graph-wire-group:hover .graph-wire { stroke: #a0ffe8; opacity: 1; }
    .graph-node {
      --domain-color: #73efd3;
      position: relative;
      z-index: 1;
      align-self: center;
      min-height: 102px;
      border: 1px solid rgba(171, 190, 217, 0.2);
      border-radius: 10px;
      background: linear-gradient(150deg, #171d29, #111620 80%);
      box-shadow: 0 8px 20px rgba(0, 0, 0, 0.3);
      cursor: grab;
      user-select: none;
      transition: border-color 130ms ease, box-shadow 130ms ease, opacity 130ms ease;
    }
    .graph-node[data-domain="music"] { --domain-color: #68b7ff; }
    .graph-node[data-domain="signal"] { --domain-color: #f2bf63; }
    .graph-node[data-domain="pattern"] { --domain-color: #c28bff; }
    .graph-node[data-domain="geometry"] { --domain-color: #52d8b2; }
    .graph-node[data-domain="render"] { --domain-color: #ff907a; }
    .graph-node[data-domain] { border-top: 2px solid var(--domain-color); }
    .graph-node[data-domain] .graph-node-number {
      background: color-mix(in srgb, var(--domain-color) 17%, transparent);
      color: var(--domain-color);
    }
    .graph-node:active { cursor: grabbing; }
    .graph-node.selected { border-color: var(--domain-color); box-shadow: 0 0 0 2px color-mix(in srgb, var(--domain-color) 12%, transparent), 0 8px 20px rgba(0, 0, 0, 0.3); }
    .graph-node.dragging { opacity: 0.5; }
    .graph-node-head { height: 34px; display: flex; align-items: center; gap: 7px; padding: 0 9px; border-bottom: 1px solid rgba(174, 190, 213, 0.1); cursor: grab; }
    .graph-node-number { width: 17px; height: 17px; display: grid; place-items: center; border-radius: 5px; background: rgba(115, 239, 211, 0.11); color: #8debd5; font-size: 8px; font-weight: 800; }
    .graph-node-name { min-width: 0; overflow: hidden; color: #e4eaf3; font-size: 9px; font-weight: 720; text-overflow: ellipsis; white-space: nowrap; }
    .graph-node-type { margin-left: auto; color: #8290a4; font-size: 7px; font-weight: 750; letter-spacing: 0.08em; }
    .node-remove { width: 20px; height: 20px; padding: 0; border: 0; border-radius: 5px; background: transparent; color: #8490a2; cursor: pointer; font-size: 14px; line-height: 1; }
    .node-remove:hover { background: rgba(255, 120, 120, 0.12); color: #ff9a9a; }
    .graph-node-body { padding: 9px 10px 10px; color: #8f9bae; font-size: 8px; line-height: 1.4; }
    .graph-node-detail { margin-top: 6px; color: #bdc8d8; font-size: 8px; }
    .graph-port {
      --port-color: #78e6cf;
      position: absolute;
      z-index: 2;
      width: 12px;
      height: 12px;
      padding: 0;
      border: 2px solid #131824;
      border-radius: 50%;
      background: var(--port-color);
      box-shadow: 0 0 0 1px color-mix(in srgb, var(--port-color) 48%, transparent);
      cursor: crosshair;
    }
    .graph-port[data-type="audio"] { --port-color: #68b7ff; }
    .graph-port[data-type="features"] { --port-color: #8ca9ff; }
    .graph-port[data-type="scalar"] { --port-color: #f2bf63; }
    .graph-port[data-type="vector"] { --port-color: #c28bff; }
    .graph-port[data-type="controls"] { --port-color: #ffad66; }
    .graph-port[data-type="geometry"] { --port-color: #52d8b2; }
    .graph-port[data-type="surface"] { --port-color: #49d5d0; }
    .graph-port[data-type="partition"] { --port-color: #6ebcff; }
    .graph-port[data-type="coordinates"] { --port-color: #81cbff; }
    .graph-port[data-type="curves"] { --port-color: #79e7bd; }
    .graph-port[data-type="field"] { --port-color: #ed8dc8; }
    .graph-port[data-type="cells"] { --port-color: #ff9976; }
    .graph-port.input { left: -7px; top: 50%; transform: translateY(-50%); }
    .graph-port.output { right: -7px; top: 50%; transform: translateY(-50%); }
    .graph-port.top { top: -7px; left: 50%; transform: translateX(-50%); }
    .graph-port.bottom { bottom: -7px; left: 50%; transform: translateX(-50%); }
    .graph-port.input[data-side="bottom"] { top: auto; bottom: -7px; left: 50%; transform: translateX(-50%); }
    .graph-port.input[data-side="top"] { top: -7px; left: 50%; transform: translateX(-50%); }
    .graph-port.output[data-side="top"] { right: auto; left: 50%; top: -7px; transform: translateX(-50%); }
    #port-preview-curves { top: 28%; }
    #port-preview-field { top: 50%; }
    #port-preview-cells { top: 72%; }
    #port-preview-surface { left: 28%; }
    #port-preview-offset { left: 72%; }
    #port-geometry-size { top: 28%; }
    #port-vector-motion { left: 28%; }
    #port-vector-hue { left: 72%; }
    #port-vector-scale { left: 72%; }
    #port-pde-geometry { top: 28%; }
    #port-pde-feed { top: 50%; }
    #port-pde-kill { top: 72%; }
    #port-math-a { top: 32%; }
    #port-math-b { top: 68%; }
    #port-vector-x { top: 32%; }
    #port-vector-y { top: 68%; }
    .graph-control { width: 100%; margin-top: 5px; }
    .graph-control select { width: 100%; max-width: none; }
    .graph-control input[type="range"] { width: 100%; height: 3px; }
    .graph-control-label { display: flex; justify-content: space-between; gap: 5px; color: #8e9aab; font-size: 8px; }
    .graph-control-value { color: #cbd6e5; font-variant-numeric: tabular-nums; }
    .graph-port:hover, .graph-port.pending { background: #effffb; box-shadow: 0 0 0 4px color-mix(in srgb, var(--port-color) 30%, transparent); }
    .graph-help { min-height: 28px; padding: 7px 13px 8px; border-top: 1px solid rgba(179, 192, 220, 0.08); color: #758196; font-size: 8px; }
    .inspected { border-color: rgba(115, 239, 211, 0.58) !important; }
    .graph-node.inactive { opacity: 0.55; }
    .node-detail-row { display: flex; align-items: center; justify-content: space-between; gap: 8px; margin-top: 10px; color: #98a4b8; font-size: 9px; }
    select, .node-detail-row input[type="number"] {
      width: 100%;
      max-width: 130px;
      padding: 5px 7px;
      border: 1px solid var(--line);
      border-radius: 6px;
      background: #101520;
      color: #dce5f2;
      font-size: 9px;
    }
    .node-action {
      min-height: 26px;
      padding: 0 8px;
      border: 1px solid var(--line);
      border-radius: 6px;
      background: rgba(255,255,255,.03);
      color: #c5d0df;
      cursor: pointer;
      font-size: 8px;
    }
    .node-action[aria-pressed="true"] { border-color: rgba(115,239,211,.4); color: var(--mint); }
    #simulation-overlay, .surface-view { position: absolute; inset: 0; width: 100%; height: 100%; }
    #simulation-overlay { pointer-events: none; }
    #simulation-overlay #partition-layer { pointer-events: none; }
    .surface-view, #affine-parameter-svg { display: none; }
    #stage.surface-mode #parameter-svg, #stage.surface-mode #affine-parameter-svg, #stage.surface-mode #simulation-overlay { display: none !important; }
    #stage.surface-mode .surface-view { display: block; }
    #stage.surface-mode.identity-map .surface-view[data-coordinate-map="affine"],
    #stage.surface-mode.affine-map .surface-view[data-coordinate-map="identity"] { display: none; }
    #stage.affine-map #parameter-svg { display: none; }
    #stage.identity-map #affine-parameter-svg { display: none !important; }
    #stage.affine-map #affine-parameter-svg { display: block !important; }
    .layer-controls { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 9px; }

    .workspace {
      display: grid;
      grid-template-columns: minmax(0, 1fr) 320px;
      align-items: start;
      gap: 18px;
    }

    .canvas-panel, .panel {
      border: 1px solid var(--line);
      border-radius: 17px;
      background: linear-gradient(155deg, rgba(22, 26, 38, 0.96), rgba(15, 18, 27, 0.97));
      box-shadow: 0 18px 55px rgba(0, 0, 0, 0.22);
    }
    .canvas-panel { padding: 18px; }
    .canvas-heading, .panel-heading {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
    }
    .eyebrow, .panel-kicker {
      color: #8792a8;
      font-size: 9px;
      font-weight: 750;
      letter-spacing: 0.16em;
      text-transform: uppercase;
    }
    h1, h2, p { margin: 0; }
    .canvas-heading h1 { margin-top: 5px; font-size: 19px; font-weight: 620; letter-spacing: -0.02em; }
    .curve-count {
      padding: 7px 10px;
      border: 1px solid rgba(115, 239, 211, 0.17);
      border-radius: 99px;
      color: #9cebd9;
      background: rgba(46, 131, 117, 0.09);
      font-size: 9px;
      font-weight: 750;
      letter-spacing: 0.09em;
      white-space: nowrap;
    }

    #stage {
      position: relative;
      isolation: isolate;
      aspect-ratio: 1.17;
      margin-top: 15px;
      overflow: hidden;
      border: 1px solid rgba(174, 192, 224, 0.13);
      border-radius: 13px;
      background:
        radial-gradient(ellipse at 50% 49%, rgba(21, 65, 67, 0.32), transparent 60%),
        linear-gradient(rgba(132, 156, 190, 0.035) 1px, transparent 1px),
        linear-gradient(90deg, rgba(132, 156, 190, 0.035) 1px, transparent 1px),
        #080a11;
      background-size: auto, 34px 34px, 34px 34px, auto;
    }
    #stage::after {
      position: absolute;
      z-index: -1;
      inset: 12%;
      border: 1px solid rgba(115, 239, 211, 0.07);
      border-radius: 50%;
      content: "";
      pointer-events: none;
    }
    #stage svg { position: absolute; inset: 0; width: 100%; height: 100%; display: block; }
    #stage > svg { filter: brightness(var(--master-intensity, 1)); }
    #parameter-svg > g {
      stroke: #73efd3;
      filter: drop-shadow(0 0 5px rgba(90, 239, 213, 0.38));
      transition: filter 180ms ease;
    }
    .view-button[aria-pressed="true"] { border-color: rgba(115, 239, 211, 0.45); color: var(--mint); }
    .stage-label {
      position: absolute;
      z-index: 1;
      top: 14px;
      left: 14px;
      padding: 7px 9px;
      border: 1px solid rgba(183, 199, 224, 0.13);
      border-radius: 7px;
      background: rgba(9, 12, 19, 0.72);
      color: #a9b5c8;
      font-size: 9px;
      font-weight: 700;
      letter-spacing: 0.11em;
      backdrop-filter: blur(8px);
    }
    .stage-crosshair {
      position: absolute;
      right: 16px;
      bottom: 14px;
      color: rgba(182, 198, 219, 0.54);
      font-size: 9px;
      letter-spacing: 0.1em;
    }
    .canvas-footer {
      display: flex;
      justify-content: space-between;
      gap: 12px;
      padding: 12px 2px 0;
      color: #798397;
      font-size: 10px;
    }
    .screen-connection {
      display: none;
      position: absolute;
      z-index: 4;
      left: 50%;
      top: 50%;
      max-width: min(90vw, 360px);
      padding: 14px 18px;
      transform: translate(-50%, -50%);
      border: 1px solid rgba(115, 239, 211, 0.25);
      border-radius: 10px;
      background: rgba(9, 12, 19, 0.88);
      color: #d7e5ef;
      font-size: 12px;
      text-align: center;
      box-shadow: 0 10px 40px rgba(0, 0, 0, 0.35);
    }
    body.screen-mode .screen-connection { display: block; }
    body.screen-mode .screen-connection[hidden] { display: none; }

    .sidebar { display: grid; gap: 14px; }
    .panel {
      --console-accent: #68b7ff;
      position: relative;
      overflow: hidden;
      padding: 16px;
      border-left: 2px solid color-mix(in srgb, var(--console-accent) 60%, transparent);
      background:
        linear-gradient(110deg, color-mix(in srgb, var(--console-accent) 5%, transparent), transparent 34%),
        linear-gradient(155deg, rgba(22, 26, 38, 0.97), rgba(15, 18, 27, 0.98));
    }
    .sidebar > .panel:nth-child(2) { --console-accent: #f2bf63; }
    .sidebar > .panel:nth-child(3) { --console-accent: #c28bff; }
    .sidebar > .panel:nth-child(4),
    .sidebar > .panel:nth-child(5),
    .sidebar > .panel:nth-child(6) { --console-accent: #52d8b2; }
    .sidebar > .panel:nth-child(7) { --console-accent: #ed8dc8; }
    .sidebar > .panel:nth-child(8) { --console-accent: #ff9976; }
    .panel-heading { justify-content: flex-start; margin-bottom: 15px; }
    .panel-number { color: var(--console-accent); font-size: 10px; font-weight: 800; letter-spacing: 0.08em; }
    .panel-title { color: #d7dceb; font-size: 10px; font-weight: 760; letter-spacing: 0.12em; }
    .track-row { display: flex; align-items: center; gap: 11px; min-width: 0; }
    .track-art {
      width: 42px;
      height: 42px;
      flex: 0 0 auto;
      display: flex;
      align-items: center;
      justify-content: center;
      gap: 3px;
      border: 1px solid rgba(115, 239, 211, 0.14);
      border-radius: 11px;
      background: linear-gradient(145deg, rgba(115, 239, 211, 0.16), rgba(101, 81, 160, 0.13));
    }
    .track-art span { width: 2px; border-radius: 2px; background: #8debd9; opacity: 0.85; }
    .track-art span:nth-child(1), .track-art span:nth-child(5) { height: 9px; }
    .track-art span:nth-child(2), .track-art span:nth-child(4) { height: 17px; }
    .track-art span:nth-child(3) { height: 23px; }
    .track-copy { min-width: 0; }
    #track-name { overflow: hidden; color: #eef1f7; font-size: 12px; font-weight: 620; text-overflow: ellipsis; white-space: nowrap; }
    #track-meta { margin-top: 5px; color: var(--muted); font-size: 10px; }
    #audio-file { display: none; }
    .choose-button {
      width: 100%;
      min-height: 38px;
      display: flex;
      align-items: center;
      justify-content: center;
      gap: 8px;
      margin-top: 14px;
      border: 1px solid rgba(115, 239, 211, 0.28);
      border-radius: 9px;
      background: rgba(67, 160, 143, 0.12);
      color: #a9f3e4;
      cursor: pointer;
      font-size: 11px;
      font-weight: 700;
      transition: background 150ms ease, border-color 150ms ease;
    }
    .choose-button:hover { border-color: rgba(115, 239, 211, 0.55); background: rgba(67, 160, 143, 0.2); }
    .choose-button svg { width: 15px; height: 15px; }
    #audio { display: none; }

    .transport { display: flex; align-items: center; gap: 11px; margin-top: 17px; }
    #play-toggle {
      width: 38px;
      height: 38px;
      flex: 0 0 auto;
      display: grid;
      place-items: center;
      border: 0;
      border-radius: 50%;
      background: var(--mint);
      color: #07120f;
      cursor: pointer;
      transition: transform 150ms ease, opacity 150ms ease;
    }
    #play-toggle:hover:not(:disabled) { transform: scale(1.05); }
    #play-toggle:disabled { cursor: not-allowed; opacity: 0.38; }
    #play-toggle svg { width: 16px; height: 16px; fill: currentColor; }
    .transport-main { min-width: 0; flex: 1; }
    input[type="range"] { accent-color: var(--mint); cursor: pointer; }
    #seek { width: 100%; height: 4px; display: block; margin: 3px 0 9px; }
    #seek:disabled { cursor: default; opacity: 0.45; }
    .time-labels, .volume-row { display: flex; align-items: center; justify-content: space-between; color: #929cb0; font-size: 9px; font-variant-numeric: tabular-nums; }
    .volume-row { justify-content: flex-start; gap: 9px; margin-top: 12px; color: #a9b3c6; }
    #volume { width: 100%; height: 4px; }
    #status { min-height: 14px; margin-top: 11px; color: #8792a6; font-size: 10px; line-height: 1.45; }
    #status.error { color: #ff9a9a; }

    .meter-list { display: grid; gap: 13px; }
    .meter-row { display: grid; grid-template-columns: 39px minmax(0, 1fr) 34px; align-items: center; gap: 9px; }
    .meter-name { color: #a5afc2; font-size: 9px; font-weight: 750; letter-spacing: 0.1em; }
    .meter-track { height: 5px; overflow: hidden; border-radius: 99px; background: #272d3b; }
    .meter-fill { width: 0; height: 100%; border-radius: inherit; background: linear-gradient(90deg, #51c9af, #9cf4db); transition: width 80ms linear; }
    .meter-row:nth-child(2) .meter-fill { background: linear-gradient(90deg, #7384e8, #a4a9ff); }
    .meter-row:nth-child(3) .meter-fill { background: linear-gradient(90deg, #dc7ac4, #ffb6d8); }
    .meter-value { color: #d5dbea; font-size: 9px; text-align: right; font-variant-numeric: tabular-nums; }

    .palette-list { display: flex; gap: 8px; }
    .palette-button {
      min-width: 0;
      flex: 1;
      display: grid;
      justify-items: center;
      gap: 7px;
      padding: 8px 4px;
      border: 1px solid var(--line);
      border-radius: 9px;
      background: rgba(255, 255, 255, 0.015);
      color: #aeb7c9;
      cursor: pointer;
      font-size: 9px;
      transition: border-color 150ms ease, background 150ms ease;
    }
    .palette-button[aria-pressed="true"] { border-color: rgba(115, 239, 211, 0.55); background: rgba(115, 239, 211, 0.07); color: #e8fbf6; }
    .swatch { width: 25px; height: 7px; border-radius: 99px; }
    [data-palette="aurora"] .swatch { background: linear-gradient(90deg, #53bca7, #a8ffe5); }
    [data-palette="ember"] .swatch { background: linear-gradient(90deg, #ee8558, #ffd178); }
    [data-palette="violet"] .swatch { background: linear-gradient(90deg, #8374eb, #e28be5); }
    .response-control { margin-top: 16px; }
    .master-control { padding-top: 13px; border-top: 1px solid rgba(179, 192, 220, 0.1); }
    #master-intensity { width: 100%; accent-color: #ffb86b; }
    .response-label { display: flex; align-items: center; justify-content: space-between; margin-bottom: 9px; color: #aab4c7; font-size: 10px; }
    #sensitivity-value { color: #e2e8f4; font-variant-numeric: tabular-nums; }
    #sensitivity { width: 100%; }
    .response-hint { margin-top: 7px; color: #7f899d; font-size: 9px; line-height: 1.45; }
    .bottom-note { display: flex; justify-content: space-between; gap: 12px; padding: 15px 3px 0; color: #687286; font-size: 9px; letter-spacing: 0.04em; }
    .fullscreen-button {
      width: 32px;
      height: 30px;
      display: grid;
      place-items: center;
      border: 1px solid var(--line);
      border-radius: 8px;
      background: rgba(255, 255, 255, 0.025);
      color: #b7c1d3;
      cursor: pointer;
    }
    .fullscreen-button:hover { border-color: rgba(115, 239, 211, 0.4); color: var(--mint); }
    .fullscreen-button svg { width: 14px; height: 14px; fill: none; stroke: currentColor; stroke-width: 1.7; }

    body.screen-mode {
      width: 100vw;
      height: 100vh;
      min-width: 0;
      min-height: 0;
      overflow: hidden;
      background: #080a11;
    }
    body.screen-mode .app-shell {
      width: 100%;
      height: 100%;
      max-width: none;
      margin: 0;
      padding: 0;
    }
    body.screen-mode .topbar,
    body.screen-mode .graph-panel,
    body.screen-mode .canvas-heading,
    body.screen-mode .canvas-footer,
    body.screen-mode .sidebar,
    body.screen-mode .bottom-note {
      display: none !important;
    }
    body.screen-mode .workspace {
      display: block;
      width: 100%;
      height: 100%;
      margin: 0;
    }
    body.screen-mode .canvas-panel {
      width: 100%;
      height: 100%;
      padding: 0;
      border: 0;
      border-radius: 0;
      background: transparent;
      box-shadow: none;
    }
    body.screen-mode #stage {
      position: fixed;
      z-index: 0;
      inset: 0;
      width: 100vw;
      height: 100vh;
      height: 100dvh;
      margin: 0;
      aspect-ratio: auto;
      border: 0;
      border-radius: 0;
      background: #080a11;
    }
    body.screen-mode #stage::after,
    body.screen-mode .stage-label,
    body.screen-mode .stage-crosshair {
      display: none !important;
    }

    @media (max-width: 900px) {
      .app-shell { padding: 17px; }
      .workspace { grid-template-columns: minmax(0, 1fr) 285px; gap: 12px; }
      .canvas-panel { padding: 13px; }
      .panel { padding: 13px; }
    }
    @media (max-width: 720px) {
      .app-shell { padding: 14px; }
      .topbar { margin-bottom: 14px; }
      .graph-toolbar-hint { display: none; }
      .graph-toolbar { padding: 0 10px; }
      .graph-toolbar-actions { gap: 6px; }
      .workspace { grid-template-columns: 1fr; }
      .sidebar { grid-template-columns: repeat(auto-fit, minmax(240px, 1fr)); }
      #stage { aspect-ratio: 1.08; }
      .canvas-footer { flex-wrap: wrap; }
      .mode-pill { display: none; }
    }
    @media (max-width: 420px) {
      .app-shell { padding: 10px; }
      .canvas-panel { padding: 10px; }
      .canvas-heading h1 { font-size: 16px; }
      .curve-count { padding: 6px 7px; font-size: 8px; }
      #stage { aspect-ratio: 0.95; }
    }
  </style>
</head>
<body)HTML"
        << (screen_mode ? " class=\"screen-mode\"" : "")
        << R"HTML(>
  <div class="app-shell">
    <header class="topbar">
      <div class="brand">
        <div class="brand-mark" aria-hidden="true">
          <svg viewBox="0 0 24 24"><path d="M4 13h3l2.2-7L13 19l2.2-6H20" fill="none" stroke="currentColor" stroke-linecap="round" stroke-linejoin="round" stroke-width="1.8"/></svg>
        </div>
        <div>
          <div class="brand-name">PATTERNSURFACE</div>
          <div class="brand-caption">Audio-reactive lighting desk</div>
        </div>
      </div>
      <div class="topbar-right">
        <button id="open-screen" type="button">Open Screen</button>
        <div class="mode-pill">LIVE LIGHTING DESK / SIGNAL FLOW</div>
        <div class="ready-pill" id="play-state"><span class="ready-dot"></span><span id="play-state-label">READY</span></div>
      </div>
    </header>

    <section class="graph-panel" aria-label="Audio visualizer node graph">
      <div class="graph-toolbar">
        <div><span class="graph-toolbar-title">Signal Flow</span><span class="graph-toolbar-hint">Music signals → patterns → geometry → render</span></div>
        <div class="graph-toolbar-actions">
          <span id="graph-status" class="ready">4 connections · ready</span>
          <select id="add-node-type" aria-label="Block to add">
            <option value="feature-select">Feature → Scalar</option>
            <option value="signal-source">Internal Signal</option>
            <option value="scalar-math">Scalar Math</option>
            <option value="vector-compose">Vector Compose</option>
            <option value="vector-math">Vector Math</option>
          </select>
          <button id="add-node" type="button">+ Block</button>
          <button id="reset-layout" type="button">Reset</button>
          <button id="run-graph" type="button">Pause graph</button>
        </div>
      </div>
      <div class="graph-legend" aria-label="Graph node families">
        <span class="graph-legend-item" style="--domain-color:#68b7ff"><span></span>Music / continuous-time features</span>
        <span class="graph-legend-item" style="--domain-color:#f2bf63"><span></span>Signals / scalar + vector</span>
        <span class="graph-legend-item" style="--domain-color:#c28bff"><span></span>Patterns / solvers</span>
        <span class="graph-legend-item" style="--domain-color:#52d8b2"><span></span>Geometry / topology</span>
        <span class="graph-legend-item" style="--domain-color:#ff907a"><span></span>Render output</span>
      </div>
      <div class="graph-scroll">
        <div id="node-graph">
          <svg id="graph-wires" viewBox="0 0 1050 440" aria-hidden="true">
            <defs><marker id="graph-arrow" markerWidth="8" markerHeight="8" refX="6" refY="4" orient="auto"><path d="M0,0 L8,4 L0,8 Z" fill="#63b6a4"/></marker></defs>
          </svg>
          <article class="graph-node selected" id="graph-source" data-node-type="audio-source" data-domain="music" data-inspector="source" draggable="true" tabindex="0" role="group" aria-label="Audio source node" aria-current="true">
            <header class="graph-node-head"><span class="graph-node-number">01</span><span class="graph-node-name">Audio Source</span><span class="graph-node-type">INPUT</span></header>
            <div class="graph-node-body">Local audio file<div class="graph-node-detail" id="graph-track-name">No track selected</div></div>
            <button class="graph-port output" id="port-source-out" type="button" data-port="source-out" data-port-name="audio" data-direction="output" data-type="audio" data-side="right" aria-label="Audio output"></button>
          </article>
          <article class="graph-node" id="graph-analysis" data-node-type="audio-analysis" data-domain="music" data-inspector="analysis" draggable="true" tabindex="0" role="group" aria-label="Audio analysis node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">02</span><span class="graph-node-name">Audio Analysis</span><span class="graph-node-type">ANALYZE</span></header>
            <div class="graph-node-body">Envelope + frequency bands<div class="graph-node-detail">Bass · Mids · Treble</div></div>
            <button class="graph-port input" id="port-analysis-in" type="button" data-port="analysis-in" data-port-name="audio" data-direction="input" data-type="audio" data-side="left" aria-label="Audio input"></button>
            <button class="graph-port output" id="port-analysis-out" type="button" data-port="analysis-out" data-port-name="features" data-direction="output" data-type="features" data-side="right" aria-label="Feature output"></button>
          </article>
          <article class="graph-node" id="graph-mapping" data-node-type="feature-map" data-domain="music" data-inspector="mapping" draggable="true" tabindex="0" role="group" aria-label="Feature mapping node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">03</span><span class="graph-node-name">Feature Map</span><span class="graph-node-type">CONTROL</span></header>
            <div class="graph-node-body">Audio to visual controls<div class="graph-node-detail">Motion + palette</div></div>
            <button class="graph-port input" id="port-mapping-in" type="button" data-port="mapping-in" data-port-name="features" data-direction="input" data-type="features" data-side="left" aria-label="Feature input"></button>
            <button class="graph-port output bottom" id="port-mapping-out" type="button" data-port="mapping-out" data-port-name="controls" data-direction="output" data-type="controls" data-side="bottom" aria-label="Control output"></button>
          </article>
          <article class="graph-node" id="graph-feature-select" data-node-type="feature-select" data-domain="music" data-inspector="feature-select" draggable="true" tabindex="0" role="group" aria-label="Scalar feature node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">04</span><span class="graph-node-name">Feature → Scalar</span><span class="graph-node-type">SIGNAL</span></header>
            <div class="graph-node-body">Select one audio-analysis channel
              <div class="graph-control"><select id="feature-channel" data-control="channel" aria-label="Audio feature channel"><option value="bass" selected>Bass energy</option><option value="mids">Mid energy</option><option value="highs">Treble energy</option><option value="amplitude">Amplitude</option></select></div>
              <div class="graph-control-label"><span>Scalar output</span><span class="graph-control-value" id="feature-scalar-value">0.00</span></div>
            </div>
            <button class="graph-port input" id="port-feature-in" type="button" data-port="feature-in" data-port-name="features" data-direction="input" data-type="features" data-side="left" aria-label="Feature vector input"></button>
            <button class="graph-port output" id="port-feature-out" type="button" data-port="feature-out" data-port-name="value" data-direction="output" data-type="scalar" data-side="right" aria-label="Scalar feature output"></button>
          </article>
          <article class="graph-node" id="graph-signal" data-node-type="signal-source" data-domain="signal" data-inspector="signal" draggable="true" tabindex="0" role="group" aria-label="Internal signal node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">05</span><span class="graph-node-name">Internal Signal</span><span class="graph-node-type">SOURCE</span></header>
            <div class="graph-node-body">Clock, oscillator, or constant
              <div class="graph-control"><select id="signal-kind" data-control="kind" aria-label="Internal signal type"><option value="constant" selected>Constant</option><option value="sine">Sine oscillator</option><option value="time">Time ramp</option></select></div>
              <div class="graph-control"><div class="graph-control-label"><span>Value / rate</span><span class="graph-control-value" id="signal-value-label">0.50</span></div><input id="signal-value" data-control="value" type="range" min="0" max="1" step="0.01" value="0.5" aria-label="Signal value"></div>
              <div class="graph-control"><div class="graph-control-label"><span>Frequency</span><span class="graph-control-value" id="signal-frequency-label">0.5 Hz</span></div><input id="signal-frequency" data-control="frequency" type="range" min="0.1" max="4" step="0.1" value="0.5" aria-label="Signal frequency"></div>
            </div>
            <button class="graph-port output" id="port-signal-out" type="button" data-port="signal-out" data-port-name="value" data-direction="output" data-type="scalar" data-side="right" aria-label="Scalar signal output"></button>
          </article>
          <article class="graph-node" id="graph-scalar-math" data-node-type="scalar-math" data-domain="signal" data-inspector="scalar-math" draggable="true" tabindex="0" role="group" aria-label="Scalar math node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">06</span><span class="graph-node-name">Scalar Math</span><span class="graph-node-type">MATH</span></header>
            <div class="graph-node-body">Combine two scalar inputs
              <div class="graph-control"><select id="scalar-operation" data-control="operation" aria-label="Scalar operation"><option value="add" selected>Add</option><option value="multiply">Multiply</option><option value="subtract">Subtract</option><option value="divide">Divide</option><option value="power">Power</option><option value="min">Minimum</option><option value="max">Maximum</option><option value="abs">Absolute</option><option value="sin">Sine</option><option value="cos">Cosine</option><option value="sqrt">Square root</option><option value="clamp01">Clamp 0–1</option></select></div>
              <div class="graph-control-label"><span>Output</span><span class="graph-control-value" id="scalar-result">0.25</span></div>
              <div class="graph-control-label"><span id="scalar-diagnostic">Valid scalar</span></div>
            </div>
            <button class="graph-port input" id="port-math-a" type="button" data-port="math-a" data-port-name="a" data-direction="input" data-type="scalar" data-side="left" aria-label="Scalar A input"></button>
            <button class="graph-port input" id="port-math-b" type="button" data-port="math-b" data-port-name="b" data-direction="input" data-type="scalar" data-side="left" aria-label="Scalar B input"></button>
            <button class="graph-port output" id="port-math-out" type="button" data-port="math-out" data-port-name="value" data-direction="output" data-type="scalar" data-side="right" aria-label="Scalar math output"></button>
          </article>
          <article class="graph-node" id="graph-vector-compose" data-node-type="vector-compose" data-domain="signal" data-inspector="vector-compose" draggable="true" tabindex="0" role="group" aria-label="Vector compose node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">07</span><span class="graph-node-name">Vector Compose</span><span class="graph-node-type">VECTOR</span></header>
            <div class="graph-node-body">Build a 2D control vector
              <div class="graph-control-label"><span>X / Y</span><span class="graph-control-value" id="vector-result">0.00, 0.00</span></div>
            </div>
            <button class="graph-port input" id="port-vector-x" type="button" data-port="vector-x" data-port-name="x" data-direction="input" data-type="scalar" data-side="left" aria-label="Vector X scalar input"></button>
            <button class="graph-port input" id="port-vector-y" type="button" data-port="vector-y" data-port-name="y" data-direction="input" data-type="scalar" data-side="left" aria-label="Vector Y scalar input"></button>
            <button class="graph-port output" id="port-vector-compose-out" type="button" data-port="vector-compose-out" data-port-name="value" data-direction="output" data-type="vector" data-side="right" aria-label="Vector output"></button>
          </article>
          <article class="graph-node" id="graph-geometry" data-node-type="surface-geometry" data-domain="geometry" data-inspector="geometry" draggable="true" tabindex="0" role="group" aria-label="Surface geometry node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">08</span><span class="graph-node-name">Surface Geometry</span><span class="graph-node-type">DOMAIN</span></header>
            <div class="graph-node-body">Plane, cylinder, sphere, torus, polyhedron<div class="graph-node-detail" id="surface-size-summary">Parameterized · size factor 1.00</div></div>
            <button class="graph-port input" id="port-geometry-size" type="button" data-port="geometry-size" data-port-name="size" data-direction="input" data-type="scalar" data-side="left" aria-label="Surface size parameter"></button>
            <button class="graph-port output" id="port-geometry-out" type="button" data-port="geometry-out" data-port-name="domain" data-direction="output" data-type="geometry" data-side="right" aria-label="Geometry output"></button>
            <button class="graph-port output bottom" id="port-surface-out" type="button" data-port="surface-out" data-port-name="surface" data-direction="output" data-type="surface" data-side="bottom" aria-label="Surface output"></button>
          </article>
          <article class="graph-node" id="graph-geometry-transform" data-node-type="geometry-transform" data-domain="geometry" data-inspector="geometry" draggable="true" tabindex="0" role="group" aria-label="Geometry transform node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">09</span><span class="graph-node-name">Geometry Transform</span><span class="graph-node-type">TRANSFORM</span></header>
            <div class="graph-node-body">Signal-driven projected scale<div class="graph-node-detail">Input: surface + scalar</div></div>
            <button class="graph-port input" id="port-geometry-transform-in" type="button" data-port="geometry-transform-in" data-port-name="surface" data-direction="input" data-type="surface" data-side="left" aria-label="Surface input"></button>
            <button class="graph-port input" id="port-geometry-transform-scale" type="button" data-port="geometry-transform-scale" data-port-name="scale" data-direction="input" data-type="scalar" data-side="top" aria-label="Geometry scale input"></button>
            <button class="graph-port output" id="port-geometry-transform-out" type="button" data-port="geometry-transform-out" data-port-name="surface" data-direction="output" data-type="surface" data-side="right" aria-label="Transformed surface output"></button>
          </article>
          <article class="graph-node" id="graph-partition" data-node-type="partition" data-domain="geometry" data-inspector="partition" draggable="true" tabindex="0" role="group" aria-label="Partition geometry node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">10</span><span class="graph-node-name">Partition</span><span class="graph-node-type">REGIONS</span></header>
            <div class="graph-node-body">Shared-edge regions<div class="graph-node-detail" id="region-summary">2 regions · 1 shared edge</div></div>
            <button class="graph-port input" id="port-partition-in" type="button" data-port="partition-in" data-port-name="domain" data-direction="input" data-type="geometry" data-side="left" aria-label="Domain input"></button>
            <button class="graph-port output" id="port-partition-out" type="button" data-port="partition-out" data-port-name="topology" data-direction="output" data-type="partition" data-side="right" aria-label="Partition output"></button>
          </article>
          <article class="graph-node" id="graph-coordinate-map" data-node-type="coordinate-map" data-domain="geometry" data-inspector="coordinate-map" draggable="true" tabindex="0" role="group" aria-label="Coordinate map node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">11</span><span class="graph-node-name">Coordinate Map</span><span class="graph-node-type">TRANSFORM</span></header>
            <div class="graph-node-body">Identity or affine derived coordinates<div class="graph-node-detail" id="coordinate-map-summary">Affine shear · invertible</div></div>
            <button class="graph-port input" id="port-coordinate-in" type="button" data-port="coordinate-in" data-port-name="topology" data-direction="input" data-type="partition" data-side="left" aria-label="Partition input"></button>
            <button class="graph-port output" id="port-coordinate-out" type="button" data-port="coordinate-out" data-port-name="coordinates" data-direction="output" data-type="coordinates" data-side="right" aria-label="Mapped coordinates output"></button>
          </article>
          <article class="graph-node" id="graph-boundary" data-node-type="boundary-evaluation" data-domain="geometry" data-inspector="boundary" draggable="true" tabindex="0" role="group" aria-label="Boundary policies node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">12</span><span class="graph-node-name">Boundary Policies</span><span class="graph-node-type">CONSTRAINT</span></header>
            <div class="graph-node-body">Interface compatibility<div class="graph-node-detail" id="boundary-summary">)HTML"
        << escape_html(assets.boundary_status.empty()
                  ? "Paired endpoint evaluation"
                  : assets.boundary_status)
        << R"HTML(</div></div>
            <button class="graph-port input" id="port-boundary-in" type="button" data-port="boundary-in" data-port-name="topology" data-direction="input" data-type="partition" data-side="left" aria-label="Partition input"></button>
          </article>
          <article class="graph-node" id="graph-vector" data-node-type="vector-field" data-inspector="vector" data-identity-count=")HTML"
        << rendered.value()
        << R"HTML(" data-affine-count=")HTML"
        << affine_rendered.value()
        << R"HTML(" data-domain="pattern" draggable="true" tabindex="0" role="group" aria-label="Vector field node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">13</span><span class="graph-node-name">Vector Field</span><span class="graph-node-type">CURVES</span></header>
            <div class="graph-node-body">Existing parameter-space curves<div class="graph-node-detail">)HTML"
        << rendered.value()
        << R"HTML( curves · warped flow</div></div>
            <button class="graph-port input" id="port-vector-geometry" type="button" data-port="vector-geometry" data-port-name="coordinates" data-direction="input" data-type="coordinates" data-side="left" aria-label="Coordinate map input"></button>
            <button class="graph-port input" id="port-vector-control" type="button" data-port="vector-control" data-port-name="controls" data-direction="input" data-type="controls" data-side="bottom" aria-label="Control input"></button>
            <button class="graph-port input" id="port-vector-motion" type="button" data-port="vector-motion" data-port-name="motion" data-direction="input" data-type="scalar" data-side="top" aria-label="Motion scalar input"></button>
            <button class="graph-port input" id="port-vector-hue" type="button" data-port="vector-hue" data-port-name="hue" data-direction="input" data-type="scalar" data-side="top" aria-label="Color scalar input"></button>
            <button class="graph-port input" id="port-vector-scale" type="button" data-port="vector-scale" data-port-name="scale" data-direction="input" data-type="scalar" data-side="bottom" aria-label="Scale scalar input"></button>
            <button class="graph-port output" id="port-vector-out" type="button" data-port="vector-out" data-port-name="curves" data-direction="output" data-type="curves" data-side="right" aria-label="Curve output"></button>
          </article>
          <article class="graph-node" id="graph-gray-scott" data-node-type="gray-scott" data-domain="pattern" data-inspector="gray-scott" draggable="true" tabindex="0" role="group" aria-label="Gray Scott PDE node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">14</span><span class="graph-node-name">Gray-Scott PDE</span><span class="graph-node-type">REACTION</span></header>
            <div class="graph-node-body">Gray-Scott · explicit Euler<div class="graph-node-detail">Audio-wired F/K coefficient presets</div></div>
            <button class="graph-port input" id="port-pde-geometry" type="button" data-port="pde-geometry" data-port-name="domain" data-direction="input" data-type="geometry" data-side="left" aria-label="Domain input"></button>
            <button class="graph-port input" id="port-pde-control" type="button" data-port="pde-control" data-port-name="controls" data-direction="input" data-type="controls" data-side="bottom" aria-label="Control input"></button>
            <button class="graph-port input" id="port-pde-rate" type="button" data-port="pde-rate" data-port-name="rate" data-direction="input" data-type="scalar" data-side="top" aria-label="Scalar playback-rate input"></button>
            <button class="graph-port input" id="port-pde-feed" type="button" data-port="pde-feed" data-port-name="feed" data-direction="input" data-type="scalar" data-side="left" aria-label="Feed coefficient input"></button>
            <button class="graph-port input" id="port-pde-kill" type="button" data-port="pde-kill" data-port-name="kill" data-direction="input" data-type="scalar" data-side="left" aria-label="Kill coefficient input"></button>
            <button class="graph-port output" id="port-pde-out" type="button" data-port="pde-out" data-port-name="field" data-direction="output" data-type="field" data-side="right" aria-label="Field output"></button>
          </article>
          <article class="graph-node" id="graph-automata" data-node-type="life-like" data-domain="pattern" data-inspector="automata" draggable="true" tabindex="0" role="group" aria-label="Life-like cellular automaton node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">15</span><span class="graph-node-name">Life-like CA</span><span class="graph-node-type">DISCRETE</span></header>
            <div class="graph-node-body">Synchronous Moore neighborhood<div class="graph-node-detail">B3/S23 · rectangular lattice</div></div>
            <button class="graph-port input" id="port-ca-geometry" type="button" data-port="ca-geometry" data-port-name="domain" data-direction="input" data-type="geometry" data-side="left" aria-label="Domain input"></button>
            <button class="graph-port input" id="port-ca-control" type="button" data-port="ca-control" data-port-name="controls" data-direction="input" data-type="controls" data-side="bottom" aria-label="Control input"></button>
            <button class="graph-port input" id="port-ca-rate" type="button" data-port="ca-rate" data-port-name="rate" data-direction="input" data-type="scalar" data-side="top" aria-label="Scalar generation-rate input"></button>
            <button class="graph-port output" id="port-ca-out" type="button" data-port="ca-out" data-port-name="cells" data-direction="output" data-type="cells" data-side="right" aria-label="Cell output"></button>
          </article>
          <article class="graph-node" id="graph-preview" data-node-type="preview" data-domain="render" data-inspector="preview" draggable="true" tabindex="0" role="group" aria-label="Preview node" aria-current="false">
            <header class="graph-node-head"><span class="graph-node-number">16</span><span class="graph-node-name">Preview</span><span class="graph-node-type">OUTPUT</span></header>
            <div class="graph-node-body">Live SVG canvas<div class="graph-node-detail">Parameter space · 2D</div></div>
            <button class="graph-port input" id="port-preview-curves" type="button" data-port="preview-curves" data-port-name="curves" data-direction="input" data-type="curves" data-side="left" aria-label="Curve input"></button>
            <button class="graph-port input" id="port-preview-field" type="button" data-port="preview-field" data-port-name="field" data-direction="input" data-type="field" data-side="left" aria-label="PDE field input"></button>
            <button class="graph-port input" id="port-preview-cells" type="button" data-port="preview-cells" data-port-name="cells" data-direction="input" data-type="cells" data-side="left" aria-label="Automata input"></button>
            <button class="graph-port input" id="port-preview-surface" type="button" data-port="preview-surface" data-port-name="surface" data-direction="input" data-type="surface" data-side="bottom" aria-label="Surface input"></button>
            <button class="graph-port input" id="port-preview-offset" type="button" data-port="preview-offset" data-port-name="offset" data-direction="input" data-type="vector" data-side="bottom" aria-label="Vector transform input"></button>
          </article>
        </div>
      </div>
      <div class="graph-help" id="graph-help">Add reusable signal/math blocks. Connect matching port types; cycles are rejected. Drag headers to arrange; click a wire to disconnect.</div>
    </section>

    <main class="workspace">
      <section class="canvas-panel" data-inspector-panel="preview vector" aria-label="Visual preview">
        <div class="canvas-heading">
          <div>
            <div class="eyebrow">Live canvas</div>
            <h1>Contour field</h1>
          </div>
          <div class="topbar-right">
            <span class="curve-count" id="curve-count">)HTML"
        << rendered.value()
        << R"HTML( CURVES</span>
            <button class="tool-button view-button" id="parameter-view" type="button" aria-pressed="true">2D</button>
            <button class="tool-button view-button" id="surface-view" type="button" aria-pressed="false">3D</button>
            <button class="fullscreen-button" id="fullscreen" type="button" aria-label="Toggle fullscreen" title="Toggle fullscreen">
              <svg viewBox="0 0 20 20"><path d="M7 3H3v4M13 3h4v4M17 13v4h-4M7 17H3v-4M3 7l5-4M17 7l-4-4M17 13l-4 4M3 13l4 4"/></svg>
            </button>
          </div>
        </div>
        <div id="stage">
          <div class="stage-label" id="stage-view-label">PARAMETER SPACE <span aria-hidden="true">/</span> VECTOR FIELD</div>
)HTML"
        ;
    write_svg_document(document, svg.str(), "parameter-svg", false);
    write_svg_document(document, affine_svg.str(), "affine-parameter-svg", true);
    document << '\n';
    write_parameter_layers(document, assets, domain);
    write_surface_svg(
        document, assets.plane_surface, "surface-plane-svg", "plane", "identity");
    write_surface_svg(
        document, assets.cylinder_surface, "surface-cylinder-svg", "cylinder", "identity");
    write_surface_svg(
        document, assets.sphere_surface, "surface-sphere-svg", "sphere", "identity");
    write_surface_svg(
        document, assets.torus_surface, "surface-torus-svg", "torus", "identity");
    write_surface_svg(
        document, assets.polyhedron_surface, "surface-polyhedron-svg", "polyhedron", "identity");
    write_surface_svg(
        document, assets.affine_plane_surface, "affine-surface-plane-svg", "plane", "affine");
    write_surface_svg(
        document, assets.affine_cylinder_surface, "affine-surface-cylinder-svg", "cylinder", "affine");
    write_surface_svg(
        document, assets.affine_sphere_surface, "affine-surface-sphere-svg", "sphere", "affine");
    write_surface_svg(
        document, assets.affine_torus_surface, "affine-surface-torus-svg", "torus", "affine");
    write_surface_svg(
        document, assets.affine_polyhedron_surface, "affine-surface-polyhedron-svg", "polyhedron", "affine");
    document
        << R"HTML(          <div class="screen-connection" id="screen-connection" role="status">Connecting to control desk...</div>
          <div class="stage-crosshair">AUDIO-REACTIVE GEOMETRY</div>
        </div>
        <div class="canvas-footer">
          <span>Partitioned curves, reaction-diffusion, and cellular patterns.</span>
          <span>LOCAL RENDER</span>
        </div>
      </section>

      <aside class="sidebar" aria-label="Visualizer controls">
        <section class="panel" data-inspector-panel="source">
          <div class="panel-heading"><span class="panel-number">01</span><span class="panel-title">AUDIO SOURCE</span></div>
          <div class="track-row">
            <div class="track-art" aria-hidden="true"><span></span><span></span><span></span><span></span><span></span></div>
            <div class="track-copy">
              <div id="track-name">No track selected</div>
              <div id="track-meta">Choose an audio file to begin</div>
            </div>
          </div>
          <input id="audio-file" type="file" accept="audio/*">
          <button class="choose-button" id="choose-track" type="button">
            <svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-linecap="round" stroke-width="1.6"><path d="M10 3v14M3 10h14"/></svg>
            Choose audio file
          </button>
          <audio id="audio" preload="metadata"></audio>
          <div class="transport">
            <button id="play-toggle" type="button" aria-label="Play" disabled>
              <svg id="play-icon" viewBox="0 0 20 20"><path d="M6 3.8v12.4c0 .7.8 1.1 1.4.7l9-6.2a.9.9 0 0 0 0-1.4l-9-6.2c-.6-.4-1.4 0-1.4.7Z"/></svg>
              <svg id="pause-icon" viewBox="0 0 20 20" hidden><path d="M5 4h3.5v12H5zM11.5 4H15v12h-3.5z"/></svg>
            </button>
            <div class="transport-main">
              <input id="seek" type="range" min="0" max="1000" value="0" aria-label="Seek audio" disabled>
              <div class="time-labels"><span id="current-time">0:00</span><span id="duration">--:--</span></div>
            </div>
          </div>
          <div class="volume-row"><span>VOL</span><input id="volume" type="range" min="0" max="1" step="0.01" value="0.82" aria-label="Volume"></div>
          <div id="status" role="status" aria-live="polite">Audio stays on your device. Choose a track to start.</div>
        </section>

        <section class="panel" data-inspector-panel="analysis">
          <div class="panel-heading"><span class="panel-number">02</span><span class="panel-title">AUDIO RESPONSE</span></div>
          <div class="meter-list">
            <div class="meter-row"><span class="meter-name">BASS</span><div class="meter-track"><div class="meter-fill" id="bass-meter"></div></div><span class="meter-value" id="bass-value">0.00</span></div>
            <div class="meter-row"><span class="meter-name">MIDS</span><div class="meter-track"><div class="meter-fill" id="mids-meter"></div></div><span class="meter-value" id="mids-value">0.00</span></div>
            <div class="meter-row"><span class="meter-name">TREBLE</span><div class="meter-track"><div class="meter-fill" id="highs-meter"></div></div><span class="meter-value" id="highs-value">0.00</span></div>
          </div>
        </section>

        <section class="panel" data-inspector-panel="mapping">
          <div class="panel-heading"><span class="panel-number">03</span><span class="panel-title">FIXTURE / VISUAL OUTPUT</span></div>
          <div class="palette-list" role="group" aria-label="Color palette">
            <button class="palette-button" type="button" data-palette="aurora" aria-pressed="true"><span class="swatch"></span><span>Aurora</span></button>
            <button class="palette-button" type="button" data-palette="ember" aria-pressed="false"><span class="swatch"></span><span>Ember</span></button>
            <button class="palette-button" type="button" data-palette="violet" aria-pressed="false"><span class="swatch"></span><span>Violet</span></button>
          </div>
          <div class="response-control">
            <div class="response-label"><label for="sensitivity">Motion sensitivity</label><span id="sensitivity-value">1.0x</span></div>
            <input id="sensitivity" type="range" min="0.4" max="1.8" step="0.1" value="1" aria-label="Motion sensitivity">
            <div class="response-hint">Bass shifts the field; energy and higher frequencies shape its movement and color.</div>
          </div>
          <div class="response-control master-control">
            <div class="response-label"><label for="master-intensity">Master intensity</label><span id="master-intensity-value">100%</span></div>
            <input id="master-intensity" type="range" min="0" max="1" step="0.01" value="1" aria-label="Master output intensity">
          </div>
        </section>

        <section class="panel" data-inspector-panel="geometry partition">
          <div class="panel-heading"><span class="panel-number">04</span><span class="panel-title">SURFACE &amp; PARTITION</span></div>
          <div class="response-label"><label for="surface-kind">Surface patch</label></div>
          <select id="surface-kind" aria-label="Surface patch">
            <option value="plane">Plane</option>
            <option value="cylinder" selected>Cylinder</option>
            <option value="sphere">Sphere</option>
            <option value="torus">Torus</option>
            <option value="polyhedron">Octahedron mesh</option>
          </select>
          <div class="node-detail-row"><span>Surface size factor</span><span id="surface-size-value">1.00</span></div>
          <div class="layer-controls">
            <button class="node-action" id="partition-toggle" type="button" aria-pressed="true">Show region edges</button>
            <span class="node-detail-row" id="partition-info">2 regions · 1 shared interface</span>
          </div>
        </section>

        <section class="panel" data-inspector-panel="coordinate-map">
          <div class="panel-heading"><span class="panel-number">05</span><span class="panel-title">COORDINATE MAP</span></div>
          <div class="response-label"><label for="coordinate-map-kind">Derived coordinates</label></div>
          <select id="coordinate-map-kind" aria-label="Coordinate mapping">
            <option value="identity">Identity (u, v)</option>
            <option value="affine" selected>Affine shear</option>
          </select>
          <div class="response-hint">The vector-field generator pulls direction vectors back through the map Jacobian.</div>
          <div class="node-detail-row" id="coordinate-map-coefficients">h = u + 0.25v · k = 0.1u + v</div>
        </section>

        <section class="panel" data-inspector-panel="boundary">
          <div class="panel-heading"><span class="panel-number">06</span><span class="panel-title">BOUNDARY DIAGNOSTICS</span></div>
          <div class="node-detail-row"><span>Endpoint continuity</span><span class="meter-value" id="endpoint-state">)HTML"
        << (assets.boundary_endpoint_satisfied ? "PASS" : "NOT CHECKED")
        << R"HTML(</span></div>
          <div class="node-detail-row"><span>Tangent alignment</span><span class="meter-value" id="tangent-state">)HTML"
        << (assets.boundary_tangent_satisfied ? "PASS" : "NOT CHECKED")
        << R"HTML(</span></div>
          <div class="response-hint" id="boundary-detail">)HTML"
        << escape_html(assets.boundary_status.empty()
                ? "Supply paired traces for evaluation. No geometry is auto-repaired."
                : assets.boundary_status)
        << R"HTML(</div>
        </section>

        <section class="panel" data-inspector-panel="gray-scott">
          <div class="panel-heading"><span class="panel-number">07</span><span class="panel-title">GRAY-SCOTT REACTION-DIFFUSION</span></div>
          <div class="node-detail-row"><span>Solver</span><span>Explicit Euler</span></div>
          <div class="node-detail-row"><span>Discretization</span><span id="pde-grid-label">Triangular mesh</span></div>
          <div class="node-detail-row"><span>U diffusion</span><span>0.16</span></div>
          <div class="node-detail-row"><span>V diffusion</span><span>0.08</span></div>
          <div class="node-detail-row"><span>Feed F</span><span id="pde-feed-value">0.035</span></div>
          <div class="node-detail-row"><span>Kill K</span><span id="pde-kill-value">0.06</span></div>
          <div class="node-detail-row"><span>Feed input signal</span><span id="pde-feed-signal">0.50</span></div>
          <div class="node-detail-row"><span>Kill input signal</span><span id="pde-kill-signal">0.50</span></div>
          <div class="response-hint">Scalar ports select the nearest precomputed F/K preset pair; each variant was run by the C++ Gray-Scott simulator.</div>
          <div class="layer-controls">
            <button class="node-action" id="pde-toggle" type="button" aria-pressed="true">Show field</button>
            <button class="node-action" id="pde-step" type="button">Step solver</button>
          </div>
          <div class="node-detail-row" id="pde-frame-status">Solver frames</div>
          <div class="response-label"><label for="pde-speed">Playback speed</label><span id="pde-speed-value">1.0x</span></div>
          <input id="pde-speed" type="range" min="0.5" max="4" step="0.5" value="1" aria-label="PDE frame playback speed">
        </section>

        <section class="panel" data-inspector-panel="automata">
          <div class="panel-heading"><span class="panel-number">08</span><span class="panel-title">LIFE-LIKE CELLULAR AUTOMATON</span></div>
          <div class="node-detail-row"><span>Rule</span><span>B3 / S23</span></div>
          <div class="node-detail-row"><span>Neighborhood</span><span>Moore · synchronous</span></div>
          <div class="node-detail-row"><span>Boundary</span><span>Closed (dead outside)</span></div>
          <div class="layer-controls">
            <button class="node-action" id="ca-toggle" type="button" aria-pressed="true">Show cells</button>
            <button class="node-action" id="ca-step" type="button">Next generation</button>
          </div>
          <div class="node-detail-row"><span>Generation</span><span id="ca-generation">0</span></div>
        </section>
      </aside>
    </main>

    <footer class="bottom-note">
      <span>PatternSurface audio visualizer prototype</span>
      <span>LOCAL AUDIO · NO UPLOAD</span>
    </footer>
  </div>

  <script>
(() => {
  const screenMode = document.body.classList.contains("screen-mode");
  const pageUrl = new URL(window.location.href);
  const screenSessionId = pageUrl.searchParams.get("screenSession")
    || `${Date.now().toString(36)}-${Math.random().toString(36).slice(2)}`;
  const fileInput = document.getElementById("audio-file");
  const chooseTrack = document.getElementById("choose-track");
  const audio = document.getElementById("audio");
  const status = document.getElementById("status");
  const identitySvg = document.getElementById("parameter-svg");
  const affineSvg = document.getElementById("affine-parameter-svg");
  let visual = identitySvg.querySelector("g");
  const playToggle = document.getElementById("play-toggle");
  const playIcon = document.getElementById("play-icon");
  const pauseIcon = document.getElementById("pause-icon");
  const seek = document.getElementById("seek");
  const currentTime = document.getElementById("current-time");
  const duration = document.getElementById("duration");
  const readyPill = document.getElementById("play-state");
  const readyLabel = document.getElementById("play-state-label");
  const sensitivity = document.getElementById("sensitivity");
  const sensitivityValue = document.getElementById("sensitivity-value");
  const masterIntensity = document.getElementById("master-intensity");
  const masterIntensityValue = document.getElementById("master-intensity-value");
  const stage = document.getElementById("stage");
  const simulationOverlay = document.getElementById("simulation-overlay");
  const grayScottFrames = [...document.querySelectorAll(".gray-scott-frame")];
  const grayScottVariants = new Map();
  grayScottFrames.forEach((frame) => {
    const key = Number(frame.dataset.variant);
    if (!grayScottVariants.has(key)) grayScottVariants.set(key, []);
    grayScottVariants.get(key).push(frame);
  });
  const grayScottFeedPresets =
    simulationOverlay.dataset.grayScottFeedValues.split(",").map(Number);
  const grayScottKillPresets =
    simulationOverlay.dataset.grayScottKillValues.split(",").map(Number);
  const grayScottFrameCount =
    (grayScottVariants.get(0) || []).length;
  const automataFrames = [...document.querySelectorAll(".automata-frame")];
  const surfaceViews = [...document.querySelectorAll(".surface-view")];
  const coordinateMapSelect = document.getElementById("coordinate-map-kind");
  const featureChannel = document.getElementById("feature-channel");
  const signalKind = document.getElementById("signal-kind");
  const signalValue = document.getElementById("signal-value");
  const signalFrequency = document.getElementById("signal-frequency");
  const scalarOperation = document.getElementById("scalar-operation");
  let audioContext = null;
  let analyser = null;
  let waveform = null;
  let spectrum = null;
  let activeUrl = null;
  let palette = "aurora";
  let graphRunning = true;
  let pendingOutput = null;
  let draggedNode = null;
  let selectedPdeFrame = 0;
  let selectedAutomataFrame = 0;
  let simulationTime = 0;
  let automataTime = 0;
  let previousAnimationTime = performance.now();
  let audioDrive = 0;
  let latestAudioSignals = { amplitude: 0, bass: 0, mids: 0, highs: 0 };
  let scalarOutputValue = 0;
  let vectorOutputValue = { x: 0.5, y: 0.5 };
  let centerX = 0;
  let centerY = 0;
  let graphConnections = [
    { from: "port-source-out", to: "port-analysis-in" },
    { from: "port-analysis-out", to: "port-mapping-in" },
    { from: "port-analysis-out", to: "port-feature-in" },
    { from: "port-signal-out", to: "port-math-b" },
    { from: "port-feature-out", to: "port-math-a" },
    { from: "port-math-out", to: "port-vector-motion" },
    { from: "port-feature-out", to: "port-vector-hue" },
    { from: "port-feature-out", to: "port-vector-x" },
    { from: "port-signal-out", to: "port-vector-y" },
    { from: "port-vector-compose-out", to: "port-preview-offset" },
    { from: "port-signal-out", to: "port-geometry-size" },
    { from: "port-geometry-out", to: "port-partition-in" },
    { from: "port-geometry-out", to: "port-pde-geometry" },
    { from: "port-geometry-out", to: "port-ca-geometry" },
    { from: "port-surface-out", to: "port-geometry-transform-in" },
    { from: "port-signal-out", to: "port-geometry-transform-scale" },
    { from: "port-geometry-transform-out", to: "port-preview-surface" },
    { from: "port-partition-out", to: "port-boundary-in" },
    { from: "port-partition-out", to: "port-coordinate-in" },
    { from: "port-coordinate-out", to: "port-vector-geometry" },
    { from: "port-mapping-out", to: "port-vector-control" },
    { from: "port-mapping-out", to: "port-pde-control" },
    { from: "port-mapping-out", to: "port-ca-control" },
    { from: "port-math-out", to: "port-pde-rate" },
    { from: "port-math-out", to: "port-pde-feed" },
    { from: "port-signal-out", to: "port-pde-kill" },
    { from: "port-math-out", to: "port-ca-rate" },
    { from: "port-signal-out", to: "port-vector-scale" },
    { from: "port-vector-out", to: "port-preview-curves" },
    { from: "port-pde-out", to: "port-preview-field" },
    { from: "port-ca-out", to: "port-preview-cells" }
  ];
  const requiredConnections = [
    "port-source-out:port-analysis-in",
    "port-analysis-out:port-mapping-in",
    "port-geometry-out:port-partition-in",
    "port-partition-out:port-coordinate-in"
  ];
  const graphCanvas = document.getElementById("node-graph");
  const graphWires = document.getElementById("graph-wires");
  const graphStatus = document.getElementById("graph-status");
  const runGraphButton = document.getElementById("run-graph");
  const graphNodePositions = [
    "graph-source", "graph-analysis", "graph-mapping", "graph-feature-select",
    "graph-signal", "graph-scalar-math", "graph-vector-compose", "graph-geometry",
    "graph-geometry-transform", "graph-partition", "graph-coordinate-map",
    "graph-boundary", "graph-vector", "graph-gray-scott", "graph-automata",
    "graph-preview"
  ];
  let displayWindow = null;
  let screenConnected = false;
  let remoteAudioLoaded = false;
  let remoteAudioPlaying = false;
  let remoteAudioTime = 0;

  function screenPageUrl() {
    const url = new URL(window.location.href);
    url.search = "";
    url.hash = "";
    const extension = url.pathname.match(/^(.*)(\.[^./]+)$/);
    url.pathname = extension
      ? `${extension[1]}-screen${extension[2]}`
      : `${url.pathname}-screen.html`;
    url.searchParams.set("screenSession", screenSessionId);
    return url.href;
  }

  function screenState() {
    return {
      type: "patternsurface-state",
      screenSessionId,
      controls: [...document.querySelectorAll(
        "input[id]:not([type=file]), select[id], button[id][aria-pressed]"
      )].map((control) => ({
        id: control.id,
        value: control.value,
        checked: control.checked,
        pressed: control.getAttribute("aria-pressed")
      })),
      connections: graphConnections,
      layoutOrder: graphNodePositions,
      graphOrder: [...graphCanvas.querySelectorAll(".graph-node")]
        .map((node) => node.id),
      dynamicNodes: [...graphCanvas.querySelectorAll(
        '.graph-node[data-dynamic-node="true"]'
      )].map((node) => node.outerHTML),
      graphRunning,
      palette,
      simulationTime,
      automataTime,
      selectedPdeFrame,
      selectedAutomataFrame,
      stageClasses: ["surface-mode", "affine-map", "identity-map"]
        .filter((name) => stage.classList.contains(name)),
      pdeVisible: simulationOverlay.dataset.pdeVisible,
      caVisible: simulationOverlay.dataset.caVisible,
      audioLoaded: Boolean(audio.src),
      audioPlaying: Boolean(audio.src && !audio.paused && !audio.ended),
      audioTime: audio.src ? audio.currentTime : simulationTime,
      trackName: document.getElementById("track-name").textContent,
      audioSignals: latestAudioSignals
    };
  }

  function sendScreenState() {
    if (screenMode) return;
    if (!displayWindow || displayWindow.closed) return;
    displayWindow.postMessage(screenState(), "*");
  }

  function syncDynamicNodes(markup) {
    if (!Array.isArray(markup)) return;
    const nodes = [];
    for (const html of markup) {
      if (typeof html !== "string") continue;
      const template = document.createElement("template");
      template.innerHTML = html;
      const node = template.content.firstElementChild;
      if (node && node.matches('.graph-node[data-dynamic-node="true"]')) {
        nodes.push(node);
      }
    }
    const incomingIds = new Set(nodes.map((node) => node.id));
    graphCanvas.querySelectorAll('.graph-node[data-dynamic-node="true"]')
      .forEach((node) => {
        if (!incomingIds.has(node.id)) node.remove();
      });
    nodes.forEach((node) => {
      if (document.getElementById(node.id)) return;
      graphCanvas.appendChild(node);
      attachGraphNode(node);
    });
  }

  function applyScreenState(state) {
    if (!screenMode || !state || state.type !== "patternsurface-state"
        || state.screenSessionId !== screenSessionId) return;
    screenConnected = true;
    document.getElementById("screen-connection").hidden = true;
    syncDynamicNodes(state.dynamicNodes);
    if (Array.isArray(state.controls)) {
      state.controls.forEach((entry) => {
        if (!entry || typeof entry.id !== "string") return;
        const control = document.getElementById(entry.id);
        if (!control) return;
        if (typeof entry.value === "string" && control.value !== entry.value) {
          control.value = entry.value;
          control.dispatchEvent(new Event("input", { bubbles: true }));
          if (control.tagName === "SELECT") {
            control.dispatchEvent(new Event("change", { bubbles: true }));
          }
        }
        if (typeof entry.checked === "boolean") {
          control.checked = entry.checked;
        }
        if (entry.pressed === "true" || entry.pressed === "false") {
          control.setAttribute("aria-pressed", entry.pressed);
        }
      });
    }
    if (Array.isArray(state.connections)) {
      graphConnections = state.connections.filter((edge) =>
        edge
        && typeof edge.from === "string"
        && typeof edge.to === "string"
        && document.getElementById(edge.from)
        && document.getElementById(edge.to)
      );
    }
    if (Array.isArray(state.layoutOrder)) {
      graphNodePositions.splice(
        0,
        graphNodePositions.length,
        ...state.layoutOrder.filter((id) => typeof id === "string")
      );
    }
    if (Array.isArray(state.graphOrder)) {
      const currentOrder = [...graphCanvas.querySelectorAll(".graph-node")]
        .map((node) => node.id);
      const nextOrder = state.graphOrder.filter((id) =>
        typeof id === "string" && document.getElementById(id)
      );
      if (currentOrder.join("|") !== nextOrder.join("|")) {
        nextOrder.forEach((id) => graphCanvas.appendChild(document.getElementById(id)));
      }
    }
    graphRunning = state.graphRunning === true;
    if (["aurora", "ember", "violet"].includes(state.palette)) {
      palette = state.palette;
    }
    if (Number.isFinite(state.simulationTime)) {
      simulationTime = state.simulationTime;
    }
    if (Number.isFinite(state.automataTime)) {
      automataTime = state.automataTime;
    }
    if (Number.isFinite(state.selectedPdeFrame)) {
      selectedPdeFrame = state.selectedPdeFrame;
    }
    if (Number.isFinite(state.selectedAutomataFrame)) {
      selectedAutomataFrame = state.selectedAutomataFrame;
    }
    if (Array.isArray(state.stageClasses)) {
      stage.classList.remove("surface-mode", "affine-map", "identity-map");
      state.stageClasses.forEach((name) => {
        if (["surface-mode", "affine-map", "identity-map"].includes(name)) {
          stage.classList.add(name);
        }
      });
    }
    simulationOverlay.dataset.pdeVisible =
      state.pdeVisible === "true" ? "true" : "false";
    simulationOverlay.dataset.caVisible =
      state.caVisible === "true" ? "true" : "false";
    remoteAudioLoaded = state.audioLoaded === true;
    remoteAudioPlaying = state.audioPlaying === true;
    remoteAudioTime = Number.isFinite(state.audioTime) ? state.audioTime : 0;
    if (typeof state.trackName === "string") {
      document.getElementById("track-name").textContent = state.trackName;
      document.getElementById("graph-track-name").textContent = state.trackName;
    }
    if (state.audioSignals && ["amplitude", "bass", "mids", "highs"].every(
      (key) => Number.isFinite(state.audioSignals[key])
    )) {
      latestAudioSignals = state.audioSignals;
      audioDrive = remoteAudioPlaying
        ? Math.min(
            1,
            latestAudioSignals.bass
              + latestAudioSignals.mids
              + latestAudioSignals.highs)
        : 0;
    }
    updateGraphState();
    updateSignalReadouts();
    updateSurfaceDisplay();
  }

  window.addEventListener("message", (event) => {
    if (screenMode) {
      if (event.source === window.opener) applyScreenState(event.data);
      return;
    }
    if (event.source === displayWindow
        && event.data?.type === "patternsurface-screen-ready"
        && event.data.screenSessionId === screenSessionId) {
      sendScreenState();
    }
  });

  function initializeAudioGraph() {
    if (analyser) return;
    const AudioContextType = window.AudioContext || window.webkitAudioContext;
    if (!AudioContextType) {
      throw new Error("This browser does not support Web Audio.");
    }
    audioContext = new AudioContextType();
    analyser = audioContext.createAnalyser();
    analyser.fftSize = 2048;
    analyser.smoothingTimeConstant = 0.72;
    const source = audioContext.createMediaElementSource(audio);
    source.connect(analyser);
    analyser.connect(audioContext.destination);
    waveform = new Uint8Array(analyser.fftSize);
    spectrum = new Uint8Array(analyser.frequencyBinCount);
  }

  function audioIsActive() {
    return screenMode
      ? remoteAudioLoaded && remoteAudioPlaying
      : Boolean(analyser && !audio.paused && !audio.ended);
  }

  function setStatus(message, isError = false) {
    status.textContent = message;
    status.classList.toggle("error", isError);
  }

  function formatTime(seconds) {
    if (!Number.isFinite(seconds)) return "--:--";
    const minutes = Math.floor(seconds / 60);
    const remaining = Math.floor(seconds % 60);
    return `${minutes}:${String(remaining).padStart(2, "0")}`;
  }

  function updatePlaybackState() {
    const playing = !audio.paused && !audio.ended;
    readyPill.classList.toggle("playing", playing);
    readyLabel.textContent = playing ? "PLAYING" : (audio.src ? "TRACK READY" : "READY");
    playIcon.hidden = playing;
    pauseIcon.hidden = !playing;
    playToggle.setAttribute("aria-label", playing ? "Pause" : "Play");
    if (playing) setStatus("Playing. Audio features are driving the graph.");
    else if (audio.ended) setStatus("Playback complete.");
    else if (audio.src) setStatus("Paused. Press play to resume.");
  }

  function loadAudioFile(file) {
    if (activeUrl) {
      audio.pause();
      audio.removeAttribute("src");
      audio.load();
      URL.revokeObjectURL(activeUrl);
    }
    activeUrl = URL.createObjectURL(file);
    audio.src = activeUrl;
    audio.load();
    document.getElementById("track-name").textContent = file.name;
    document.getElementById("track-meta").textContent = "Local audio file";
    playToggle.disabled = false;
    seek.disabled = false;
    setStatus("Track loaded. Press play to start the visualizer.");
    document.getElementById("graph-track-name").textContent = file.name;
    updatePlaybackState();
  }

  chooseTrack.addEventListener("click", () => fileInput.click());
  fileInput.addEventListener("change", async () => {
    const file = fileInput.files && fileInput.files[0];
    if (!file) return;
    loadAudioFile(file);
    fileInput.value = "";
    try {
      initializeAudioGraph();
      await audioContext.resume();
    } catch (error) {
      setStatus("Audio setup failed: " + error.message, true);
    }
  });

  audio.addEventListener("error", () => {
    setStatus("The browser could not decode this audio file.", true);
    playToggle.disabled = true;
    seek.disabled = true;
  });

  audio.addEventListener("loadedmetadata", () => {
    duration.textContent = formatTime(audio.duration);
    document.getElementById("track-meta").textContent =
      `${formatTime(audio.duration)} · Local audio file`;
  });

  audio.addEventListener("timeupdate", () => {
    currentTime.textContent = formatTime(audio.currentTime);
    if (Number.isFinite(audio.duration) && audio.duration > 0) {
      seek.value = String((audio.currentTime / audio.duration) * 1000);
    }
  });

  audio.addEventListener("play", updatePlaybackState);
  audio.addEventListener("pause", updatePlaybackState);
  audio.addEventListener("ended", updatePlaybackState);

  playToggle.addEventListener("click", async () => {
    if (!audio.src) return;
    try {
      if (audio.paused) {
        await audioContext.resume();
        await audio.play();
      } else {
        audio.pause();
      }
    } catch (error) {
      setStatus("Audio playback could not start: " + error.message, true);
    }
  });

  seek.addEventListener("input", () => {
    if (Number.isFinite(audio.duration) && audio.duration > 0) {
      audio.currentTime = audio.duration * (Number(seek.value) / 1000);
    }
  });

  document.getElementById("volume").addEventListener("input", (event) => {
    audio.volume = Number(event.target.value);
  });

  document.querySelectorAll(".palette-button").forEach((button) => {
    button.addEventListener("click", () => {
      palette = button.dataset.palette;
      document.querySelectorAll(".palette-button").forEach((item) => {
        item.setAttribute("aria-pressed", String(item === button));
      });
    });
  });

  sensitivity.addEventListener("input", () => {
    sensitivityValue.textContent = `${Number(sensitivity.value).toFixed(1)}x`;
  });

  masterIntensity.addEventListener("input", () => {
    const intensity = Number(masterIntensity.value);
    masterIntensityValue.textContent = `${Math.round(intensity * 100)}%`;
    stage.style.setProperty("--master-intensity", intensity.toFixed(2));
  });

  featureChannel.addEventListener("change", updateSignalReadouts);
  scalarOperation.addEventListener("change", updateSignalReadouts);
  signalKind.addEventListener("change", updateSignalReadouts);
  signalValue.addEventListener("input", updateSignalReadouts);
  signalFrequency.addEventListener("input", () => {
    document.getElementById("signal-frequency-label").textContent =
      `${Number(signalFrequency.value).toFixed(1)} Hz`;
    updateSignalReadouts();
  });

  document.getElementById("fullscreen").addEventListener("click", async () => {
    try {
      if (document.fullscreenElement) await document.exitFullscreen();
      else await document.documentElement.requestFullscreen();
    } catch (error) {
      setStatus("Fullscreen is unavailable: " + error.message, true);
    }
  });

  document.getElementById("open-screen").addEventListener("click", () => {
    if (displayWindow && !displayWindow.closed) {
      displayWindow.focus();
      sendScreenState();
      return;
    }
    const windowFeatures = [
      "popup=yes",
      `width=${window.screen.availWidth}`,
      `height=${window.screen.availHeight}`,
      "left=0",
      "top=0"
    ].join(",");
    displayWindow = window.open(
      screenPageUrl(), "PatternSurfaceScreen", windowFeatures
    );
    if (!displayWindow) {
      setStatus("The screen window was blocked. Allow pop-ups and try again.", true);
      return;
    }
    displayWindow.focus();
    window.setTimeout(sendScreenState, 300);
  });

  stage.addEventListener("dragover", (event) => {
    event.preventDefault();
    stage.classList.add("dragging");
  });
  stage.addEventListener("dragleave", () => stage.classList.remove("dragging"));
  stage.addEventListener("drop", (event) => {
    event.preventDefault();
    stage.classList.remove("dragging");
    const file = event.dataTransfer.files && event.dataTransfer.files[0];
    if (file && file.type.startsWith("audio/")) {
      loadAudioFile(file);
      try {
        initializeAudioGraph();
        audioContext.resume().catch((error) => {
          setStatus("Audio setup failed: " + error.message, true);
        });
      } catch (error) {
        setStatus("Audio setup failed: " + error.message, true);
      }
    } else {
      setStatus("Drop an audio file to load it.", true);
    }
  });

  function bandLevel(lowHz, highHz) {
    const hzPerBin = audioContext.sampleRate / analyser.fftSize;
    const first = Math.max(0, Math.floor(lowHz / hzPerBin));
    const last = Math.min(spectrum.length, Math.ceil(highHz / hzPerBin));
    if (last <= first) return 0;
    let sum = 0;
    for (let bin = first; bin < last; bin += 1) sum += spectrum[bin];
    return sum / ((last - first) * 255);
  }

  function setMeter(name, value) {
    document.getElementById(`${name}-meter`).style.width =
      `${Math.min(100, value * 320)}%`;
    document.getElementById(`${name}-value`).textContent = value.toFixed(2);
  }

  function paletteColor(highs, mids) {
    if (palette === "ember") return `hsl(${14 + highs * 48} 92% ${59 + mids * 8}%)`;
    if (palette === "violet") return `hsl(${250 + highs * 48} 82% ${68 + mids * 5}%)`;
    return `hsl(${158 + highs * 76} 83% ${64 + mids * 7}%)`;
  }

  function internalSignal(node = document.getElementById("graph-signal")) {
    const time = screenMode
      ? remoteAudioTime
      : audio.src ? audio.currentTime : simulationTime;
    const kind = node.querySelector('[data-control="kind"]').value;
    const frequency = Number(node.querySelector('[data-control="frequency"]').value);
    const value = Number(node.querySelector('[data-control="value"]').value);
    if (kind === "time") {
      return (time * frequency) % 1;
    }
    if (kind === "sine") {
      return 0.5 + 0.5 * value * Math.sin(2 * Math.PI * frequency * time);
    }
    return value;
  }

  function readGraphInput(node, portName, fallback, activePath) {
    const inputPort = [...node.querySelectorAll(".graph-port.input")]
      .find((port) => port.dataset.portName === portName);
    if (!inputPort) return fallback;
    const edge = graphConnections.find((item) => item.to === inputPort.id);
    return edge ? evaluateGraphOutput(edge.from, activePath) : fallback;
  }

  function graphInput(node, portName, fallback, activePath) {
    return readGraphInput(node, portName, fallback, activePath);
  }

  function evaluateGraphOutput(portId, activePath = new Set()) {
    if (activePath.has(portId)) return null;
    const port = document.getElementById(portId);
    const node = port && port.closest(".graph-node");
    if (!node || port.dataset.direction !== "output") return null;
    const nextPath = new Set(activePath);
    nextPath.add(portId);
    const read = (name, fallback = null) =>
      graphInput(node, name, fallback, nextPath);
    const nodeType = node.dataset.nodeType;
    const outputName = port.dataset.portName;

    if (nodeType === "audio-source" && outputName === "audio") {
      const loaded = screenMode ? remoteAudioLoaded : Boolean(audio.src);
      return loaded
        ? {
            file: document.getElementById("track-name").textContent,
            playing: screenMode ? remoteAudioPlaying : !audio.paused
          }
        : null;
    }
    if (nodeType === "audio-analysis" && outputName === "features") {
      return read("audio") ? latestAudioSignals : null;
    }
    if (nodeType === "feature-map" && outputName === "controls") {
      return read("features")
        ? { sensitivity: Number(sensitivity.value), palette }
        : null;
    }
    if (nodeType === "feature-select" && outputName === "value") {
      const features = read("features");
      const channel = node.querySelector('[data-control="channel"]').value;
      return features && Number.isFinite(features[channel]) ? features[channel] : null;
    }
    if (nodeType === "signal-source" && outputName === "value") {
      return internalSignal(node);
    }
    if (nodeType === "scalar-math" && outputName === "value") {
      const first = read("a", 0);
      const second = read("b", 0);
      if (typeof first !== "number" || typeof second !== "number") return null;
      let result;
      switch (node.querySelector('[data-control="operation"]').value) {
      case "multiply":
        result = first * second;
        break;
      case "subtract":
        result = first - second;
        break;
      case "divide":
        if (Math.abs(second) < 1e-12) return null;
        result = first / second;
        break;
      case "power":
        result = Math.pow(first, second);
        break;
      case "min":
        result = Math.min(first, second);
        break;
      case "max":
        result = Math.max(first, second);
        break;
      case "abs":
        result = Math.abs(first);
        break;
      case "sin":
        result = Math.sin(first);
        break;
      case "cos":
        result = Math.cos(first);
        break;
      case "sqrt":
        if (first < 0) return null;
        result = Math.sqrt(first);
        break;
      case "clamp01":
        result = Math.max(0, Math.min(1, first));
        break;
      default:
        result = first + second;
        break;
      }
      return Number.isFinite(result) ? result : null;
    }
    if (nodeType === "vector-compose" && outputName === "value") {
      const x = read("x", 0.5);
      const y = read("y", 0.5);
      if (typeof x !== "number" || typeof y !== "number"
          || !Number.isFinite(x) || !Number.isFinite(y)) {
        return null;
      }
      return { x, y };
    }
    if (nodeType === "vector-math" && outputName === "value") {
      const first = read("a", { x: 0, y: 0 });
      const second = read("b", { x: 0, y: 0 });
      const scale = read("scale", 1);
      if (!first || !second || typeof scale !== "number") return null;
      const operation = node.querySelector('[data-control="operation"]').value;
      let result;
      if (operation === "subtract") {
        result = { x: first.x - second.x, y: first.y - second.y };
      } else if (operation === "scale") {
        result = { x: first.x * scale, y: first.y * scale };
      } else if (operation === "normalize") {
        const magnitude = Math.hypot(first.x, first.y);
        result = magnitude === 0
          ? null
          : { x: first.x / magnitude, y: first.y / magnitude };
      } else {
        result = { x: first.x + second.x, y: first.y + second.y };
      }
      return result
        && Number.isFinite(result.x)
        && Number.isFinite(result.y)
        ? result
        : null;
    }
    if (nodeType === "surface-geometry") {
      if (outputName === "domain") {
        return { minU: 0, minV: 0, maxU: 1, maxV: 1 };
      }
      if (outputName === "surface") {
        const sizeSignal = read("size", 0.5);
        if (typeof sizeSignal !== "number") return null;
        return {
          surface: document.getElementById("surface-kind").value,
          domain: { minU: 0, minV: 0, maxU: 1, maxV: 1 },
          sizeFactor: 0.75 + 0.5 * Math.max(0, Math.min(1, sizeSignal))
        };
      }
    }
    if (nodeType === "geometry-transform" && outputName === "surface") {
      const surface = read("surface");
      const scale = read("scale", 0.5);
      if (!surface || typeof scale !== "number") return null;
      return {
        ...surface,
        scale: surface.sizeFactor
          * (0.75 + 0.5 * Math.max(0, Math.min(1, scale)))
      };
    }
    if (nodeType === "partition" && outputName === "topology") {
      const domain = read("domain");
      return domain
        ? { regions: 2, sharedInterfaces: 1, domain, valid: true }
        : null;
    }
    if (nodeType === "coordinate-map" && outputName === "coordinates") {
      const topology = read("topology");
      return topology
        ? {
            topology,
            map: coordinateMapSelect.value,
            coefficients: coordinateMapSelect.value === "affine"
              ? [1, 0.25, 0.1, 1]
              : [1, 0, 0, 1]
          }
        : null;
    }
    if (nodeType === "vector-field" && outputName === "curves") {
      const coordinates = read("coordinates");
      return coordinates
        ? {
            coordinateMap: coordinates.map,
            curveCount: Number(document.getElementById("curve-count").textContent.split(" ")[0])
          }
        : null;
    }
    if (nodeType === "gray-scott" && outputName === "field") {
      const domain = read("domain");
      if (!domain) return null;
      return {
        domain,
        feed: Number(document.getElementById("pde-feed-value").textContent),
        kill: Number(document.getElementById("pde-kill-value").textContent),
        frame: document.getElementById("pde-frame-status").textContent
      };
    }
    if (nodeType === "life-like" && outputName === "cells") {
      const domain = read("domain");
      return domain
        ? { domain, generation: Number(document.getElementById("ca-generation").textContent) }
        : null;
    }
    if (nodeType === "preview" && outputName === "image") {
      return {
        time: screenMode ? remoteAudioTime : audio.currentTime,
        running: graphRunning
      };
    }
    return null;
  }

  function scalarInput(portId, fallback = null) {
    const edge = graphConnections.find((item) => item.to === portId);
    if (!edge) return fallback;
    const value = evaluateGraphOutput(edge.from);
    return typeof value === "number" && Number.isFinite(value) ? value : null;
  }

  function vectorInput(portId) {
    const edge = graphConnections.find((item) => item.to === portId);
    if (!edge) return null;
    const value = evaluateGraphOutput(edge.from);
    return value && typeof value === "object"
      && Number.isFinite(value.x) && Number.isFinite(value.y)
        ? value
        : null;
  }

  function updateSignalReadouts() {
    const featureValue = evaluateGraphOutput("port-feature-out");
    const signalValueNow = evaluateGraphOutput("port-signal-out");
    const mathValue = evaluateGraphOutput("port-math-out");
    const vectorValue = vectorInput("port-preview-offset");
    document.getElementById("feature-scalar-value").textContent =
      featureValue === null ? "—" : featureValue.toFixed(2);
    document.getElementById("signal-value-label").textContent =
      signalValueNow === null ? "—" : signalValueNow.toFixed(2);
    document.getElementById("scalar-result").textContent =
      mathValue === null ? "DIV/0 or invalid" : mathValue.toFixed(2);
    document.getElementById("scalar-diagnostic").textContent =
      mathValue === null ? "Check math inputs" : "Valid scalar";
    document.getElementById("vector-result").textContent = vectorValue
      ? `${vectorValue.x.toFixed(2)}, ${vectorValue.y.toFixed(2)}`
      : "Missing scalar input";
    graphCanvas.querySelectorAll('.graph-node[data-dynamic-node="true"]')
      .forEach((dynamicNode) => {
        const outputPort = dynamicNode.querySelector(".graph-port.output");
        const result = outputPort ? evaluateGraphOutput(outputPort.id) : null;
        const readout = dynamicNode.querySelector("[data-node-result]");
        if (!readout) return;
        if (typeof result === "number") {
          readout.textContent = result.toFixed(2);
        } else if (result && typeof result.x === "number"
                   && typeof result.y === "number") {
          readout.textContent = `${result.x.toFixed(2)}, ${result.y.toFixed(2)}`;
        } else {
          readout.textContent = result === null ? "—" : "Ready";
        }
      });
    graphCanvas.querySelectorAll(".graph-node[data-dynamic-node=\"true\"]")
      .forEach((dynamicNode) => {
        const outputPort = dynamicNode.querySelector(".graph-port.output");
        const result = outputPort ? evaluateGraphOutput(outputPort.id) : null;
        const readout = dynamicNode.querySelector("[data-node-result]");
        if (!readout) return;
        if (typeof result === "number") readout.textContent = result.toFixed(2);
        else if (result && typeof result.x === "number" && typeof result.y === "number") {
          readout.textContent = `${result.x.toFixed(2)}, ${result.y.toFixed(2)}`;
        } else {
          readout.textContent = result === null ? "—" : "Ready";
        }
      });
  }

  function updateStageViewLabel() {
    const label = document.getElementById("stage-view-label");
    if (stage.classList.contains("surface-mode")) {
      const surfaceName = document.getElementById("surface-kind").selectedOptions[0].text;
      label.textContent =
        `${surfaceName.toUpperCase()} / PROJECTED SURFACE VIEW`;
    } else {
      label.textContent =
        `PARAMETER SPACE / ${coordinateMapSelect.value === "affine" ? "AFFINE MAP" : "IDENTITY MAP"}`;
    }
  }

  function updateSurfaceDisplay() {
    const visible =
      stage.classList.contains("surface-mode")
      && hasConnection("port-surface-out", "port-geometry-transform-in")
      && hasConnection("port-geometry-transform-out", "port-preview-surface");
    const surfaceKind = document.getElementById("surface-kind").value;
    const geometrySizeSignal = scalarInput("port-geometry-size", 0.5);
    const transformScaleSignal =
      scalarInput("port-geometry-transform-scale", 0.5);
    const geometrySize = 0.75
      + 0.5 * Math.max(
        0, Math.min(1, geometrySizeSignal === null ? 0.5 : geometrySizeSignal));
    const transformScale = 0.75
      + 0.5 * Math.max(
        0, Math.min(1, transformScaleSignal === null ? 0.5 : transformScaleSignal));
    const scale = geometrySize * transformScale;
    const viewExtent = 1 / scale;
    const viewStart = (1 - viewExtent) / 2;
    const viewBox = `${viewStart} ${viewStart} ${viewExtent} ${viewExtent}`;
    document.getElementById("surface-size-value").textContent =
      geometrySize.toFixed(2);
    document.getElementById("surface-size-summary").textContent =
      `Parameterized · size factor ${geometrySize.toFixed(2)}`;
    surfaceViews.forEach((surface) => {
      surface.setAttribute("viewBox", viewBox);
      surface.style.display =
        visible
        && surface.dataset.surfaceKind === surfaceKind
        && surface.dataset.coordinateMap === coordinateMapSelect.value
          ? "block"
          : "none";
    });
    updateStageViewLabel();
  }

  function updateCoordinateMap() {
    const affine = coordinateMapSelect.value === "affine";
    stage.classList.toggle("affine-map", affine);
    stage.classList.toggle("identity-map", !affine);
    affineSvg.style.display = affine ? "block" : "none";
    identitySvg.style.display = affine ? "none" : "block";
    visual = (affine ? affineSvg : identitySvg).querySelector("g");
    const bounds = visual.getBBox();
    centerX = bounds.x + bounds.width / 2;
    centerY = bounds.y + bounds.height / 2;
    document.getElementById("curve-count").textContent =
      `${affine ? document.getElementById("graph-vector").dataset.affineCount : document.getElementById("graph-vector").dataset.identityCount} CURVES`;
    document.getElementById("coordinate-map-summary").textContent =
      affine ? "Affine shear · invertible" : "Identity map";
    document.getElementById("coordinate-map-coefficients").textContent =
      affine ? "h = u + 0.25v · k = 0.1u + v" : "h = u · k = v";
    updateSurfaceDisplay();
  }

  function graphIsComplete() {
    const active = new Set(graphConnections.map((edge) => `${edge.from}:${edge.to}`));
    const hasOutput =
      active.has("port-vector-out:port-preview-curves")
      || active.has("port-pde-out:port-preview-field")
      || active.has("port-ca-out:port-preview-cells")
      || (active.has("port-surface-out:port-geometry-transform-in")
          && active.has("port-geometry-transform-out:port-preview-surface"));
    return requiredConnections.every((edge) => active.has(edge)) && hasOutput;
  }

  function hasConnection(from, to) {
    return graphConnections.some((edge) => edge.from === from && edge.to === to);
  }

  function branchIsActive(node) {
    if (node === "vector") {
      const hasControl = [
        "port-vector-control",
        "port-vector-motion",
        "port-vector-hue",
        "port-vector-scale"
      ].some((portId) => graphConnections.some((edge) => edge.to === portId));
      return hasConnection("port-partition-out", "port-coordinate-in")
        && hasConnection("port-coordinate-out", "port-vector-geometry")
        && hasControl
        && hasConnection("port-vector-out", "port-preview-curves");
    }
    if (node === "gray-scott") {
      const hasControl = [
        "port-pde-control", "port-pde-rate", "port-pde-feed", "port-pde-kill"
      ].some((portId) => graphConnections.some((edge) => edge.to === portId));
      return hasConnection("port-geometry-out", "port-pde-geometry")
        && hasControl
        && hasConnection("port-pde-out", "port-preview-field");
    }
    if (node === "automata") {
      const hasControl = ["port-ca-control", "port-ca-rate"]
        .some((portId) => graphConnections.some((edge) => edge.to === portId));
      return hasConnection("port-geometry-out", "port-ca-geometry")
        && hasControl
        && hasConnection("port-ca-out", "port-preview-cells");
    }
    return graphRunning;
  }

  function updateGraphState() {
    const complete = graphIsComplete();
    const running = complete && graphRunning;
    graphStatus.textContent = complete
      ? `${graphConnections.length} connections · ${running ? "running" : "paused"}`
      : `${graphConnections.length} connections · connect a visual to Preview`;
    graphStatus.classList.toggle("ready", running);
    runGraphButton.disabled = !complete;
    runGraphButton.textContent = running ? "Pause graph" : "Run graph";
    document.getElementById("graph-vector").classList.toggle("inactive", !branchIsActive("vector"));
    document.getElementById("graph-coordinate-map").classList.toggle(
      "inactive",
      !hasConnection("port-partition-out", "port-coordinate-in")
        || !hasConnection("port-coordinate-out", "port-vector-geometry")
    );
    document.getElementById("graph-gray-scott").classList.toggle("inactive", !branchIsActive("gray-scott"));
    document.getElementById("graph-automata").classList.toggle("inactive", !branchIsActive("automata"));
    document.getElementById("graph-geometry-transform").classList.toggle(
      "inactive",
      !hasConnection("port-surface-out", "port-geometry-transform-in")
        || !hasConnection("port-geometry-transform-out", "port-preview-surface")
    );
    document.getElementById("graph-preview").classList.toggle("inactive", !running);
    document.getElementById("graph-boundary").classList.toggle(
      "inactive",
      !hasConnection("port-partition-out", "port-boundary-in")
    );
  }

  function portPosition(port) {
    const portRect = port.getBoundingClientRect();
    const graphRect = graphCanvas.getBoundingClientRect();
    return {
      x: portRect.left - graphRect.left + portRect.width / 2,
      y: portRect.top - graphRect.top + portRect.height / 2,
      side: port.dataset.side
    };
  }

  function portDirection(side) {
    if (side === "left") return { x: -1, y: 0 };
    if (side === "top") return { x: 0, y: -1 };
    if (side === "bottom") return { x: 0, y: 1 };
    return { x: 1, y: 0 };
  }

  function drawGraphConnections() {
    graphWires.querySelectorAll(".graph-wire-group").forEach((group) => group.remove());
    const graphRect = graphCanvas.getBoundingClientRect();
    graphWires.setAttribute("viewBox", `0 0 ${graphRect.width} ${graphRect.height}`);
    graphConnections.forEach((edge) => {
      const startPort = document.getElementById(edge.from);
      const endPort = document.getElementById(edge.to);
      if (!startPort || !endPort) return;
      const start = portPosition(startPort);
      const end = portPosition(endPort);
      const offset = Math.max(10, Math.min(90, Math.hypot(end.x - start.x, end.y - start.y) * 0.42));
      const startDirection = portDirection(start.side);
      const endDirection = portDirection(end.side);
      const control1 = {
        x: start.x + startDirection.x * offset,
        y: start.y + startDirection.y * offset
      };
      const control2 = {
        x: end.x - endDirection.x * offset,
        y: end.y - endDirection.y * offset
      };
      const pathData = `M ${start.x} ${start.y} C ${control1.x} ${control1.y}, ${control2.x} ${control2.y}, ${end.x} ${end.y}`;
      const portType = startPort.dataset.type;
      const markerId = `graph-arrow-${portType}`;
      const markerSelector = `#${markerId}`;
      if (!graphWires.querySelector(markerSelector)) {
        const marker = document.createElementNS("http://www.w3.org/2000/svg", "marker");
        marker.setAttribute("id", markerId);
        marker.setAttribute("markerWidth", "8");
        marker.setAttribute("markerHeight", "8");
        marker.setAttribute("refX", "6");
        marker.setAttribute("refY", "4");
        marker.setAttribute("orient", "auto");
        marker.setAttribute("viewBox", "0 0 8 8");
        const arrow = document.createElementNS("http://www.w3.org/2000/svg", "path");
        arrow.setAttribute("d", "M0,0 L8,4 L0,8 Z");
        arrow.setAttribute(
          "fill",
          getComputedStyle(startPort).getPropertyValue("--port-color").trim()
        );
        marker.appendChild(arrow);
        graphWires.querySelector("defs").appendChild(marker);
      }
      const group = document.createElementNS("http://www.w3.org/2000/svg", "g");
      group.setAttribute("class", "graph-wire-group");
      group.setAttribute("data-from", edge.from);
      group.setAttribute("data-to", edge.to);
      const wire = document.createElementNS("http://www.w3.org/2000/svg", "path");
      wire.setAttribute("class", "graph-wire");
      wire.setAttribute("d", pathData);
      wire.setAttribute("marker-end", `url(#${markerId})`);
      wire.style.stroke =
        getComputedStyle(startPort).getPropertyValue("--port-color").trim();
      const hitTarget = document.createElementNS("http://www.w3.org/2000/svg", "path");
      hitTarget.setAttribute("class", "graph-wire-hit");
      hitTarget.setAttribute("d", pathData);
      hitTarget.addEventListener("click", (event) => {
        event.stopPropagation();
        graphConnections = graphConnections.filter(
          (item) => item.from !== edge.from || item.to !== edge.to
        );
        drawGraphConnections();
        updateGraphState();
      });
      group.append(wire, hitTarget);
      graphWires.appendChild(group);
    });
  }

  function handleGraphPort(port) {
    if (port.dataset.direction === "output") {
      document.querySelectorAll(".graph-port.pending").forEach(
        (item) => item.classList.remove("pending")
      );
      pendingOutput = port.id;
      port.classList.add("pending");
      graphStatus.textContent = "Output selected · choose an input";
      return;
    }
    if (!pendingOutput) {
      graphStatus.textContent = "Select an output port first";
      return;
    }
    const source = document.getElementById(pendingOutput);
    if (source.dataset.type !== port.dataset.type) {
      graphStatus.textContent =
        `Incompatible ports: ${source.dataset.type} cannot connect to ${port.dataset.type}`;
      return;
    }
    if (wouldCreateGraphCycle(source, port)) {
      graphStatus.textContent = "Connection rejected: it would create a cycle";
      return;
    }
    graphConnections = graphConnections.filter((edge) => edge.to !== port.id);
    graphConnections.push({ from: pendingOutput, to: port.id });
    document.getElementById(pendingOutput).classList.remove("pending");
    pendingOutput = null;
    drawGraphConnections();
    updateGraphState();
  }

  function wouldCreateGraphCycle(sourcePort, targetPort)
  {
    const sourceNode = sourcePort.closest(".graph-node");
    const targetNode = targetPort.closest(".graph-node");
    if (!sourceNode || !targetNode || sourceNode === targetNode) return true;

    const edges = graphConnections.filter((edge) => edge.to !== targetPort.id);
    const pending = [targetNode.id];
    const visited = new Set();
    while (pending.length > 0) {
      const currentId = pending.pop();
      if (currentId === sourceNode.id) return true;
      if (visited.has(currentId)) continue;
      visited.add(currentId);
      for (const edge of edges) {
        const from = document.getElementById(edge.from);
        const to = document.getElementById(edge.to);
        const fromNode = from ? from.closest(".graph-node") : null;
        const toNode = to ? to.closest(".graph-node") : null;
        if (fromNode && toNode && fromNode.id === currentId) {
          pending.push(toNode.id);
        }
      }
    }
    return false;
  }

  function selectGraphNode(node) {
    if (pendingOutput) {
      document.getElementById(pendingOutput).classList.remove("pending");
      pendingOutput = null;
    }
    document.querySelectorAll(".graph-node.selected").forEach(
      (item) => item.classList.remove("selected")
    );
    node.classList.add("selected");
    document.querySelectorAll(".graph-node").forEach((item) => {
      item.setAttribute("aria-current", String(item === node));
    });
    document.querySelectorAll("[data-inspector-panel]").forEach((panel) => {
      const selected = panel.dataset.inspectorPanel
        .split(" ")
        .includes(node.dataset.inspector);
      panel.classList.toggle("inspected", selected);
    });
    updateGraphState();
  }

  function removeDynamicGraphNode(node) {
    if (!node || node.dataset.dynamicNode !== "true") return;
    if (pendingOutput) {
      const pendingPort = document.getElementById(pendingOutput);
      if (pendingPort && node.contains(pendingPort)) {
        pendingPort.classList.remove("pending");
        pendingOutput = null;
      }
    }
    graphConnections = graphConnections.filter((edge) => {
      const from = document.getElementById(edge.from);
      const to = document.getElementById(edge.to);
      return (!from || !node.contains(from)) && (!to || !node.contains(to));
    });
    const position = graphNodePositions.indexOf(node.id);
    if (position >= 0) graphNodePositions.splice(position, 1);
    node.remove();
    drawGraphConnections();
    updateGraphState();
    updateSignalReadouts();
  }

  function attachGraphNode(node) {
    node.querySelectorAll(".graph-port").forEach((port) => {
      port.addEventListener("click", (event) => {
        event.stopPropagation();
        handleGraphPort(port);
      });
    });
    node.addEventListener("click", (event) => {
      if (event.target.closest(".graph-port")) return;
      selectGraphNode(node);
    });
    node.addEventListener("keydown", (event) => {
      if (event.key === "Enter" || event.key === " ") {
        event.preventDefault();
        selectGraphNode(node);
      } else if (event.key === "Delete"
                 && !event.target.closest("input,select,button")) {
        removeDynamicGraphNode(node);
      }
    });
    const removeButton = node.querySelector(".node-remove");
    if (removeButton) {
      removeButton.addEventListener("click", (event) => {
        event.stopPropagation();
        removeDynamicGraphNode(node);
      });
    }
    node.addEventListener("dragstart", (event) => {
      if (event.target.closest(".graph-port,button,input,select")) {
        event.preventDefault();
        return;
      }
      draggedNode = node;
      node.classList.add("dragging");
      event.dataTransfer.effectAllowed = "move";
      event.dataTransfer.setData("text/plain", node.id);
    });
    node.addEventListener("dragend", () => {
      node.classList.remove("dragging");
      draggedNode = null;
    });
    node.addEventListener("dragover", (event) => event.preventDefault());
    node.addEventListener("drop", (event) => {
      event.preventDefault();
      const sourceId = event.dataTransfer.getData("text/plain");
      const sourceNode = document.getElementById(sourceId);
      if (!sourceNode || !draggedNode || sourceNode === node) return;
      const nodes = [...graphCanvas.querySelectorAll(".graph-node")];
      const sourceIndex = nodes.indexOf(sourceNode);
      const targetIndex = nodes.indexOf(node);
      graphCanvas.insertBefore(
        sourceNode,
        sourceIndex < targetIndex ? node.nextSibling : node
      );
      drawGraphConnections();
    });
    node.addEventListener("input", updateSignalReadouts);
    node.addEventListener("change", updateSignalReadouts);
  }

  document.querySelectorAll(".graph-node").forEach(attachGraphNode);

  let nextDynamicNodeNumber = 1;
  function addGraphPort(node, portName, direction, type, side, verticalPercent) {
    const port = document.createElement("button");
    const id = `${node.id}-${portName}`;
    port.type = "button";
    port.className = `graph-port ${direction}`;
    port.id = id;
    port.dataset.port = id;
    port.dataset.portName = portName;
    port.dataset.direction = direction;
    port.dataset.type = type;
    port.dataset.side = side;
    port.setAttribute("aria-label", `${portName} ${direction} (${type})`);
    if (Number.isFinite(verticalPercent)) {
      port.style.top = `${verticalPercent}%`;
    }
    node.appendChild(port);
  }

  function createGraphNode(kind) {
    const nodeId = `graph-added-${kind}-${nextDynamicNodeNumber++}`;
    const number = String(graphCanvas.querySelectorAll(".graph-node").length + 1)
      .padStart(2, "0");
    const node = document.createElement("article");
    node.id = nodeId;
    node.className = "graph-node";
    node.dataset.dynamicNode = "true";
    node.dataset.nodeType = kind;
    node.dataset.domain = kind === "feature-select" ? "music" : "signal";
    node.dataset.inspector = kind;
    node.draggable = true;
    node.tabIndex = 0;
    node.setAttribute("role", "group");

    const templates = {
      "feature-select": {
        title: "Feature → Scalar",
        type: "SIGNAL",
        body: '<div class="graph-node-body">Select one audio band' +
          '<div class="graph-control"><select data-control="channel" aria-label="Feature channel">' +
          '<option value="bass">Bass</option><option value="mids">Mids</option>' +
          '<option value="highs">Treble</option><option value="amplitude">Amplitude</option>' +
          '</select></div><div class="graph-control-label"><span>Value</span>' +
          '<span class="graph-control-value" data-node-result>—</span></div></div>',
        ports: [
          ["features", "input", "features", "left", null],
          ["value", "output", "scalar", "right", null]
        ]
      },
      "signal-source": {
        title: "Internal Signal",
        type: "SOURCE",
        body: '<div class="graph-node-body">Constant, time, or oscillator' +
          '<div class="graph-control"><select data-control="kind" aria-label="Signal source">' +
          '<option value="constant">Constant</option><option value="sine">Sine</option>' +
          '<option value="time">Time ramp</option></select></div>' +
          '<div class="graph-control"><input data-control="value" type="range" min="0" max="1" ' +
          'step="0.01" value="0.5" aria-label="Signal value"></div>' +
          '<div class="graph-control"><input data-control="frequency" type="range" min="0.1" max="4" ' +
          'step="0.1" value="0.5" aria-label="Signal frequency"></div>' +
          '<div class="graph-control-value" data-node-result>—</div></div>',
        ports: [["value", "output", "scalar", "right", null]]
      },
      "scalar-math": {
        title: "Scalar Math",
        type: "MATH",
        body: '<div class="graph-node-body">Apply an operation' +
          '<div class="graph-control"><select data-control="operation" aria-label="Math operation">' +
          '<option value="add">Add</option><option value="multiply">Multiply</option>' +
          '<option value="subtract">Subtract</option><option value="divide">Divide</option>' +
          '<option value="power">Power</option><option value="min">Minimum</option>' +
          '<option value="max">Maximum</option><option value="abs">Absolute</option>' +
          '<option value="sin">Sine</option><option value="cos">Cosine</option>' +
          '<option value="sqrt">Square root</option><option value="clamp01">Clamp 0–1</option></select></div>' +
          '<div class="graph-control-value" data-node-result>—</div></div>',
        ports: [
          ["a", "input", "scalar", "left", 32],
          ["b", "input", "scalar", "left", 68],
          ["value", "output", "scalar", "right", null]
        ]
      },
      "vector-compose": {
        title: "Vector Compose",
        type: "VECTOR",
        body: '<div class="graph-node-body">Combine X and Y scalars' +
          '<div class="graph-control-value" data-node-result>—</div></div>',
        ports: [
          ["x", "input", "scalar", "left", 32],
          ["y", "input", "scalar", "left", 68],
          ["value", "output", "vector", "right", null]
        ]
      },
      "vector-math": {
        title: "Vector Math",
        type: "VECTOR",
        body: '<div class="graph-node-body">Add, subtract, scale, normalize' +
          '<div class="graph-control"><select data-control="operation" aria-label="Vector operation">' +
          '<option value="add">Add</option><option value="subtract">Subtract</option>' +
          '<option value="scale">Scale</option><option value="normalize">Normalize</option>' +
          '</select></div><div class="graph-control-value" data-node-result>—</div></div>',
        ports: [
          ["a", "input", "vector", "left", 28],
          ["b", "input", "vector", "left", 54],
          ["scale", "input", "scalar", "left", 78],
          ["value", "output", "vector", "right", null]
        ]
      }
    };
    const definition = templates[kind];
    if (!definition) {
      graphStatus.textContent = `Unknown block type: ${kind}`;
      return;
    }
    node.setAttribute("aria-label", `${definition.title} node`);
    node.innerHTML =
      `<header class="graph-node-head"><span class="graph-node-number">${number}</span>`
      + `<span class="graph-node-name">${definition.title}</span>`
      + `<span class="graph-node-type">${definition.type}</span>`
      + `<button class="node-remove" type="button" aria-label="Remove ${definition.title} block">×</button></header>`
      + definition.body;
    definition.ports.forEach((port) => {
      addGraphPort(node, port[0], port[1], port[2], port[3], port[4]);
    });
    graphCanvas.appendChild(node);
    graphNodePositions.push(node.id);
    attachGraphNode(node);
    drawGraphConnections();
    selectGraphNode(node);
    updateSignalReadouts();
  }

  document.getElementById("add-node").addEventListener("click", () => {
    createGraphNode(document.getElementById("add-node-type").value);
  });

  document.getElementById("run-graph").addEventListener("click", () => {
    if (!graphIsComplete()) return;
    graphRunning = !graphRunning;
    updateGraphState();
  });

  document.getElementById("surface-kind").addEventListener("change", (event) => {
    const surfaceName = event.target.selectedOptions[0].text;
    document.getElementById("graph-geometry").querySelector(".graph-node-detail").textContent =
      `${surfaceName} · parameterized source`;
    updateSurfaceDisplay();
  });

  coordinateMapSelect.addEventListener("change", () => {
    updateCoordinateMap();
  });

  document.getElementById("parameter-view").addEventListener("click", () => {
    stage.classList.remove("surface-mode");
    document.getElementById("parameter-view").setAttribute("aria-pressed", "true");
    document.getElementById("surface-view").setAttribute("aria-pressed", "false");
    updateSurfaceDisplay();
  });

  document.getElementById("surface-view").addEventListener("click", () => {
    if (!hasConnection("port-surface-out", "port-geometry-transform-in")
        || !hasConnection("port-geometry-transform-out", "port-preview-surface")) {
      graphStatus.textContent = "Connect the Surface Geometry node to Preview first";
      return;
    }
    stage.classList.add("surface-mode");
    document.getElementById("parameter-view").setAttribute("aria-pressed", "false");
    document.getElementById("surface-view").setAttribute("aria-pressed", "true");
    updateSurfaceDisplay();
  });

  const partitionToggle = document.getElementById("partition-toggle");
  partitionToggle.addEventListener("click", () => {
    const visible = partitionToggle.getAttribute("aria-pressed") !== "true";
    partitionToggle.setAttribute("aria-pressed", String(visible));
    document.getElementById("partition-layer").style.display = visible ? "block" : "none";
  });

  const pdeToggle = document.getElementById("pde-toggle");
  pdeToggle.addEventListener("click", () => {
    const visible = pdeToggle.getAttribute("aria-pressed") !== "true";
    pdeToggle.setAttribute("aria-pressed", String(visible));
    document.getElementById("simulation-overlay").dataset.pdeVisible = String(visible);
  });

  const caToggle = document.getElementById("ca-toggle");
  caToggle.addEventListener("click", () => {
    const visible = caToggle.getAttribute("aria-pressed") !== "true";
    caToggle.setAttribute("aria-pressed", String(visible));
    document.getElementById("simulation-overlay").dataset.caVisible = String(visible);
  });

  document.getElementById("pde-speed").addEventListener("input", (event) => {
    document.getElementById("pde-speed-value").textContent =
      `${Number(event.target.value).toFixed(1)}x`;
  });

  document.getElementById("pde-step").addEventListener("click", () => {
    if (grayScottFrameCount === 0) return;
    selectedPdeFrame = (selectedPdeFrame + 1) % grayScottFrameCount;
  });

  document.getElementById("ca-step").addEventListener("click", () => {
    if (automataFrames.length === 0) return;
    selectedAutomataFrame = (selectedAutomataFrame + 1) % automataFrames.length;
    document.getElementById("ca-generation").textContent =
      String(selectedAutomataFrame);
  });

  document.getElementById("reset-layout").addEventListener("click", () => {
    graphNodePositions.forEach((id) => graphCanvas.appendChild(document.getElementById(id)));
    drawGraphConnections();
  });

  window.addEventListener("resize", drawGraphConnections);

  function animate() {
    const now = performance.now();
    const elapsed = Math.min(0.1, Math.max(0, (now - previousAnimationTime) / 1000));
    previousAnimationTime = now;
    audioDrive = 0;
    if (!screenMode && analyser && !audio.paused && !audio.ended) {
      analyser.getByteTimeDomainData(waveform);
      analyser.getByteFrequencyData(spectrum);
      let squareSum = 0;
      for (let index = 0; index < waveform.length; index += 1) {
        const sample = (waveform[index] - 128) / 128;
        squareSum += sample * sample;
      }
      const amplitude = Math.sqrt(squareSum / waveform.length);
      const bass = bandLevel(40, 250);
      const mids = bandLevel(250, 2000);
      const highs = bandLevel(2000, 8000);
      audioDrive = Math.min(1, bass + mids + highs);
      latestAudioSignals = { amplitude, bass, mids, highs };
      setMeter("bass", bass);
      setMeter("mids", mids);
      setMeter("highs", highs);
    }
    if (screenMode) {
      audioDrive = audioIsActive()
        ? Math.min(
            1,
            latestAudioSignals.bass
              + latestAudioSignals.mids
              + latestAudioSignals.highs)
        : 0;
    }

    updateSignalReadouts();
    const pdeSignal = scalarInput("port-pde-rate", null);
    const automataSignal = scalarInput("port-ca-rate", null);
    const feedSignal = scalarInput("port-pde-feed", 0.5);
    const killSignal = scalarInput("port-pde-kill", 0.5);
    document.getElementById("pde-feed-signal").textContent =
      feedSignal === null ? "invalid" : feedSignal.toFixed(2);
    document.getElementById("pde-kill-signal").textContent =
      killSignal === null ? "invalid" : killSignal.toFixed(2);
    const feedIndex = Math.round(
      Math.max(0, Math.min(1, feedSignal === null ? 0.5 : feedSignal))
        * (grayScottFeedPresets.length - 1)
    );
    const killIndex = Math.round(
      Math.max(0, Math.min(1, killSignal === null ? 0.5 : killSignal))
        * (grayScottKillPresets.length - 1)
    );
    const pdeVariantIndex = feedIndex * grayScottKillPresets.length + killIndex;
    const pdeVariantFrames = grayScottVariants.get(pdeVariantIndex) || [];
    const feedCoefficient = grayScottFeedPresets[feedIndex] || 0.035;
    const killCoefficient = grayScottKillPresets[killIndex] || 0.06;
    document.getElementById("pde-feed-value").textContent =
      feedCoefficient.toFixed(3);
    document.getElementById("pde-kill-value").textContent =
      killCoefficient.toFixed(3);
    const defaultRate = 1 + audioDrive * 2;
    const pdeRate = pdeSignal === null
      ? defaultRate
      : Math.max(0.1, Math.min(4, Math.abs(pdeSignal)));
    const automataRate = automataSignal === null
      ? defaultRate
      : Math.max(0.1, Math.min(4, Math.abs(automataSignal)));
    if (graphRunning) {
      simulationTime += elapsed * Number(document.getElementById("pde-speed").value) * pdeRate;
      automataTime += elapsed * automataRate;
    }

    if (audioIsActive()) {
      const { amplitude, bass, mids, highs } = latestAudioSignals;
      if (graphRunning && branchIsActive("vector")) {
        const response = Number(sensitivity.value);
        const motionControl = scalarInput("port-vector-motion", null);
        const hueControl = scalarInput("port-vector-hue", null);
        const scaleControl = scalarInput("port-vector-scale", null);
        const vectorControl = vectorInput("port-preview-offset");
        const rotation = motionControl === null
          ? response * (bass * 20 + mids * 11 - highs * 7)
          : Math.max(-180, Math.min(180, motionControl * 36));
        const scale = scaleControl === null
          ? Math.max(0.72, Math.min(
              1.5, 0.88 + amplitude * 0.55 * response + bass * 0.18 * response))
          : 0.65 + Math.max(0, Math.min(1, scaleControl)) * 0.8;
        const offsetX = vectorControl ? (vectorControl.x - 0.5) * 0.18 : 0.0;
        const offsetY = vectorControl ? (vectorControl.y - 0.5) * 0.18 : 0.0;
        visual.setAttribute(
          "transform",
          `translate(${centerX + offsetX} ${centerY + offsetY}) rotate(${rotation}) scale(${scale}) translate(${-centerX} ${-centerY})`
        );
        const hue = hueControl === null
          ? null
          : ((hueControl % 1) + 1) % 1 * 360;
        visual.style.stroke = hue === null
          ? paletteColor(highs, mids)
          : `hsl(${hue} 82% 65%)`;
        visual.style.strokeWidth = String(0.0015 + amplitude * 0.004);
      }
    }

    const pdeActive =
      branchIsActive("gray-scott")
      && pdeToggle.getAttribute("aria-pressed") === "true"
      && pdeVariantFrames.length > 0;
    const caActive =
      branchIsActive("automata")
      && caToggle.getAttribute("aria-pressed") === "true"
      && automataFrames.length > 0;
    const pdeFrame = pdeActive
      ? (selectedPdeFrame + Math.floor(simulationTime * 2)) % pdeVariantFrames.length
      : -1;
    const caFrame = caActive
      ? (selectedAutomataFrame + Math.floor(automataTime * 2)) % automataFrames.length
      : -1;
    grayScottFrames.forEach((frame) => {
      frame.style.display = Number(frame.dataset.variant) === pdeVariantIndex
        && Number(frame.dataset.frame) === pdeFrame
          ? "block"
          : "none";
    });
    automataFrames.forEach((frame, index) => {
      frame.style.display = index === caFrame ? "block" : "none";
    });
    document.getElementById("pde-frame-status").textContent =
      grayScottFrameCount === 0
        ? "No solver frames"
        : `F ${feedCoefficient.toFixed(3)} · K ${killCoefficient.toFixed(3)} · snapshot ${Math.max(0, pdeFrame) + 1} / ${pdeVariantFrames.length}`;
    if (automataFrames.length > 0) {
      document.getElementById("ca-generation").textContent = String(Math.max(0, caFrame));
    }
    document.getElementById("partition-layer").style.display =
      partitionToggle.getAttribute("aria-pressed") === "true"
        && hasConnection("port-geometry-out", "port-partition-in")
        ? "block"
        : "none";
    const surfaceActive =
      hasConnection("port-surface-out", "port-geometry-transform-in")
      && hasConnection("port-geometry-transform-out", "port-preview-surface");
    if (!surfaceActive && stage.classList.contains("surface-mode")) {
      stage.classList.remove("surface-mode");
      document.getElementById("parameter-view").setAttribute("aria-pressed", "true");
      document.getElementById("surface-view").setAttribute("aria-pressed", "false");
    }
    document.getElementById("simulation-overlay").style.display =
      pdeFrame >= 0 || caFrame >= 0 || partitionToggle.getAttribute("aria-pressed") === "true"
        ? "block"
        : "none";
    updateSurfaceDisplay();
    const vectorConnected = branchIsActive("vector");
    const affineMapSelected = coordinateMapSelect.value === "affine";
    identitySvg.style.display =
      !stage.classList.contains("surface-mode")
      && !affineMapSelected
      && vectorConnected
        ? "block"
        : "none";
    affineSvg.style.display =
      !stage.classList.contains("surface-mode")
      && affineMapSelected
      && vectorConnected
        ? "block"
        : "none";
    requestAnimationFrame(animate);
  }

  document.getElementById("volume").dispatchEvent(new Event("input"));
  masterIntensity.dispatchEvent(new Event("input"));
  updateGraphState();
  updatePlaybackState();
  updateCoordinateMap();
  selectGraphNode(document.getElementById("graph-source"));
  drawGraphConnections();
  if (screenMode) {
    if (window.opener) {
      window.opener.postMessage({
        type: "patternsurface-screen-ready",
        screenSessionId
      }, "*");
      window.setTimeout(() => {
        if (!screenConnected) {
          document.getElementById("screen-connection").textContent =
            "Waiting for the control desk to sync audio and visuals...";
        }
      }, 1800);
    } else {
      document.getElementById("screen-connection").textContent =
        "Open this screen from the control desk to sync audio and visuals.";
    }
  } else {
    window.setInterval(sendScreenState, 50);
  }
  requestAnimationFrame(animate);
})();
</script>
</body>
</html>
)HTML";

    output << document.str();
    if (!output) {
        return Result<std::size_t>::failure({
            ErrorCode::io_failure,
            Severity::error,
            "Failed while writing the reactive visualizer HTML."
        });
    }
    return Result<std::size_t>::success(rendered.value());
}

}  // namespace pattern
