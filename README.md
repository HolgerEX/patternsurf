# PatternSurf

PatternSurf is a C++20 project for creating and visualizing patterns on mathematical surfaces. It provides surface geometry and partitioning, pattern generators, numerical and cellular-automata models, and SVG rendering/export, with a command-line executable.

## Features

- Surface patches for planes, cylinders, spheres, tori, and polyhedra
- Surface partitioning and vector-field pattern generation
- Gray-Scott reaction-diffusion and triangular-mesh numerical components
- Life-like cellular automata
- Reactive visualization and SVG export
- CMake test suites for core geometry, partitioning, generators, boundaries, numerics, automata, and rendering

## Requirements

- CMake 3.25 or newer
- A C++20-compatible compiler

## Build

```sh
cmake -S . -B build
cmake --build build
```

This builds the `pattern_cli` executable and the project libraries. To build and run the test suites:

```sh
ctest --test-dir build --output-on-failure
```

To enable AddressSanitizer and UndefinedBehaviorSanitizer (GCC or Clang):

```sh
cmake -S . -B build -DPATTERNSURF_ENABLE_SANITIZERS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## Project layout

- `include/pattern/` - public C++ headers
- `src/` - geometry, partitioning, generation, simulation, and rendering implementations
- `apps/cli/` - command-line application
- `tests/` - CTest test programs

## Status

PatternSurf is version 0.1.0. The project is under active development.