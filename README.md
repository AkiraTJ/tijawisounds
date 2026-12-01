# tijawisounds

tijawisounds is a vocal effect for 64-bit FL Studio on Windows. Its 80 editable presets include 64 artist-inspired chains. The artist bank and Ask Tijawi run locally.

## Install in FL Studio

1. Extract the Windows ZIP.
2. If you installed Takeform Vocal 1.0, move its old `Takeform Vocal.vst3` folder out of the VST3 directory before scanning. The new name uses the same plugin ID for project compatibility.
3. Copy the entire `tijawisounds.vst3` folder to `C:\Program Files\Common Files\VST3`. Keep its `Contents` folder intact. Windows may ask for administrator approval to copy to this location.
4. In FL Studio, open **Options > Manage plugins**. Enable **Verify plugins** and **Rescan previously verified plugins**, then choose **Find installed plugins**.
5. Open the Mixer, choose the insert carrying your vocal, and add **tijawisounds** to an effect slot.

## Shape a vocal

- Start with a factory preset. Adjust **Input**, **Output**, and **Mix** across the top. Use **Processed** and **Dry** to compare.
- **Tone & dynamics** has low cut, body, presence, air, de-essing, gate, compressor, drive, and a sample-peak ceiling.
- **Width & space** has double, chorus, delay, and reverb. Set **Delay Sync** to **Free** to use **Delay Time** in milliseconds. Tempo divisions follow the FL Studio project.
- **Pitch / Auto-Tune** applies monophonic correction or a creative shift of up to an octave. Choose your song key and scale for tuned leads. Use separate instances for stacked takes.
- The buttons above the tabs turn each internal module on or off.
- **Save** and **Load** manage reusable `.takeform` preset files. The VST3 state also stores the current chain, including hosted plugin settings and paths. Third-party licenses and installations stay on your computer.

### Typed directions

Open **Artists** and choose **Yeat**, or type **Yeat** in **Ask Tijawi** and press **Send**. Both load fast correction, a gate, EQ, compression, drive, de-essing, doubler, chorus, delay, reverb, and a limiter. The chains are original settings inspired by broad vocal styles.

Other directions include **Yeat in C# minor**, **Travis Scott**, **Drake in NOKIA**, **airy pop lead with delay**, **wide hook in A minor**, **hard tune in C major**, and **ghost room**. The built-in direction matcher sets the recognized preset, effects, key, and scale. Use the arrows or **Browse all artists** to jump to any of the 64 artists.

### Use your installed plugins

1. In **Pitch / Auto-Tune**, click **Use installed Auto-Tune Pro**. **VST3 rack** shows the tune slot and the loaded name. Click **Edit** to open the original plugin controls.
2. In **VST3 rack**, click a free slot and choose **Installed VST3s**, or browse for a VST3 file. Add compatible audio effects such as FabFilter Pro-Q 3 or Pro-C 2.
3. **Tune slot** and the two **Input FX** slots process before the built-in chain. The seven **Output FX** slots process after it, followed by the master mix and ceiling. Use the top module switches to turn off stages you are replacing.
4. The active tune slot supplies external pitch correction. With it off or empty, **Tune** uses the internal engine. A correction strength of zero bypasses the external tune slot. Auto-Tune receives supported key, scale, and retune settings from tijawisounds, and its own editor offers its remaining settings.

tijawisounds reports 26 ms for the built-in processing plus latency reported by the loaded VST3s. Compatible Windows VST3 audio effects can be nested. FL Studio native effects can be chained in FL Studio or Patcher.

The rack labels a slot **Silent** when it has received sustained signal and returned silence. Click that slot's power control to bypass it. A named effect can also run directly on the same FL Studio Mixer insert.

## Build from source

Install CMake 3.22+ and Visual Studio with the Desktop development with C++ workload. In the source folder, configure and build with the following commands.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target TakeformVocal_VST3
```

The VST3 bundle will be under `build/TakeformVocal_artefacts/Release/VST3`. By default CMake fetches JUCE 8.0.12. To build with the included JUCE source archive, extract it and add `-DTAKEFORM_JUCE_DIR=C:/path/to/JUCE-8.0.12` to the configure command.

To build the smoke tests, configure with `-DTAKEFORM_BUILD_CHECKS=ON`, then build the `TakeformCheck` target. Run the resulting `Takeform Check.exe` in `build/TakeformCheck_artefacts/Release`. An optional absolute output directory also enables the preset-file and editor-rendering checks.

## License

The source code is provided under AGPL-3.0-only. The accompanying source package includes the build files and corresponding JUCE source. JUCE is used under AGPLv3. The bundled Steinberg VST 3 SDK is used under its MIT terms. The rights to the supplied portrait remain with the artwork’s owner. See the accompanying license notices.
