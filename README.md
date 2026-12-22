# DX12Renderer

DirectX 12 renderer developed during the Chaos DirectX 12 Ray Tracing Course 2026.

## Features

- Selects the first hardware GPU that supports DirectX Raytracing (DXR); if none does, falls back to WARP, Microsoft's software D3D12 implementation, which supports DXR in its NuGet version
- Uses the D3D12 Agility SDK runtime shipped with the program
- Shows the selected adapter in the window title
- Enables the D3D12 debug layer in Debug builds
- Qt main window with a viewport widget
- Renders directly into the viewport through a DXGI swap chain with 2 buffers (FLIP_DISCARD)
- Ray tracing with acceleration structures: a bottom-level acceleration structure (BLAS) built from the scene's triangles and a top-level acceleration structure (TLAS) with one instance of it
- Ray tracing shaders compiled at runtime with DXC (lib_6_5): the ray generation shader traces a camera ray per pixel (camera at the origin looking towards -Z, image plane 1 unit in front); the closest hit shader colors each triangle by its primitive index; the miss shader returns gray
- Ray tracing pipeline: global root signature (TLAS SRV and output UAV), state object with ray generation, closest hit and miss libraries and a hit group, shader binding table with ray generation, miss and hit group records
- Loads the geometry from `scenes\scene.crtscene` (JSON, parsed with RapidJSON); without a scene file, renders a star made of 10 triangles
- Copies the ray tracing result into the swap chain back buffer every frame
- Button in the status bar to toggle between ray tracing and rasterization
- Rasterization: draws a triangle with the GPU rendering pipeline: root signature, graphics pipeline state, viewport and scissor rectangle
- Passes the frame index and the camera offset to the rasterization shaders as root constants; the triangle rotates, changes color every 50 frames, and can be panned by dragging with the left mouse button
- Rendering loop driven by a QTimer, running whenever the Qt event loop is idle
- FPS counter in the status bar, updated every second by a separate QTimer
- Waits for the GPU to finish before the window closes

## Requirements

- Windows 10 or later, x64
- GPU with Direct3D 12 support; ray tracing runs on the GPU if it supports DXR, otherwise on the CPU through WARP
- Visual Studio 2022 with the "Desktop development with C++" workload
- Python 3, available as `python` in PATH (used by the build events)
- Qt 6.11.3 for MSVC 2022 64-bit

## Setup

Qt is not stored in the repository. Install Qt 6.11.3 (MSVC 2022 64-bit) with the Qt Online Installer, then copy these folders from `C:\Qt\6.11.3\msvc2022_64` into `third_party\Qt6`:

```
bin
include
lib
plugins
qml
```

These libraries are included in the repository and need no setup:

- `third_party\d3dx12`: the D3D12 headers and `d3dx12` helpers from [DirectX-Headers](https://github.com/microsoft/DirectX-Headers)
- `third_party\rapidjson`: [RapidJSON](https://github.com/Tencent/rapidjson), used to parse `.crtscene` files

The NuGet packages listed in `packages.config` are restored by Visual Studio automatically on the first build:

- `Microsoft.Direct3D.D3D12`: the Agility SDK runtime (`D3D12Core.dll`)
- `Microsoft.Direct3D.WARP`: WARP with DXR support (`d3d10warp.dll`)
- `Microsoft.Direct3D.DXC`: the DXC shader compiler (`dxcompiler.dll`, `dxil.dll`)

## Building

1. Open `DX12Renderer.sln`
2. Select `Release | x64` or `Debug | x64`
3. Build > Build Solution

- C++ standard: C++17
- Output: `bin\Release` or `bin\Debug`
- Intermediate files: `obj\x64\Release` or `obj\x64\Debug`
- The pre-build event runs Qt's moc for the classes listed in `scripts\gen_prebuild_cmd.py` and writes the results to `src\qtgen`
- The rasterization shaders in `src\shaders` are compiled with Shader Model 6.3 into `obj\x64\<Configuration>\CompiledShaders\<Name>.hlsl.h`, which `Renderer.cpp` includes
- `src\shaders\ray_tracing_shaders.hlsl` does not participate in the build; it is compiled by the program at runtime
- The NuGet packages copy `D3D12\D3D12Core.dll` and `WARP\d3d10warp.dll` into the output folder
- The post-build event copies the Qt DLLs, the `platforms` and `styles` plugins, the DXC DLLs, the ray tracing shader and the `.crtscene` files from `scenes` next to the executable through `scripts\postbuild.py`

When adding a new class with `Q_OBJECT`, add its header name to `moc_files` in `scripts\gen_prebuild_cmd.py`, build once, then add the generated `src\qtgen\moc_<Name>.cpp` to the project.

After editing only `ray_tracing_shaders.hlsl` or a scene file, use Build > Rebuild Solution, so the post-build event copies the new version.

## Running

From Visual Studio: Debug > Start Without Debugging (Ctrl+F5). Use Release for a representative FPS. In Debug, start with F5 to see the selected adapter and the D3D12 debug layer messages in the Output window.

The window starts in ray tracing mode and shows the geometry of `scenes\scene.crtscene`, each triangle in its own color; without that file, it shows a star made of 10 triangles. To render another scene, replace `scene.crtscene` in the `scenes` folder next to the executable and restart the program.

Click the button at the bottom left to switch between ray tracing and rasterization. In rasterization mode, drag with the left mouse button to pan the camera. The FPS is shown at the bottom right. Close the window to quit.

On a machine without a DXR GPU, the window title shows `Microsoft Basic Render Driver (WARP)`, and ray tracing runs on the CPU, at a lower FPS.

The program takes no command line arguments.

Prebuilt executables are available under [Releases](https://github.com/Cvetelinavll/chaos-dx12/releases). The release builds need the Microsoft Visual C++ Redistributable (x64).

## Project structure

| Path | Purpose |
|---|---|
| `src/DX12Renderer.cpp` | Entry point: creates the Qt application and `MyApp`; exports the Agility SDK version and path |
| `src/MyApp.h`, `src/MyApp.cpp` | Links GUI and renderer: rendering loop, FPS calculation, render mode toggle, startup and shutdown |
| `src/MainWindow.h`, `src/MainWindow.cpp` | Main window: viewport and status bar with the render mode button and the FPS |
| `src/ViewportWidget.h` | Viewport widget; provides its native window handle (HWND) for the swap chain and reports mouse drags |
| `src/Renderer.h`, `src/Renderer.cpp` | DirectX 12 renderer: adapter selection with WARP fallback, swap chain, rasterization pipeline, acceleration structures and ray tracing pipeline, frame rendering and presenting, GPU synchronization |
| `src/SceneLoader.h`, `src/SceneLoader.cpp` | Reads the triangles of a `.crtscene` file |
| `src/shaders/` | HLSL shaders: `ConstColorVS.hlsl` and `ConstColor.hlsl` (rasterization, compiled at build time), `ray_tracing_shaders.hlsl` (ray tracing, compiled at runtime) |
| `scenes/` | `.crtscene` scene files, copied next to the executable |
| `scripts/` | Build event scripts (moc, copying Qt and DXC DLLs, the ray tracing shader and the scenes) |
| `packages.config` | NuGet packages: Agility SDK, WARP, DXC |
| `third_party/d3dx12/` | D3D12 headers and `d3dx12` helpers from DirectX-Headers (MIT license) |
| `third_party/rapidjson/` | RapidJSON (MIT license) |
| `third_party/Qt6/` | Qt 6, copied locally, not in git |
| `bin/`, `obj/`, `src/qtgen/`, `packages/` | Build output, generated files and restored NuGet packages, not in git |

## Lecture branches

Each lecture is developed in its own branch, based on the previous one. `main` always contains the latest finished lecture.

| Branch | Release | Content |
|---|---|---|
| `lecture-01` | | Enumerate GPU adapters with DXGI |
| `lecture-02` | v0.2 | Device, command queue, allocator and command list; Renderer class |
| `lecture-03` | v0.3 | Render target, readback buffer, fence, multiple frames; review fixes; repository restructure; Qt linked |
| `lecture-04` | v0.4 | Qt main window, viewport, QTimer rendering loop, FPS counter |
| `lecture-05` | v0.5 | Swap chain with 2 buffers presenting into the viewport, RTV descriptor heap, back buffer tracking |
| `lecture-07` | v0.7 | Triangle with the GPU pipeline: vertex buffer, HLSL shaders, root signature, pipeline state, viewport; moving, checker pattern and rotating triangle |
| `lecture-09` | v0.9 | Root constants: frame index for rotation and color in the shaders; camera panning with the mouse; vertex buffer in a default heap |
| `lecture-11` | v0.11 | Ray tracing: DXR adapter selection with WARP fallback, Agility SDK, global root signature, state object, shader binding table, camera rays colored by direction; toggle between ray tracing and rasterization |
| `lecture-13` | v0.13 | Acceleration structures: BLAS and TLAS, TraceRay with closest hit and miss shaders, hit group, star made of 10 triangles, `.crtscene` geometry loading |

Lectures 6, 8, 10, 12 and 14 have no branch, because it's not needed.