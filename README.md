# LBGD

Industrial desktop application foundation using Qt Widgets and ElaWidgetTools.

## Development baseline

- Qt 6.6.3 MSVC x64 (exact version: Ela uses Qt private APIs).
- Visual Studio C++ x64 tools and Windows SDK. Tested with VS2022 / MSVC 14.44.
- CMake 3.21+ and Ninja for the command-line presets.
- C++17.

## Qt Creator

Open the root CMakeLists.txt and select the Qt 6.6.3 MSVC x64 Kit.
Use a separate build directory for each Qt version and configuration.
Do not use the previous Qt 6.12 build directory.

## Command line (Windows)

Open an x64 Native Tools Command Prompt for Visual Studio.
Ensure cmake and ninja are on PATH. Set QT_ROOT to the local Qt directory:

```bat
set QT_ROOT=C:\path\to\Qt\6.6.3\msvc2019_64
build-ela.cmd
```

The tracked CMakePresets.json contains no machine-specific paths.
Local overrides can go in CMakeUserPresets.json, which is ignored by Git.
Output: build/windows-release/LBGD.exe.

Qt Creator supplies the Qt runtime environment when running the application.
To run from Explorer, deploy with the matching Qt 6.6.3 windeployqt tool.
ElaWidgetTools.dll is automatically copied next to LBGD.exe after building.

## Structure

- main.cpp: Qt / Ela initialization and initial dark theme.
- mainwindow.h/.cpp: window shell, three placeholder pages, theme switch.
- third_party/ElaWidgetTools: verified dependency source and original MIT license.
- mainwindow.ui: retained original Designer file, currently unused.

No device connections or workspace dragging are implemented yet.

## Git workflow

Keep main buildable. Use feat/<name> or fix/<name> for focused changes.
Commit each coherent, validated change. Merge after checking the build and relevant UI.
Never commit device passwords, RTSP credentials, local settings, logs or build output.
Keep small anonymized example configurations separate from real device configuration.
The application has no selected redistribution license yet; third-party licenses remain applicable.
