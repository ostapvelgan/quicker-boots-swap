/* Quicker Boots Swap 1.0 - HSML edition (Longshot / Hookshot / Triforce). MIT, see LICENSE and NOTICE.md. Based on Hyrule Masquerade
 * by PixelSage (b22cceb); not part of the Hyrule HUD Suite.
 *
 * PLANNED behaviour (work in progress; this skeleton only hooks the controller update and logs one line): hold D-pad Down for
 * 200 ms or more as adult Link and a boots drawer opens, Iron then Hover boots. Release carries out the choice; A marks Equip or
 * Unequip, B cancels, Y does nothing. A tap of D-pad Down stays the game's own.
 *
 * Game build: the runtime's HsmlInit refuses to start when a hooked function is not in this build of the game (build e0f3ccfa):
 * it logs once ("not started: ...") and installs nothing, as it does for Masquerade. The mod itself has nothing to add. */
#include "hhs.h"
#include "qbs_input.h"
#include <stdio.h>

void f_8038a220(Ctx *c);   /* the controller update (main+0x36A220) */

/* the one site: the controller update's call at main+0x36A1D4; passes straight through */
void qbs_input_update(Ctx *c) {
    static int said;
    f_8038a220(c);
    if (!said) { said = 1; hos_log("[quicker-boots-swap] ready"); }
}
