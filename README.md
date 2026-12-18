# Quicker Boots Swap

An HSML mod for *The Legend of Zelda: Ocarina of Time* (Switch 2) that gives adult Link's boots the quick drawer Hyrule Masquerade
gives masks: hold D-pad Down, pick a pair, release. Based on Hyrule Masquerade by PixelSage (MIT); an independent mod, **not part of
the Hyrule HUD Suite**. Version 1.0, HSML edition (Windows DLL and Linux `.so`); played on Triforce on Linux.

Without the mod, a short press of D-pad Down puts the boots selected in the Equipment screen on or takes them off, and choosing
*which* boots are selected needs the pause menu. With it, you can do that in play.

## What it does
- **Tap D-pad Down** (under 200 ms): the game's own on/off for the selected boots, unchanged.
- **Hold D-pad Down** (200 ms or more), as adult Link in gameplay: the game's own Quick Select opens as a drawer with one tile per pair
  of boots you own, Iron Boots then Hover Boots (the Equipment screen's order). Each tile shows the game's own icon and name. There is
  no tile for the Kokiri Boots. The drawer opens on the pair in the D-pad Down slot (worn or not; on the first tile if the slot holds
  no pair yet). The drawer slides as the mask drawer does, with the game's own `<` `>` arrows and scroll bar; its "By Type / Sort"
  prompt is hidden. Keep D-pad Down held; move the cursor with the sticks.
- **Release on the other pair**: Link wears it, and it becomes the slot's pair (the HUD icon turns blue).
- **Release on the current pair**, with no A press: nothing changes, worn or not.
- **A** marks the tile under the cursor with Equip or Unequip; the drawer stays open and the game never sees the A. A again flips the
  mark; A on another tile moves it. Only the release of D-pad Down carries a mark out, and only on the marked tile. The first A on a
  tile gives Unequip on the worn pair and on the other pair, and Equip on the selected pair when it is not worn. The prompt next to
  the right stick reads "Select / Equip" or "Select / Unequip": what the next A does.
  - Equip: Link wears that pair.
  - Unequip: that pair becomes the slot's pair, not worn (Link is back in the Kokiri Boots). From a worn pair, Unequip on the other
    pair takes the worn pair off, then selects the other pair, not worn.
- **B** cancels and changes nothing. **Y** does nothing and is hidden from the game while the drawer is open.
- The drawer follows the Equipment screen's three states: default boots, Iron worn, Hover worn. Choosing which pair is selected while
  neither is worn only changes the selected pair and its icon (no hop). Putting a pair on or taking it off is one boots change.
- **Tile looks**: blue = the pair that will be worn after the release, light brown = the slot's pair when it will not be worn, other
  tiles normal. Each A plays the tile's Assign animation.
- **Sounds**: each A, and a release that changes something, play the game's generic item equip or unequip sound for both pairs. A
  release that changes nothing plays the drawer's plain close. (Link's hop after the drawer closes plays the boots' own sounds.)
- **Bounce**: after a release that changes what the D-pad Down slot shows, the slot bounces as after a tap (25 ms after a change on
  the same pair, 210 ms after switching to the other pair).
- **Where the drawer does not open**: child Link, adult Link with neither Iron nor Hover Boots, menus, events, and any place where the
  game's own D-pad Down tap would not act: D-pad Down is then exactly the game's, as if the mod were not installed. For child Link
  the first hold after the HUD comes back (a cutscene, a loading screen, time travel) is held back about 0.2 s while the mod finds
  out the age; after that a child's D-pad Down is the game's own.
- **One drawer at a time**: while the R drawer, the mask drawer (Hyrule Masquerade) or the L drawer (Hyrule Armory Sync) is open, this
  mod leaves D-pad Down to the game; while the boots drawer is open, those mods' buttons are left to the game. Their drawers look and
  behave as without this mod.
- Boots are always changed through the game's own equip call, so the drawer cannot reach a state the Equipment screen could not.
- The mod writes nothing to saves or to the game's files.

If the game build is not the expected one (build id e0f3ccfa), or a hook site is not found, the mod logs that once and D-pad Down stays
the game's own for the session. A boots change that does not take changes nothing else and closes like a cancel.

## Tested with
Triforce v1.0 on Linux (the native `.so`), with Hyrule Masquerade (Quick Toggle + Amiibo), Hyrule Armory and Armory Sync, HUD of Time
and the rupee counter installed. See `packages/quicker-boots-swap.json` for the play-test record. The Windows DLL is built by CI and
the gate but not yet played.

## Platforms
| Platform | Implementation |
|---|---|
| Triforce (Linux) via HSML's native Linux loader | native `.so` loaded by HSML (`hsml/`) |
| Longshot / Hookshot (Windows) via HSML | DLL loaded by HSML (`hsml/`), built, not yet played |

No Lichii edition. Install: `INSTALL.md`. Build: `BUILDING.md`. Known issues: `KNOWN_ISSUES.md`.

## License
MIT for the mod's code (PixelSage's copyright kept on what comes from Hyrule Masquerade, ours added); the built DLL and `.so` contain
GPL-3.0-or-later runtime code and are distributed under GPL-3.0-or-later. Details: `NOTICE.md`, `LICENSE`. Credits: `CREDITS.md`.
No game files, decoded executables, other authors' mods or saves are included.
