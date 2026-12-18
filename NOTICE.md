# NOTICE - Quicker Boots Swap

Copyright (c) 2026 PixelSage and ostapvelgan. Quicker Boots Swap is based on Hyrule Masquerade by PixelSage (MIT) and is not part
of the Hyrule HUD Suite. This repository contains files under different licenses.

## License map
| Files | License |
|---|---|
| Everything not listed below (the mod's code, build tools, runtime adapter, docs) | MIT - `LICENSE` |
| `hsml-runtime/src/core/longshot/host/hhs_core.c` | **GPL-3.0-or-later** - `LICENSE-GPL-3.0.txt`. Contains `gamedata_entry()`, adapted from Longshot's `host/oot_state_tap.c` (Longshot, GPL-3.0-or-later, https://git.magicbean.dev/MagicBeanDev/Longshot) |
| `hsml-runtime/runtime/include/hos.h` | **GPL-3.0-or-later** - re-declares the host API of Longshot/Hookshot (`host/hos.h`, GPL-3.0-or-later) and the guest-context layout of a64-kit `rt/a64.h` (GPL-2.0-or-later) for binary compatibility |
| `hsml-runtime/src/core/hhs-core-longshot-aa95d35.patch` | **GPL-3.0-or-later** - historical diff containing Longshot source context; not covered by MIT |
| `hsml-runtime/runtime/third_party/hsml/` | MIT - HSML API header, Copyright (c) 2026 ClaudioSchmidt (Clausioporosis); see `LICENSE` beside it |
| `hsml-runtime/runtime/third_party/zstd/` | BSD-3-Clause (or GPL-2.0) - Copyright (c) Meta Platforms, Inc. and affiliates; see `LICENSE` beside it |

## Built binaries
- The HSML DLL and `.so` compile in `hhs_core.c` and `hos.h`, so they are distributed under **GPL-3.0-or-later**; this repository is
  their complete corresponding source.
- MIT-licensed files may be reused on their own under MIT, including in non-GPL projects, as long as they are not combined with the
  GPL files above.

## Game data
No game files are included. Do not redistribute decoded game data.

## Trademarks
The Legend of Zelda and Ocarina of Time are trademarks of Nintendo. This is an unofficial fan project, not affiliated with or endorsed by Nintendo.
