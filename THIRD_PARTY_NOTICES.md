# Third-party notices and runtime dependencies

The original CH2PS4 code is distributed under GPL-3.0-only (see [LICENSE](LICENSE)).
This does not change the licenses of third-party components.

## Included data

`src/unicode_tables.inc` contains transformed lookup tables derived from the
Unicode Character Database, version 15.0.0, generated using Python's
`unicodedata`. This data is subject to the Unicode Data Files and Software
license; see [Unicode 15.0 permission notice](third-party/Unicode-15.0.txt).

The program icon is original CH2GP4/CH2PS4 project artwork. Test data in the
source tree consists of synthetic fixtures rather than game or music assets.

## Included library source

The following reconstructed source snapshots preserve the upstream copyright
notices, licensing terms, modifications, and provenance. The exact original
historical working directories were unavailable; these are reconstructed and
validated builds, not a claim to the exact historical source.

| Component | Upstream revision | License / included source |
| --- | --- | --- |
| LibForge | [maxton/LibForge 371eb91](https://github.com/maxton/LibForge/tree/371eb9141192f625fbb85326f2f9b0865429d68d) | LGPL-3.0; [source](third-party/LibForge), [license](third-party/LibForge/LICENSE.txt). |
| MidiCS | [maxton/MidiCS d84cbe4](https://github.com/maxton/MidiCS/tree/d84cbe4c85f19b5aac2bf900ef595fbc8ef25cfc) | LGPL-3.0-or-later per upstream notices; [source](third-party/MidiCS), [license](third-party/MidiCS/LICENSE). |

The LGPLv3 supplements the [GNU GPLv3 text](third-party/GPL-3.0.txt).
See [patches](third-party/patches), [source provenance](third-party/upstream-lock.json),
[build instructions](third-party/UTF8-REBUILD.md) and
[validation results](third-party/UTF8-VALIDATION.md). The reconstructed sources,
build scripts and test procedure are intended for newly built DLLs; they are not
asserted to be the exact corresponding source of the historical binaries.

## Required external runtime components (compiled binaries not included here)

| Dependency | Upstream reference / role |
| --- | --- |
| Onyx Music Game Toolkit | [mtolly/onyx](https://github.com/mtolly/onyx); import and intermediate conversion. Upstream software: GPL v3. |
| LibForge | Library source is included above; the rebuilt DLL is not bundled. |
| MidiCS | Library source is included above; the rebuilt DLL is not bundled. |
| LibOrbisPkg | [maxton/LibOrbisPkg](https://github.com/maxton/LibOrbisPkg); upstream library: LGPL v3. |
| GameArchives, DtxCS | Legacy conversion dependencies; verify exact revisions and licenses before redistribution. DtxCS individual license remains unconfirmed. |
| Magma | Compiler component used by Onyx; verify its separate redistribution terms. |
| CH2GP4.exe (legacy conversion core) | Locally supplied conversion backend; its original binary and source notices must be retained. |
| .NET Framework | External Microsoft runtime, not distributed in this source repository. |
| libarchive, OpenSSL, Expat | Native dependencies installed separately through vcpkg; consult the licenses for the exact installed versions. |

The upstream links document known project origins; they do not establish that
a previously obtained binary is built from the current upstream revision.
The remaining historical legacy binary revisions and corresponding source are not fully confirmed.
Consequently, this repository does not distribute the prepared runtime bundle,
third-party executables/DLLs, music charts, audio, official DLC, or generated
PS4 packages. Preserve notices from any locally installed dependencies.

Before distributing a compiled runtime bundle publicly, review the exact
component versions, comply with applicable source-distribution and license
notice requirements, and confirm permission to distribute all other components.

All trademarks belong to their respective owners. CH2PS4 is unofficial and is
not endorsed by Harmonix, Sony, Clone Hero, or Phase Shift.
