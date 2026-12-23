# UTF-8 libraries rebuild 1 — Windows validation

Validation was run on Windows by the CH2PS4 maintainer on 2026-12-23 and the results below were reported from the executed commands. No song files, personal file paths, or generated packages are included in this source repository.

## Build and provenance

The source reconstruction uses the revisions recorded in [upstream-lock.json](upstream-lock.json). Both projects were built against .NET Framework 4.8. Two separate builds (synthetic and real-chart validation) produced these same SHA-256 values:

| Reconstructed DLL | SHA-256 |
| --- | --- |
| MidiCS.dll | `4a041eda6ce1100fac9c6a77b017e48022fc53232eb41c4c0e64c454f442ff26` |
| LibForge.dll | `07d4accd7b20305dee999408526806a5691f005c64f1cd1f83f9674260149547` |

The original archive hashes used for the old reference binaries are documented in [UTF8-REBUILD.md](UTF8-REBUILD.md).

## Regression and equivalence

The real-chart test executed both reconstructed and archived DLLs in separate processes. Each passed 34 checks. All six output comparisons matched byte for byte:

- normalized.mid
- synthetic.rbmid
- synthetic-roundtrip.mid
- public-api.txt
- real.rbmid
- real-roundtrip.mid

Checks covered all seven SMF text meta types, UTF-8 and legacy Windows-1252 decoding, empty strings, VLQ byte-length boundaries, unchanged note timing, RBMid string encoding, reserialization, and a real prepared chart. These tests are included as source in [tests/](tests/).

## Integration with CH2PS4 0.3.0-alpha.2

The two reconstructed DLLs were installed only in a separate test copy; the original installation was left unchanged. The copied core manifest was updated only for those libraries.

- `doctor`: seven verified legacy core files and 1,340 verified bundled Onyx files. This verifies integrity, not runtime execution of Onyx.
- A/B conversion of the same prepared chart using `--format both --no-config`: both GP4 conversions and both PKG creations passed.
- All ten GP4-referenced payload files were identical. The only project XML difference was `volume_ts` (one second apart).
- RBMid PS4 SHA-256 for both builds: `dd3d6051e8853c2d684752ff4d8275a55754ec583c758377ec79316aee94e97b`.
- Every package passed 25/25 structural/cryptographic checks with the unchanged package backend.
- The initially generated packages differed because of the GP4 timestamp. A separate copy of the rebuilt-output project was repacked with the reference project's timestamp; its hash then matched the archived-library result exactly: `97ae1f6b590e273528563a9a4787574ed51faffd2e61adfaa1bcabd7877d86c9` (34,799,616 bytes).

## Scope and outstanding work

These results substantiate equivalence for the tested inputs, not all charts or exact historical source identity. The repository build script resolves its default destination after parameter binding to correct a PowerShell 5.1 issue; the tested invocations supplied an explicit destination. The current native CH2PS4 build still uses a locally supplied runtime; it does not automatically rebuild these libraries. No old or new binaries are tracked.

Physical-console compatibility is untested. Confirm the redistribution conditions and corresponding source of the remaining dependencies (in particular DtxCS, GameArchives, LibOrbisPkg and all Onyx-bundled tools) before distributing a complete binary bundle.
