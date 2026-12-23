# CH2PS4 — UTF-8 libraries reconstruction 1

**Validated source reconstruction, 2026-12-23.** This directory contains the source files for the two original library projects plus reconstructed changes, build instructions and synthetic tests. The user-reported Windows builds, reference comparisons and CH2PS4 integration test passed; see [validation record](UTF8-VALIDATION.md). It is not a binary release. No game assets, song charts, audio, third-party DLLs, executables or proprietary SDKs are included.

## Provenance

| Library | Upstream source revision used | Reference patched DLL SHA-256 |
|---|---|---|
| MidiCS | [maxton/MidiCS d84cbe4](https://github.com/maxton/MidiCS/tree/d84cbe4c85f19b5aac2bf900ef595fbc8ef25cfc) | `6fe95ca2f6aa87f2df39f24455649e963953257da02de2a5b732e70ed3c36756` |
| LibForge | [maxton/LibForge 371eb91](https://github.com/maxton/LibForge/tree/371eb9141192f625fbb85326f2f9b0865429d68d) | `afcede3c75e1494b44b794dfb60cb5ee7eb7249c0119c0f76dc443a00cefae0b` |

The exact historical working directories and original patch files were lost. These revisions are selected compatible candidate bases, not asserted to be the exact historical checkouts. The supplied ForgeToolGUI UTF-8 archive's DtxCS.dll Git blob matches the maxton repository's committed dependency. The archived LibForge lacks the later mtolly fork's `ConvertEventsTrack` method and `MidiLaneCount` field; its API and known behavior fit the selected maxton revision. MidiCS contains the `NewTempo` API from the selected revision. Each fetched source file was checked against its upstream Git blob ID. See `upstream-lock.json` for the per-file provenance and checksums.

The reconstruction refers to the supplied DLLs and the archive's README-PTBR (not redistributed). The metadata/IL inspection established:

* MidiCS reader: all seven standard text meta types (0x01 through 0x07) call a private `readText` helper. The helper uses `new UTF8Encoding(false, true)` and catches `DecoderFallbackException` to fall back to code page 1252.
* MidiCS writer: those seven text cases call `writeText`. It encodes with `new UTF8Encoding(false)`, writes a VLQ length calculated from the byte array and writes those exact bytes.
* LibForge: `BinReader.String()` reads a signed 32-bit little-endian byte length, reads those bytes, tries strict UTF-8 and uses Windows-1252 when decoding fails.
* LibForge's original `BinWriter.Write(string)` already uses UTF-8 byte counts. The archived DLL does the same. It is left unchanged, as are fixed-length strings, venue logic, note processing and other formats.

Source changes are intentionally narrow. The added build-system change permits external dependency references without altering the ordinary upstream project-reference mode. Assembly identities of the reference DLLs are retained (MidiCS 0.1.9809.35409 and LibForge 0.0.1.38681); file/informational versions distinguish the new builds. Deterministic compilation is requested. The new binaries will not necessarily have the same SHA-256 as the old binaries.

## Package layout

* `MidiCS/`: complete original library project, with reader/writer and version modifications.
* `LibForge/`: upstream library project and license/readme, with reader/build/version modifications. No ForgeTool/ForgeToolGUI project or binary is needed for this rebuild.
* `patches/`: unified patches applicable to the two pinned upstream checkouts.
* `tests/`: independent synthetic MIDI and RBMid regression suite.
* `build-utf8-libraries.ps1`: private offline build and compare workflow.

## Build on Windows

Requires Visual Studio with MSBuild and C# build tools, and an installed .NET Framework developer/targeting pack. The default target is **.NET Framework 4.8**, an intentional change from the original 3.5 (MidiCS) and 4.7.1 (LibForge) projects to simplify modern Windows builds. You can choose another installed 4.x targeting pack with `-FrameworkVersion`. If a target pack is missing, install the appropriate developer pack before retrying. Builds do not download dependencies.

From the CH2PS4 repository root, use the **existing** compatible CH2PS4 installation's `core` directory as the private reference/dependency folder (or the extracted original ForgeToolGUI UTF-8 archive directory). It must contain these five DLLs: MidiCS, LibForge, DtxCS, GameArchives and LibOrbisPkg. The script verifies accepted input hashes, builds inside a new temporary directory, compares results in independent processes, and only copies the two new libraries and build-validation report out on success. It never overwrites your existing CH2PS4 installation.

Example (PowerShell; replace the local paths with your own):

```powershell
Set-Location "C:\src\CH2PS4"
$runtime = "C:\CH2PS4-test\core"
powershell -NoProfile -ExecutionPolicy Bypass -File ".\third-party\build-utf8-libraries.ps1" `
    -DependencyDirectory "$runtime" `
    -Destination ".\third-party\rebuilt"
```

The script defaults to `third-party/rebuilt/` if no destination is specified. The default is resolved after parameter binding to fix the Windows PowerShell 5.1 issue from the initial reconstruction ZIP. The explicit destination invocation above is the tested build pattern.

To run a second test using a real, locally owned chart, choose a new output directory:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File ".\third-party\build-utf8-libraries.ps1" `
    -DependencyDirectory "$runtime" `
    -SongMidi "C:\Charts\PreparedSong\notes.mid" `
    -Destination ".\third-party\rebuilt-real"
```

The real chart must be a compatible RB3-style MIDI with tempo/time-signature, BEAT and EVENTS tracks. If the unprocessed chart is incompatible, use the preserved normalized-songs MIDI instead. The script compares old and new conversion outputs, not necessarily the MIDI input and converted MIDI bit-for-bit. The original conversion can legitimately change event representations, including VENUE. An optional `-SkipReferenceComparison` can build and run the synthetic tests when the two old reference DLLs are unavailable, but does not establish old/new equivalence.

## Expected checks

* Each of seven MIDI text event types: Unicode text, accents, and Windows-1252 legacy input.
* Empty text, VLQ boundaries 127/128 and 16384 encoded bytes, no UTF-8 BOM, and unchanged note timings.
* RBMid little-endian string length and Unicode / legacy decoding.
* Synthetic full MIDI → RBMid → MIDI round-trip and RBMid reserialization.
* Comparison with archived DLLs: exact normalized MIDI, synthetic RBMid, synthetic roundtrip MIDI and reflected public API; optional real chart outputs too.

If comparison fails, **do not replace the CH2PS4 core DLLs**. The private temporary work directory remains available for diagnosis. If all checks pass, keep the original core intact, test the rebuilt DLLs in a separate copy of CH2PS4, recompute that copy's integrity manifest and run `doctor`, conversion and package tests. A replaceable-library workflow may update the two corresponding SHA-256 manifest entries using the hashes of the newly built libraries; keep validation enabled and do not change entries for unrelated components. The main native build does not automatically build or install these two libraries. Physical console compatibility remains a separate question.

## Licensing and release boundaries

MidiCS includes upstream LGPL-3.0-or-later notices; LibForge retains its upstream LGPLv3 license and notices. This package includes the original licenses and the GPL-3.0 text incorporated by LGPLv3. The new reconstruction code and tests are provided under LGPL-3.0 (or later where an upstream file already says so). The source package does not change the license of other components.

The external dependency sources/permissions must still be audited separately. In particular, DtxCS licensing is not confirmed, GameArchives and LibOrbisPkg require exact corresponding source for redistributed versions, and Onyx's bundled components remain outside this reconstruction. The validated source-only reconstruction is not authorization for public distribution of the complete runtime bundle. Do not publish the historical patched binaries as if this reconstructed source were their exact corresponding source. Publish newly built binaries only after successful validation and compliance checks, with the corresponding source and build scripts.

## Local verification completed

Source retrieval, upstream file hashes, patch application checks, project-file XML and included C# path checks, and analysis of key IL methods were verified in the analysis workspace. The user subsequently ran the C# builds, regression checks, real MIDI reference comparison, and full GP4/PKG integration on Windows; the supplied results are recorded in [UTF8-VALIDATION.md](UTF8-VALIDATION.md). The default-parameter compatibility fix in the repository build script has not independently been retested on Windows; the explicit destination pattern was tested. No claim is made about untested charts or physical-console compatibility.
