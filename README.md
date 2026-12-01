# tijawisounds

**Windows VST3 vocal rack for FL Studio with 64 artist-inspired chains, built-in pitch correction, and support for installed VST3 effects.**

Pick a starting chain, set the song key, and shape your vocal on one Mixer insert. The plugin includes 80 editable presets, with 64 artist chains and 16 presets for singers, rap, layers, and effects.

[Install](#install-in-fl-studio) · [All artist presets](docs/ARTISTS.md) · [Build and test](docs/BUILD.md) · [Changelog](CHANGELOG.md)

![tijawisounds showing the Yeat preset, artist browser, chain controls, and original Tijawi artwork](docs/preview.png)

## Install in FL Studio

1. Extract the Windows x64 release ZIP or [build the VST3](docs/BUILD.md).
2. If you have Takeform Vocal 1.0 installed, move its `Takeform Vocal.vst3` bundle out of the VST3 scan folder before installing the update. Both builds use the same VST3 plugin ID.
3. Copy the entire `tijawisounds.vst3` folder into `C:\Program Files\Common Files\VST3`. Keep the `Contents` folder inside it. Windows may ask for administrator approval.
4. In FL Studio, open **Options → Manage plugins**. Enable **Verify plugins** and click **Find installed plugins**. Enable **Rescan previously verified plugins** when upgrading from Takeform Vocal.
5. Open the Mixer, select the insert carrying your vocal, and add **tijawisounds** to an effect slot.

[Image-Line installation guide](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_externalplugins.htm)

## Load a vocal chain

Open **Artists → Browse all artists** to jump to an artist, or use the arrows to flip through the bank. **Ask Tijawi** also accepts typed directions such as `Yeat in C# minor`, `Drake in NOKIA`, and `airy pop lead with delay`. The local matcher loads a chain and applies supported style, effect, and key changes. The artist chains are original mixing starting points for your recorded vocal.

| Control | What it does |
| --- | --- |
| **Pitch / Auto-Tune** | Correct a single vocal line, choose the song key and scale, adjust retune speed, or shift by up to an octave. |
| **Tone & dynamics** | Shape the vocal with low cut, body, presence, air, gate, compression, de-essing, drive, and a sample-peak limiter. |
| **Width & space** | Add doubling, chorus, delay, and reverb. Sync delay to the project tempo or set the time in milliseconds. |
| **Processed / Dry** | Compare the processed and latency-aligned dry signals. Use **Mix** to blend them. |
| **Save / Load** | Save and load reusable `.takeform` files. FL Studio projects also store the plugin state. |

The switches above the tabs turn individual built-in modules on and off.

## Use installed plugins

- To use **Antares Auto-Tune Pro**, open **Pitch / Auto-Tune → Use installed Auto-Tune Pro**. The plugin loads into the first rack slot. Click **Edit** in the rack to open its controls. An enabled tune slot with correction above zero handles pitch correction. An empty or bypassed slot falls back to the built-in tuner when the Tune module is enabled.
- Open **VST3 rack** to add, edit, or bypass effects. The rack has 10 slots. The tune slot and two input slots run before the built-in chain. Seven output slots run after it, ahead of the output mix and limiter.
- Rack presets store the selected plugin paths and settings. Keep the corresponding VST3s installed and licensed on each computer where you open the preset.

The built-in chain reports 26 ms of latency. Hosted plugins add their own reported latency. Run FL Studio native effects in their own Mixer slots or in Patcher. [Image-Line Patcher guide](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Patcher.htm)

## Validation and compatibility

The Windows x64 release passed pluginval level 7. Local tests covered artist selection, pitch processing, dry alignment, and preset recall, including a rack with installed Auto-Tune Pro and Auto-Key. A direct FL Studio scan was outside those tests.

FabFilter Pro-Q 3 returned silence in the nested-host test. If a slot displays **Silent**, click its power button to bypass it. You can run Pro-Q 3 in a separate FL Studio Mixer slot.

## Contributors

- **OpenAI Codex** contributed to the VST3 implementation, testing, and documentation.

## License

The project code is licensed under [AGPL-3.0-only](LICENSE.txt). JUCE is used under AGPLv3, and the bundled Steinberg VST 3 SDK uses its MIT terms. Rights to the original portrait remain with the artwork’s owner. Hosted third-party plugins use their own licenses.
