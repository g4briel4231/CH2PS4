# CH2PS4

**A custom song converter for Clone Hero and Phase Shift to Rock Band 4 on PS4, without requiring manual conversion to RB3 CON files.**

Export GP4 projects and experimental PS4 PKG packages directly from your song inputs.

CH2PS4 (formerly **CH2GP4**) is a custom song conversion utility written in C++23, with a native Windows graphical interface and a command-line interface. It automates the intermediate conversion, audio processing, metadata preparation and PS4 project generation so that users do not need to manually create or extract an RB3 CON file.

> **Development status:** v0.3.0-alpha.2-test1. PKG export is experimental. The package generator has passed structural and cryptographic validation, but installation and gameplay on a physical PS4 have not yet been tested.

## Features

- Import Clone Hero and Phase Shift custom songs from a folder or a ZIP archive.
- Support MIDI (`notes.mid`) and chart (`notes.chart`) inputs.
- Export a GP4 project, a PS4 PKG package, or both.
- Automate the conversion pipeline using Onyx and the bundled conversion core.
- Preserve supported song metadata, instrument tracks and vocal harmonies.
- Respect explicitly specified vocal gender metadata.
- Repair missing HARM2 phrase markers in supported MIDI inputs.
- Optionally require successful Magma compilation.
- Automatically normalize song shortnames, with an optional manual override.
- Inspect song inputs and validate GP4 projects and PKG packages.
- Use a native Windows GUI or a C++23 CLI.
- Store portable settings in `CH2PS4.ini`.

## How it works

```mermaid
flowchart TD
    A["Clone Hero / Phase Shift song"] --> B["CH2PS4: input inspection and MIDI preparation"]
    B --> C["Onyx / Magma conversion"]
    C --> D["RB3 CON (internal intermediate)"]
    D --> E["Conversion core"]
    E --> F["GP4 project"]
    F --> G["LibOrbisPkg package generation"]
    G --> H["PS4 PKG (experimental)"]
```

The RB3 CON intermediate is created and processed automatically. Users can select the original song folder or ZIP directly, without running a separate CON conversion tool.

## Getting started

### Requirements

- Windows x64.
- .NET Framework 4.x for the existing conversion core and PKG backend.
- The compatible Onyx CLI and conversion core included in a prepared development bundle.

If a prebuilt development bundle is available under the repository's **Releases** section, extract it to a writable directory and run `CH2PS4GUI.exe` or `CH2PS4.exe`.

Keep the executable, `core/`, `tools/` and configuration file together. A source-only checkout does not contain every runtime dependency needed to convert songs.

### Graphical user interface (GUI)

Launch `CH2PS4GUI.exe`.

1. Select a song folder or ZIP archive.
2. Choose a new output path.
3. Select an output format: **GP4**, **PKG (experimental)** or **GP4 + PKG (experimental)**.
4. Adjust conversion options if necessary.
5. Click the conversion button and wait for the operation to finish.
6. Review the conversion log and open the generated output.

The GUI includes input inspection, GP4 and PKG validation, a live conversion log, portable settings and a cancellation control. Cancellation uses a Windows process job; the new cancellation behavior still needs runtime testing.

### Command-line interface (CLI)

Check the installation:

```powershell
.\CH2PS4.exe --version
.\CH2PS4.exe doctor
```

Inspect a song without converting it:

```powershell
.\CH2PS4.exe inspect "C:\Charts\My Song"
```

Export a GP4 project:

```powershell
.\CH2PS4.exe convert "C:\Charts\My Song" "C:\Output\MySong_GP4" --format gp4
```

Export a PKG directly from a song:

```powershell
.\CH2PS4.exe convert "C:\Charts\My Song" "C:\Output\MySong.pkg" --format pkg
```

Export both a GP4 project and a PKG:

```powershell
.\CH2PS4.exe convert "C:\Charts\My Song.zip" "C:\Output\MySong_PS4" --format both
```

Package an existing GP4 project without running Onyx or Magma again:

```powershell
.\CH2PS4.exe pack "C:\Output\MySong_GP4" "C:\Output\MySong_FromGP4.pkg"
```

Validate existing outputs:

```powershell
.\CH2PS4.exe validate "C:\Output\MySong_GP4"
.\CH2PS4.exe validate-pkg "C:\Output\MySong.pkg"
```

The parent output directory must exist. Choose a new output path for each conversion; existing outputs are not overwritten.

### Conversion options

| Option | Description |
| --- | --- |
| `--format gp4\|pkg\|both` | Select the output format. GP4 is the default. |
| `--shortname NAME` | Override the automatically generated song shortname. |
| `--keep-shortname` | Preserve the source shortname. |
| `--magma try\|require` | Allow Magma fallback or require successful compilation. |
| `--repair-harm2` | Enable supported HARM2 phrase repair. |
| `--no-repair-harm2` | Disable HARM2 phrase repair. |
| `--keep-work DIR` | Keep intermediate files in the selected work directory. |
| `--no-keep-work` | Disable preservation of intermediate files. |
| `--config FILE` | Use an alternative configuration file. |
| `--no-config` | Ignore the portable configuration. |
| `--onyx FILE` | Specify an alternative Onyx executable. |
| `--legacy ZIP_OR_DIR` | Specify an external legacy conversion core. |
| `--icon PNG` | Specify a custom package icon. |

Run `CH2PS4.exe --help` for the complete syntax.

In combined export mode, the output directory contains:

```text
MySong_PS4/
├── gp4/
│   ├── project.gp4
│   ├── sce_sys/
│   └── songs/
└── CONTENT_ID.pkg
```

Package generation takes place in a temporary staging directory. The final output is published only after the required validation succeeds.

## Configuration

CH2PS4 uses a portable UTF-8 INI file named `CH2PS4.ini`:

```ini
[Paths]
OutputDirectory=
WorkDirectory=

[Conversion]
RepairHARM2=true
MagmaMode=try
OutputFormat=gp4
KeepWork=false

[GUI]
RememberLastDirectory=true
LastInputDirectory=
```

- `OutputFormat` can be `gp4`, `pkg` or `both`.
- Explicit CLI options take precedence over the configuration.
- Relative configuration paths are resolved relative to the INI file.
- When intermediate files are preserved, an empty `WorkDirectory` uses the local `work/` directory.
- GUI settings can be saved from **Settings > Save current settings**.

Existing CH2GP4 settings may be migrated by copying the old INI to the new file name.

## Building from source

### Build prerequisites

- Visual Studio with C++ desktop development tools and x64 support.
- CMake 3.25 or later.
- vcpkg with the manifest dependencies: libarchive, OpenSSL and Expat.
- The .NET Framework C# compiler (`csc.exe`) for the PKG helper.

The current source-only development snapshot requires a compatible, locally supplied runtime bundle. Place its local `core/`, `tools/` and `licenses/` directories in the source root before building. Preserve any additional runtime license notices inside `licenses/`; do not replace the repository's own `THIRD_PARTY_NOTICES.md`. The original legacy converter remains named `CH2GP4.exe` inside `core/`.

**Windows build**

From the source directory:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File ".\build-windows.ps1"
```

The build script configures the project, compiles the CLI, GUI and managed PKG helper, runs the test suite and installs the build into a new distribution directory. The default destination is `dist/CH2PS4`.

An existing compatible x64 static vcpkg installation can also be reused offline:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File ".\build-windows.ps1" -OfflineInstalledDir "C:\vcpkg_installed"
```

Ensure that the destination does not already exist before running the build.

### Rebuilding the UTF-8 conversion libraries

The reconstructed LibForge and MidiCS source, patches, upstream revision records, licenses and regression tests are included under [`third-party/`](third-party/). Their private Windows build is separate from the main CH2PS4 build; it requires compatible local dependency DLLs and .NET Framework 4.8 build tools. See [build instructions](third-party/UTF8-REBUILD.md) and the [validation record](third-party/UTF8-VALIDATION.md). No third-party runtime binaries are included in this repository.

## Project structure

```text
CH2PS4/
├── src/                     # C++23 CLI, shared conversion logic and Win32 GUI
├── backend/
│   └── CH2PS4Pkg.cs          # C# bridge to LibOrbisPkg
├── tests/                   # Native, MIDI and settings tests
├── third-party/             # LibForge/MidiCS source, licenses and build tests
├── CMakeLists.txt
├── build-windows.ps1
├── vcpkg.json
├── CH2PS4.ini
├── CHANGELOG.md
└── README.md
```

The prepared runtime distribution contains:

```text
CH2PS4/
├── CH2PS4.exe
├── CH2PS4GUI.exe
├── CH2PS4.ini
├── core/
│   ├── CH2GP4.exe
│   ├── CH2PS4Pkg.exe
│   ├── LibForge.dll
│   └── LibOrbisPkg.dll
├── tools/
│   └── onyx/
└── licenses/
```

Other core dependencies and notices must accompany the runtime bundle.

## Development status and roadmap

| Feature or test | Status |
| --- | --- |
| GP4 conversion and validation | Tested |
| HARM2 phrase repair | Tested |
| Windows GUI (initial conversion) | Tested in the previous alpha |
| Windows build of the new CLI and PKG backend | Tested |
| PKG generation from an existing GP4 | Tested — 25/25 package checks passed |
| PKG conversion from original charts through the GUI | Pending integration test |
| Combined GP4 + PKG export in Windows (prepared input, CLI) | Tested with the rebuilt UTF-8 libraries |
| Rebuilt LibForge and MidiCS | 34/34 checks with a real chart, six reference outputs identical |
| New GUI cancellation behavior | Pending runtime test |
| Physical PS4 installation and gameplay of generated PKGs | Not yet tested |

The alpha.2-test1 native test suite passed 57 CLI tests, 21 MIDI tests and 15 configuration tests (93 total) in the Linux development environment. Package orchestration was tested there with a simulated backend, not real PS4 packages. The Windows test of the real managed PKG backend separately reproduced the previously validated package byte for byte. A later A/B test with the reconstructed UTF-8 libraries produced all ten GP4 payload files identically. The only project XML difference was the creation timestamp; after matching the timestamp, the generated PKG SHA-256 was identical. [Validation details](third-party/UTF8-VALIDATION.md).

Future work includes finishing Windows GUI integration tests, improving conversion compatibility and validating generated packages on supported physical PS4 test environments.

## Credits and third-party components

CH2PS4 builds on the work of the rhythm game custom content and PS4 homebrew communities.

- **Onyx Music Game Toolkit** — song import and intermediate conversion.
- **Magma** — MIDI export and compilation where used by Onyx.
- [**LibForge**](https://github.com/maxton/LibForge) — legacy conversion library and Rock Band file formats.
- [**LibOrbisPkg**](https://github.com/maxton/LibOrbisPkg) — PS4 package creation and validation.
- **GameArchives**, **DtxCS** and **MidiCS** — additional legacy core dependencies.
- **libarchive**, **OpenSSL** and **Expat** — native library dependencies.

## Licensing and disclaimer

The original CH2PS4 project code is licensed under the GNU General Public License v3.0 only (GPL-3.0-only). See [LICENSE](LICENSE). Third-party components retain their own licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

CH2PS4 is an unofficial, community-developed utility. It is not affiliated with or endorsed by Harmonix, Sony, the Clone Hero team or the Phase Shift team.

Use this project only with content you own or have permission to convert and use. It does not include commercial songs, game data or official DLC.

PKG output is experimental and intended for compatible development/test environments. Passing the package validator does not establish official signing, PS4 installation support or gameplay compatibility on physical hardware.

Third-party tools and libraries are subject to their respective licenses. Before publicly redistributing a bundled runtime, verify the exact upstream revisions, include the required copyright and license notices, and satisfy applicable source-distribution obligations. Consult the included third-party notices when using a prepared bundle. The public source repository deliberately excludes the legacy binaries, Onyx distribution, Magma, and generated packages until their redistribution requirements are verified.
