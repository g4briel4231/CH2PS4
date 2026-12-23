# CH2PS4 0.3.0-alpha.2 — test1

- CH2PS4 replaces the CH2GP4 project name; CLI, GUI and portable INI renamed.
- GP4, experimental PKG and combined export formats.
- Managed C# helper builds packages using the locally supplied LibOrbisPkg.
- Standalone `pack` and `validate-pkg` commands; validation before publication.
- Original program icon, output format selector, clear log, completed progress and Windows process-job cancellation.
- Offline vcpkg build support and C# path-handling fix for Visual Studio.

**Verified:** Windows compilation and standalone package generation succeeded.
The resulting package passed all 25 LibOrbisPkg checks and was byte-identical
to the earlier PowerShell-generated package. Linux regression tests passed:
57 native, 21 MIDI and 15 configuration tests (93 total). The Linux integration
tests use a simulated PKG backend.

**Pending:** combined export through the Windows GUI, process-job cancellation,
and physical PS4 installation/gameplay. The published source tree contains
no prebuilt runtime binaries or song files. The install-order adjustment in
this public source snapshot has not been rerun on Windows.
