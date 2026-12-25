# MORPHOS - The Transformative Sound Engine

Hibridni polifoni sintisajzer: četiri proceduralna motora (oscilator, rezonator, granulator, šum) i centralni Morph Engine koji ih neprekidno pretvara jedan u drugi. C++20, JUCE 8, CMake. Formati: VST3, AU, Standalone. Sistemi: Windows x64, macOS (Apple Silicon i Intel), Linux x64.

![Glavna stranica](Docs/MORPHOS-main.png)

Zvučni demo: [Docs/MORPHOS-demo.mp3](Docs/MORPHOS-demo.mp3). Gotova verzija za Linux x64 (Ubuntu 24.04 ili noviji): [Builds/MORPHOS-Linux-x64.tar.gz](Builds/MORPHOS-Linux-x64.tar.gz).

Nema semplova, nema mrežnih servisa. DSP jezgro (`MorphosCore`) ne zavisi ni od jedne biblioteke, ni od JUCE-a.

## Najlakši način: gotovi fajlovi bez instaliranja kompajlera

1. Kod je već na GitHub-u, pa ne treba ništa pripremati.
2. Otvori karticu **Actions**, izaberi `build`, zatim **Run workflow** i sistem. Build se nikad ne pokreće sam, ni pri slanju koda.
3. U dnu te stranice, pod **Artifacts**, preuzmi verziju za svoj sistem.

## Kompajliranje na računaru

Potrebno: CMake 3.22+, Git i kompajler. JUCE se preuzima automatski.

| Sistem | Kompajler | Komande |
|---|---|---|
| Windows | Visual Studio 2022, "Desktop development with C++" | `cmake -B build -A x64` pa `cmake --build build --config Release` |
| macOS | Xcode 14+ | `cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` pa `cmake --build build --config Release` |
| Linux | GCC 11+ ili Clang 14+ | `cmake -B build -DCMAKE_BUILD_TYPE=Release` pa `cmake --build build -j` |

Linux paketi (Debian/Ubuntu): `libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev`

Rezultat je u `build/MORPHOS_artefacts/Release/`.

Opcije: `MORPHOS_VST3`, `MORPHOS_AU`, `MORPHOS_STANDALONE`, `MORPHOS_TESTS`, `MORPHOS_INSTALL` (kopira plugin u sistemski folder), `MORPHOS_PLUGIN=OFF` (samo jezgro i testovi, bez JUCE-a), `JUCE_DIR` (lokalna kopija JUCE-a).

## Instalacija

| Sistem | VST3 | AU |
|---|---|---|
| Windows | `C:\Program Files\Common Files\VST3` | - |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |
| Linux | `~/.vst3` | - |

Standalone se samo pokrene; audio uređaj i MIDI ulaz biraju se u dugmetu **Options**.
Na macOS-u build sa GitHub-a nije notarizovan od Apple-a: ako ga sistem blokira, pokreni `xattr -dr com.apple.quarantine <putanja do plugina>`.

## Testovi

```
ctest --test-dir build -C Release --output-on-failure
```

- `MorphosEngineTests` - 27 grupa: tačnost visine, aliasing, stabilnost, kontinuitet morpha, glasovi, MIDI, MPE, sekvencer, efekti, alokacije u audio niti, šest sample rate-ova.
- `MorphosPresetTests` - renderuje svih 208 preseta; provjerava nivo, vrhove i međusobnu različitost. `--bench` mjeri CPU, `--wav folder -1` snima po jedan preset iz svake kategorije.
- `MorphosPluginTests` - stanje projekta, preseti, MIDI Learn, mono/stereo, sve stranice GUI-ja; `--vst3 putanja` učitava gotov VST3 kroz pravi host.

Uputstvo za korišćenje: `Docs/MANUAL.md`. Arhitektura: `Docs/ARCHITECTURE.md`. Licence: `LICENSE`.
