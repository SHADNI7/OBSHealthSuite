# OBS Stability Doctor — build and verification

This module is an independent OBS 33.0.3 Windows x64 plugin. The plugin
does not require another HUD. The matching OBS installation already supplies
Qt 6.11.1 and the OBS runtime DLLs; they are not bundled in the release.
No OBS recording, streaming, scene, profile, encoder, source, service, or
network settings are changed by the build scripts.

## Windows x64 build (MSVC)

Prerequisites: existing licensed Visual Studio 2022 Build Tools (C++ x64),
Windows SDK, CMake 3.24+, PowerShell, curl, tar, and an existing OBS 33.0.3
Windows x64 installation. The compiler must use the MSVC ABI and release
DLL runtime (/MD); MinGW-built Qt C++ objects are ABI-incompatible.

Use a VS 2022 x64 Native Tools PowerShell from this source directory:

```powershell
.\build.ps1 -Sdk "$PWD/sdk" -Bin "C:\Program Files\obs-studio\bin\64bit" -BuildDir "$PWD/build-doctor" -RunTests
```

This downloads the tagged OBS source and matching Qt dependency archive,
verifies both SHA-256 values before extraction, and generates import libraries
from the actual installed OBS x64 DLL exports in the isolated build directory.
An existing, exact matching and previously verified SDK can be reused read-only:

```powershell
.\build.ps1 -Sdk "D:\existing-verified-sdk" -UseExistingSdk -Bin "C:\Program Files\obs-studio\bin\64bit" -BuildDir "$PWD/build-doctor" -RunTests
```

Use a new empty build directory for a different source tree. No system
compiler installation, elevation, execution-policy bypass, OBS launch,
or live plugin installation occurs. The original OBS files are inspected
only as inputs. If PowerShell execution is restricted, use the authorized
native developer shell procedure on your system rather than disabling protection.

Outputs:
- `build-doctor/Release/obs-stability-doctor.dll`
- `build-doctor/stage/obs-stability-doctor/obs-stability-doctor.dll`
- `build-doctor/stage/obs-stability-doctor/data/` (empty if no data needed)

Optional tests are added only when their source files exist. The
`doctor-core-test` target links QtCore and exercises data/rules/report logic
without loading OBS. The optional `doctor-ui-test` uses Qt Widgets with
the native windows Qt platform on Windows (required to verify installed-font enumeration) and offscreen on Linux. Headless Windows builds may explicitly configure CMake with `-DDOCTOR_TEST_QPA=minimal`; font enumeration is then capability-limited, not an actual Windows font-picker test. The math and observation-state fixtures require no Qt. The live model fixture checks profile JSON migration, presentation reset, 120-point ring, 25-second recommendation expiry and report scope. The selection fixture validates mask migration, disabled evidence rules and report coverage; the background fixture checks 24 theme/mode/width combinations. The system rules fixture tests sustained disk/RAM pressure. Linux-only profile/Collector fixtures mock OBS public APIs and do not load OBS. `-RunTests` runs them; `-SkipTests` omits tests.
The Windows build script itself does not run the plugin module or OBS.

To package a manual installation, use the staged plugin directory as a
unit. According to the OBS 33.0.3 plugin loader, the normal machine-wide
location is:

`%ProgramData%\obs-studio\plugins\obs-stability-doctor\obs-stability-doctor.dll`

For Portable OBS, use the plugin folder under the OBS root:

`<OBS root>\plugins\obs-stability-doctor\obs-stability-doctor.dll`

The source archive build creates these relative paths but never writes to
either location. Manual installation requires closing OBS first, copying
only this plugin directory to the appropriate location, and reopening OBS.
Do not place duplicate binaries into old and new OBS plugin folders.

## Cloud / Linux syntax and unit tests

The Windows-bound module cannot be loaded by this Linux command. With a
native Qt dev SDK and the source headers set up in the cloud workspace:

```sh
DOCTOR_TEST_SDK=/path/to/verified-sdk ./check-linux.sh .
```

The helper performs a Linux C++20 syntax compile against official OBS
33.0.3 headers, then compiles and runs the standalone QtCore and optionally
QtWidgets tests using native Qt 6.8.2. This is not a Windows SDK validation,
MSVC link test, or a live OBS test. On another Linux development environment
with a complete Qt package configuration, an alternative is
`cmake -S . -B build-tests -DDOCTOR_BUILD_PLUGIN=OFF` followed by
`cmake --build build-tests` and `ctest --test-dir build-tests --output-on-failure`.

Live CPU overhead, plugin load/unload, graphics rendering and real capture
stability require separate controlled Windows/OBS testing. Unit tests and
headless previews cannot establish the real overhead.

## Measurement boundaries

The doctor is an observer. The stress/observation mode measures the
existing workload over the selected interval rather than creating fake CPU,
GPU, disk, or network load. It does not start/stop outputs, alter scene
items, change bitrates/encoders, or adjust device/Windows settings. Suggested
actions must be carried out separately by the operator.

- OBS render lag and encoder skipped frames are distinct pipeline measures.
  Count deltas only within a continuous counter/session and label unavailable
  values as unknown rather than silently displaying zero.
- Output connection time is the connection startup measurement, not continuous
  ping/RTT, latency to viewers, or proof of network speed. Network congestion
  and dropped output frames are output-dependent; a local recording cannot
  establish streaming network reliability.
- OBS does not expose a universal reliable live audio-buffer depth, audio
  drop/glitch count, per-encoder queue depth, device temperature, or thermal/
  power-throttle state. Unavailable metrics must be marked N/A, not inferred
  as facts from CPU or GPU utilization. Audio levels, silence and clipping
  (when separately measured) do not establish device stability.
- Process/system CPU and GPU counters have different scopes. Windows PDH
  availability varies by driver, device, session and counter; first samples
  can be unavailable. A correlation is not proof of cause. Distinguish
  measured values from hypotheses and recommendations.
- Stress reports describe the observed window, not a guarantee of
  future system stability. Do not equate no observed errors with proof of
  absence. Keep any export local and omit secrets, account tokens, stream keys,
  log content or private paths unless specifically required and approved.

## Primary references and pinned dependencies

- Official OBS 33.0.3 source archive:
  https://github.com/obsproject/obs-studio/archive/refs/tags/33.0.3.tar.gz
  SHA256 `b0eff217a972e1dd9951ce24d66595c723dde847461b16de07eb33d75ec34659`.
- Matching official Qt Windows x64 dependencies:
  https://github.com/obsproject/obs-deps/releases/download/2026-10-23/windows-deps-qt6-2026-10-23-x64.zip
  SHA256 `78cd7a138464bb6edcdd3b85fcd63a5a7c69e369629963f3bc395bab74fb3f47`.
- OBS 33.0.3 plugin loader:
  https://github.com/obsproject/obs-studio/blob/33.0.3/frontend/plugin-manager/PluginModuleLoader_Windows.cpp
- API headers at exact source tag:
  https://github.com/obsproject/obs-studio/blob/33.0.3/libobs/obs.h
  and https://github.com/obsproject/obs-studio/blob/33.0.3/frontend/api/obs-frontend-api.h
- OBS API references: https://docs.obsproject.com/reference-core,
  https://docs.obsproject.com/reference-outputs,
  https://docs.obsproject.com/reference-frontend-api,
  https://docs.obsproject.com/reference-libobs-media-io.
- Windows PDH counter APIs:
  https://learn.microsoft.com/en-us/windows/win32/api/pdh/nf-pdh-pdhgetformattedcounterarrayw
  and https://learn.microsoft.com/en-us/windows/desktop/perfctrs/using-the-pdh-functions-to-consume-counter-data

Source: GPL-2.0; see LICENSE. OBS and Qt are independently licensed
third-party dependencies and are not repackaged here.

Windows V1.2 adds `doctor-system-poll-test`: it samples only system Disk/RAM
via Windows PDH/PSAPI for approximately 3.3 seconds. It starts no OBS process,
scene, recording or test workload and writes no files; reports valid readings
or explicit N/A. A missing backend is not evidence that the actual sensor works.

## 1.4.1 additions
New focused fixtures cover main dock drag, 40 stable metric choices, cumulative frames and resets, warning cadence/cooldown and synchronized graph inspector, compact per-profile comparisons, retired Favorites backup, incident signal classification/frozen timeline, floating-only and independent popout pin/geometry, advanced physical disk/CPU/VRAM parser/math/selection, and ten theme palettes. Windows-specific read-only `doctor-advanced-windows-test` samples actual OS providers twice without OBS or synthetic hardware load; missing values are legitimate, not invented. `test_stream_incident_observer.cpp` is a Linux standalone mock ABI fixture against official libobs headers, not linked to the production OBS DLL.
