# Known issues - Quicker Boots Swap
- **The game's own boots cooldown:** the game ignores boots toggles for about 1.2 s after any boots change. A tap the mod replays to the
  game (for Unequip) therefore waits it out, up to about 3 s, before the boots change; this is the game's own timing, and the drawer does
  not depend on a tap inside that window.
- After switching from one not-worn pair to the other, one frame of the previous boots can show on Link's feet.
- The prompt's words "Select / Equip" and "Select / Unequip" are English in every language (the mod writes them over the game's own
  "Select" label).
- The tile colours are written by the mod, because the drawer tile has no blue state of its own; it uses the game's own colour values,
  and writes nothing if a tile does not read back as one of those.
- As child Link, the first hold after the HUD comes back (cutscene, loading screen, time travel) is held back about 0.2 s while the mod
  reads the age. Child D-pad Down has no function in the game, so nothing visible is lost.
- Played only on Triforce v1.0 on Linux (the `.so`) with one controller; the Windows DLL is built but not played, and a save with only
  one of the pairs, or none, was checked by the logic tests only.
- HSML detour order: on hooks shared with Hyrule Masquerade and Armory Sync, detours run in mod folder order, each calling the original
  first; each mod passes through when the open drawer is not its own.
