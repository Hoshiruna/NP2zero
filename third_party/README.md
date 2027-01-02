# Third-party dependencies

The Windows desktop builds use [vcpkg.json](../vcpkg.json) for SDL3,
SDL3_ttf and libpng. See the [build instructions](../README.md#build-and-install).

## Bundled emulator libraries

These copies came from the NP2kai sources in this repository at `83ce3dbb`.
Keep the local changes and the accompanying notices when updating a library.

| Library | Changes to preserve | Notices |
| --- | --- | --- |
| [FMGEN 008](fmgen/) by cisc | NP2kai file names, lookup table fix, state capture and restore, NP21/W ADPCM support | [FMGEN terms and change notes](../LICENSES/fmgen/), [NP21/W notes](fmgen/fmgen_readme_np21w.txt) |
| [YMFM](ymfm/) by Aaron Giles | NP2 changes to OPL3 output and activity reporting | [BSD-3-Clause](../LICENSES/mamebsd/LICENSE-MAME-BSD.TXT) |
| [Berkeley SoftFloat 3e](softfloat3/) by John R. Hauser | NP2 type names and platform configuration for the x87 backend | [BSD-3-Clause](softfloat3/COPYING.txt), [integration notes](softfloat3/np2_memo.txt) |

## C interfaces

[fmgen_fmgwrap.h](fmgen/fmgen_fmgwrap.h) exposes the YM2608 operations used
by [opna.c](../src/audio/opna.c). NP2zero keeps the original OPNAData layout
and discards saved sample pointers. See the [FMGEN changes](../LICENSES/fmgen/np2zero_changes.txt).

[ymfm_c.h](ymfm/ymfm_c.h) exposes the YMF262 chip, four-channel samples and
YMFM state bytes. The [C adapter](../src/audio/mamebsd/) schedules samples,
tracks timers and reads the 32-bit and 64-bit NP2 Rev.97 register layouts.
An unrecognized block size still resets the chip and allows loading to continue.
This fallback does not restore the original registers.

The [x87 adapter](../src/cpu/i386c/ia32/instructions/fpu/fpemul_softfloat3.c)
calls SoftFloat directly from C.
The older [MAME sources](../src/audio/mame/) have [separate GPL terms](../LICENSES/mame/).

## Distribution

Include [LICENSE](../LICENSE) and [LICENSES/](../LICENSES/) in releases.
Keep cisc's [original FMGEN terms](../LICENSES/fmgen/fmgen_readme.txt)
unchanged with source distributions, together with the change notes.
Check those terms before commercial use.
