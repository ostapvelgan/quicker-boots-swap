# Credits - Quicker Boots Swap

- **ostapvelgan** - Quicker Boots Swap, Linux port of the Hyrule Masquerade code it is based on.
- **PixelSage** - Hyrule Masquerade (MIT), the mod this one is based on: input state machine, build, CI. Quicker Boots Swap is not part of the Hyrule HUD Suite.
- Development assistance: Claude (Anthropic).

## Third-party components and references
- **HSML** runtime mod loader by **Clausioporosis** (copyright notice "Copyright (c) 2026 ClaudioSchmidt"), MIT -
  https://gamebanana.com/mods/741559. Only its API header is included; HSML itself is installed separately.
- **Zstandard** - Meta Platforms, Inc. and affiliates, BSD-3-Clause.
- **Longshot** (Magic Bean) - GPL-3.0-or-later. One helper (`gamedata_entry()` in `hhs_core.c`) is adapted from Longshot's
  `host/oot_state_tap.c`; `hos.h` re-declares Longshot/Hookshot's host interface. https://git.magicbean.dev/MagicBeanDev/Longshot
- **a64-kit** guest model (via Longshot/Hookshot; translator from suyu, GPL-2.0-or-later) - the register-context layout `hos.h` mirrors.
