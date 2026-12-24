# vnetestbed CMake modules

Project-specific CMake helpers for [vnetestbed](../README.md). The shared VertexNova modules (`ProjectSetup`, `ProjectWarnings`, `VneUseDep`, ...) live in the [vnecmake](vnecmake/README.md) submodule under `cmake/vnecmake/modules/`.

## Include order

The root `CMakeLists.txt` sets up the project and paths, then loads the modules in this order. Each module uses only what the modules before it set.

```text
project(vnetestbed), paths, ProjectSetup
  -> VneTestbedOptions           options, DEV / CI presets
  -> VneTestbedPlatform          VNE_TARGET_PLATFORM, VNE_PLATFORM_*
  -> VneTestbedDeps              VertexNova libraries, glfw, glad, ImGui
       -> VneTestbedImgui        builds the imgui target from deps/external/imgui
  -> VneTestbedBackend           VNE_TESTBED_OPENGL / VNE_TESTBED_OPENGLES
  -> VneTestbedInstrumentation   coverage, sanitizers, TestbedSanitizers
  -> VneTestbedTargetHelpers     TestbedWarnings, TestbedBuildSettings
  -> VneTestbedLogo              logo PNG and macOS .icns
  -> config.h, src/, tests/, samples/
  -> VneTestbedDocs              vnetestbed_doc_doxygen
  -> VneTestbedInstall           install rules
```

## Targets

| Target | Alias |
|--------|-------|
| `vnetestbed` | `vne::testbed` |
| `TestbedWarnings` | `vne::testbed::Warnings` |
| `TestbedBuildSettings` | `vne::testbed::BuildSettings` |
| `TestbedSanitizers` | `vne::testbed::Sanitizers` |
| `imgui` | |

[src/CMakeLists.txt](../src/CMakeLists.txt) lists each header next to its source. To add a file, add it to the list it belongs to.

## Cache options

| Option | Default | Description |
|--------|---------|-------------|
| `VNE_WITH_VNEINTRACTION` | ON | Adds vneinteraction. |
| `VNE_TESTBED_IMGUI` | ON | ImGui layer. Needs glad, glfw and the imgui submodule. |
| `VNE_TESTBED_VNEIO` | ON | Adds vneio for the logo. Needs ImGui and nrrdio. |
| `VNE_TESTBED_OPENGL` | ON on desktop | OpenGL 4.1 backend. |
| `VNE_TESTBED_OPENGLES` | ON on iOS, Android, visionOS, Web | OpenGL ES 3.0 backend. |
| `VNE_TESTBED_DEV` | ON when top-level | Forces tests and samples ON. |
| `VNE_TESTBED_CI` | OFF | Forces `VNE_TESTBED_DEV` and samples OFF, tests ON. |
| `VNE_TESTBED_TESTS` | ON | GoogleTest suite. |
| `VNE_TESTBED_SAMPLES` | OFF | Sample programs. |
| `ENABLE_DOXYGEN` | OFF | Adds `vnetestbed_doc_doxygen`. |
| `ENABLE_COVERAGE` | OFF | gcov/lcov instrumentation. |
| `ENABLE_ASAN` | OFF | AddressSanitizer + UBSan (GCC/Clang, not Windows). |
| `WARNINGS_AS_ERRORS` | OFF | Treats warnings as errors. |

Other input: `VNE_TARGET_PLATFORM`.
