# Build and test

The project produces a 64-bit Windows VST3 audio effect and a standalone application.

## Requirements

- Windows x64
- Visual Studio 2022 with **Desktop development with C++** and a Windows SDK
- CMake 3.22 or newer
- Git and network access if CMake fetches JUCE

## Build the plugin

Run these commands from the repository root in PowerShell.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target TakeformVocal_VST3
```

The complete bundle is at `build/TakeformVocal_artefacts/Release/VST3/tijawisounds.vst3`. Use the [FL Studio installation steps](../README.md#install-in-fl-studio) to load it.

CMake fetches JUCE at the pinned `8.0.12` tag. To use an existing JUCE 8.0.12 checkout or the JUCE archive from the packaged source release, extract the archive if needed and point CMake at the directory containing JUCE’s root `CMakeLists.txt`.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DTAKEFORM_JUCE_DIR=C:/path/to/JUCE-8.0.12"
```

## Run without a DAW

The same build also produces a standalone application:

- `build/TakeformVocal_artefacts/Release/Standalone/tijawisounds.exe`

Double-click it, open **Options** to select your audio input and output devices, then play or sing into the input. The standalone uses the same editor and processing as the VST3, so it is the fastest way to try the interface and listen to the chain without FL Studio.

If CMake cannot find Visual Studio (for example when Visual Studio is installed outside the default location), build from a Developer PowerShell with Ninja:

```powershell
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target TakeformVocal_Standalone
```

## Run the smoke tests

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DTAKEFORM_BUILD_CHECKS=ON
cmake --build build --config Release --target TakeformCheck
& ".\build\TakeformCheck_artefacts\Release\Takeform Check.exe"
```

Give the test executable an absolute output directory to exercise preset file I/O, render the editor preview, and regenerate the artist roster.

```powershell
$checkOutput = (New-Item -ItemType Directory -Path ".\build\checks" -Force).FullName
& ".\build\TakeformCheck_artefacts\Release\Takeform Check.exe" $checkOutput
```

For the optional hosted-plugin tests, pass two additional paths after the output directory. Use the installed Auto-Tune Pro VST3 first and a compatible VST3 that passes audio, such as Auto-Key, second. The tests check pitch correction, audio through the rack, and rack state recall. Hosted plugins must be installed and licensed separately.

## Source map

| Location | Responsibility |
| --- | --- |
| [Source/Presets.cpp](../Source/Presets.cpp) | Factory chains, artist settings, and typed direction matching |
| [Source/Chain.cpp](../Source/Chain.cpp) | Built-in pitch correction, tone, dynamics, and spatial processing |
| [Source/Processor.cpp](../Source/Processor.cpp) | Signal routing, dry alignment, parameter state, and preset files |
| [Source/Rack.cpp](../Source/Rack.cpp) | Local VST3 discovery, hosting, bypass, and state |
| [Source/Editor.cpp](../Source/Editor.cpp) | Interface, preset browser, and rack controls |
| [Tests/HostCheck.cpp](../Tests/HostCheck.cpp) | Native smoke tests and optional hosted-plugin checks |
