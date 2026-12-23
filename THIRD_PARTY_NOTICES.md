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

## Required external runtime components (not included here)

| Dependency | Upstream reference / role |
| --- | --- |
| Onyx Music Game Toolkit | [mtolly/onyx](https://github.com/mtolly/onyx); import and intermediate conversion. Upstream software: GPL v3. |
| LibForge | [maxton/LibForge](https://github.com/maxton/LibForge) and [mtolly/LibForge](https://github.com/mtolly/LibForge); upstream LibForge: LGPL v3. |
| LibOrbisPkg | [maxton/LibOrbisPkg](https://github.com/maxton/LibOrbisPkg); upstream library: LGPL v3. |
| GameArchives, DtxCS, MidiCS | Legacy conversion dependencies; verify exact revisions and licenses before redistribution. |
| Magma | Compiler component used by Onyx; verify its separate redistribution terms. |
| CH2GP4.exe (legacy conversion core) | Locally supplied conversion backend; its original binary and source notices must be retained. |
| .NET Framework | External Microsoft runtime, not distributed in this source repository. |
| libarchive, OpenSSL, Expat | Native dependencies installed separately through vcpkg; consult the licenses for the exact installed versions. |

The upstream links document known project origins; they do not establish that
a previously obtained binary is built from the current upstream revision.
The exact legacy binary revisions and corresponding source are not confirmed.
Consequently, this repository does not distribute the prepared runtime bundle,
third-party executables/DLLs, music charts, audio, official DLC, or generated
PS4 packages. Preserve notices from any locally installed dependencies.

Before distributing a compiled runtime bundle publicly, review the exact
component versions, comply with applicable source-distribution and license
notice requirements, and confirm permission to distribute all other components.

All trademarks belong to their respective owners. CH2PS4 is unofficial and is
not endorsed by Harmonix, Sony, Clone Hero, or Phase Shift.
