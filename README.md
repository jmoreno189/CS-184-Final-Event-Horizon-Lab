# Event Horizon Lab

A C++20/OpenGL application for exploring Schwarzschild gravitational lensing, null geodesics, volumetric accretion disks, scientific spacetime visualizations, and a curved-ray game.

## Rendering modes

- **Relativistic Camera:** a GLSL fragment shader numerically integrates one Schwarzschild null geodesic per pixel and shades the black-hole shadow, lensed environment, accretion disk, and Photon Darts target.
- **Photon Laboratory:** a double-precision CPU RK4 tracer stores the selected ray and renders it as a manipulable 3D trajectory with live diagnostics.

## Accretion disk

- Finite-thickness volumetric emission and absorption.
- Multiple disk crossings and secondary lensed images.
- Thin-disk-inspired temperature profile.
- Spiral/turbulent structure.
- Approximate relativistic Doppler beaming and gravitational redshift.

## Ray inspector and animation

- Hover preview with outcome, impact parameter, minimum radius, winding, and steps.
- Click to pin the photon corresponding to a screen direction.
- Shift-click to preserve up to 32 ray trajectories.
- Neighboring-ray fan.
- Arc-length-parameterized slowed photon motion.
- Synchronized 3D and main-image educational overlays.
- Null, energy, and angular-momentum diagnostics.

## Photon Darts

- The target is intersected by the same curved geodesics on CPU and GPU.
- The dartboard is gravitationally lensed and may be distorted or multiply imaged.
- Bullseye and ring scores, winding bonus, photon-sphere bonus, and capture penalty.
- Optional moving/spinning target and challenge mode.

## Geometry laboratory

The right panel switches among:

1. Photon Trajectory.
2. Fixed-`z` curvature slice colored by Schwarzschild curvature falloff.
3. Upper/lower Flamm embedding sheets.
4. Dartboard Arena.

## Build on Windows

Requirements:

- Visual Studio with **Desktop development with C++**.
- CMake 3.20 or newer.
- Git for Windows.
- Internet access during the first configure for CMake `FetchContent` dependencies.

From Command Prompt or PowerShell in this folder:

```bat
clean_rebuild_windows.bat
run_windows.bat
```

## Folder map

```text
EventHorizonLab-v1.3-Cinematic-Fidelity/
├── assets/
│   ├── deep_space_gallery.pfm
│   └── deep_space_gallery_preview.png
├── shaders/
│   ├── black_hole.frag
│   ├── temporal_accumulate.frag
│   ├── bright_pass.frag
│   ├── bloom_downsample.frag
│   ├── bloom_upsample.frag
│   ├── composite.frag
│   ├── fullscreen.vert
│   ├── trajectory.vert
│   └── trajectory.frag
├── src/
│   ├── AppState.h
│   ├── BlackHoleRenderer.*
│   ├── ImageIO.*
│   ├── Schwarzschild.*
│   ├── TrajectoryRenderer.*
│   ├── Gui.*
│   ├── Framebuffer.*
│   ├── GpuTimer.*
│   ├── ShaderProgram.*
│   └── main.cpp
├── tests/PhysicsSmokeTest.cpp
├── docs/
├── CMakeLists.txt
└── *_windows.bat
```