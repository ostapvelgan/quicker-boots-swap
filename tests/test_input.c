/* Host test of the Quicker Boots Swap input machine (hsml/qbs_input.c, D-pad Down) and its pure helpers, the exact source the module uses.
   The machine is based on Hyrule Masquerade's (PixelSage, MIT) lichii/test_input.c at b22cceb. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../hsml/qbs_input.c"

static int fails;
#define CHECK(cond, what) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", what, __LINE__); fails++; } else printf("PASS: %s\n", what); } while (0)

static QbsInput s;
static uint64_t now;
/* 1 ms per call here (hold = 200): 199 calls are 199 ms, 200 calls are 200 ms */
static uint32_t step(uint32_t held, int gate) { now += 1; return qbs_input_step(&s, held, now, 200, gate); }
static void reset(void) { s = (QbsInput){0}; now = 0; }
/* the press at t = 0 and the first poll at 1 ms; hold DOWN for n polls in all */
static uint32_t hold_for(int polls) { uint32_t o = 0; for (int i = 0; i < polls; i++) o = step(QBS_DOWN, 1); return o; }
#define RSTICK (1u << 24)

int main(void) {
    uint32_t o;
    CHECK(QBS_DOWN == 0x20000u, "D-pad Down is bit 17 of the held word (brief 01)");
    /* tap: below 200 ms the game's own D-pad Down is replayed once, QBS_TAP_FRAMES frames long */
    reset();
    o = step(QBS_DOWN, 1); CHECK(!(o & QBS_DOWN) && !(o & QBS_R), "tap: Down hidden on the press");
    o = hold_for(198);      CHECK(!(o & QBS_DOWN) && s.phase == QBS_PENDING, "tap: 199 ms held is still a tap (nothing opened)");
    o = step(0, 1);         CHECK((o & QBS_DOWN) && s.phase == QBS_TAP && s.taps == 1 && s.opens == 0, "tap: released at 200 polls (199 ms held) -> replayed");
    { int n = 1; for (int i = 0; i < 20; i++) { o = step(0, 1); if (o & QBS_DOWN) n++; }
      CHECK(n == QBS_TAP_FRAMES && s.phase == QBS_IDLE, "tap: replayed for exactly QBS_TAP_FRAMES frames, then idle"); }
    /* hold: 200 ms opens, faking R held, Down hidden */
    reset();
    o = hold_for(200);      CHECK(s.phase == QBS_PENDING && !(o & QBS_R), "hold: 199 ms after the press is not yet open");
    o = step(QBS_DOWN, 1);  CHECK(s.phase == QBS_OPEN && (o & QBS_R) && !(o & QBS_DOWN) && s.opens == 1 && s.taps == 0, "hold: 200 ms opens the drawer (R faked, Down hidden)");
    /* release in the drawer: equip allowed, closes, R released, nothing replayed */
    o = step(0, 1);         CHECK(s.phase == QBS_IDLE && s.equip_ok == 1 && s.closes == 1 && !(o & QBS_R) && !(o & QBS_DOWN), "release: closes with equip_ok, no replayed tap");
    /* B cancels: nothing equipped, drawer stays up till Down is released */
    reset(); hold_for(201);
    o = step(QBS_DOWN | QBS_B, 1); CHECK(s.phase == QBS_CANCELLED && s.equip_ok == 0 && s.cancels == 1 && (o & QBS_R) && (o & QBS_B), "B: cancels, B reaches the game (it closes the drawer), equip_ok 0");
    o = step(QBS_DOWN, 1);  CHECK(s.phase == QBS_CANCELLED && (o & QBS_R), "B: still cancelled while Down is held");
    o = step(0, 1);         CHECK(s.phase == QBS_IDLE && s.equip_ok == 0 && !(o & QBS_R), "B: releasing Down ends it, equip_ok stays 0");
    /* Y and A do nothing in the open drawer: hidden from the game until released */
    reset(); hold_for(201);
    o = step(QBS_DOWN | QBS_Y, 1); CHECK(!(o & QBS_Y) && !(o & QBS_DOWN) && (o & QBS_R) && s.phase == QBS_OPEN, "Y in the drawer: hidden, drawer stays open");
    o = step(QBS_DOWN | QBS_A, 1); CHECK(!(o & QBS_A) && s.phase == QBS_OPEN, "A in the drawer: hidden, drawer stays open");
    o = step(0 | QBS_Y, 1);        CHECK(!(o & QBS_Y) && s.phase == QBS_IDLE && s.equip_ok == 1, "Y still held at the release: hidden until released");
    o = step(QBS_Y, 1);            CHECK(!(o & QBS_Y), "Y held on afterwards: still hidden");
    o = step(0, 1);                CHECK(!(o & QBS_Y), "Y released");
    o = step(QBS_Y, 1);            CHECK((o & QBS_Y), "a new Y press after that reaches the game");
    /* an A or Y already held when the drawer opens is hidden too */
    reset(); hold_for(200); o = step(QBS_DOWN | QBS_A | QBS_Y, 1);
    CHECK(s.phase == QBS_OPEN && !(o & (QBS_A | QBS_Y)), "A and Y held at the open: hidden");
    /* the cancelled drawer hides them too */
    reset(); hold_for(201); step(QBS_DOWN | QBS_B, 1);
    o = step(QBS_DOWN | QBS_Y | QBS_A, 1); CHECK(!(o & (QBS_Y | QBS_A)), "cancelled drawer: A and Y hidden");
    /* the sticks move the cursor in the drawer and never close it or change the outcome */
    reset(); hold_for(201);
    o = step(QBS_DOWN | RSTICK, 1); CHECK(s.phase == QBS_OPEN && (o & RSTICK) && (o & QBS_R), "right stick passes through in the drawer");
    o = step(0, 1); CHECK(s.equip_ok == 1, "release after a stick move: equip_ok");
    /* gate closed: Down passes through untouched for the whole press */
    reset();
    o = step(QBS_DOWN, 0); CHECK((o & QBS_DOWN) && s.phase == QBS_PASS, "gate closed: Down passes");
    o = hold_for(300);     CHECK((o & QBS_DOWN) && s.phase == QBS_PASS && !(o & QBS_R) && s.opens == 0, "gate closed: a hold never opens (the gate opening mid-press changes nothing)");
    o = step(0, 1);        CHECK(!(o & QBS_DOWN) && s.phase == QBS_IDLE, "gate closed: release ends the pass");
    /* a derived controller carries Down from the update before: not a new press */
    reset();
    CHECK(qbs_down_not_new(&s, QBS_DOWN, QBS_DOWN) == 1, "derived controller: Down held and held before -> not a press");
    CHECK(qbs_down_not_new(&s, QBS_DOWN, 0) == 0, "rising edge: a press");
    CHECK(qbs_down_not_new(&s, 0, QBS_DOWN) == 0, "release: not skipped");
    hold_for(1); CHECK(qbs_down_not_new(&s, QBS_DOWN, QBS_DOWN) == 0, "a press being tracked is never 'not new'");
    /* D-pad Up is not ours: it reaches the game untouched in every phase */
    reset();
    o = step(QBS_UP, 1); CHECK((o & QBS_UP) && s.phase == QBS_IDLE, "Up alone: untouched");
    hold_for(201); o = step(QBS_DOWN | QBS_UP, 1); CHECK((o & QBS_UP), "Up while the boots drawer is open: untouched");

    /* the tile plan: none / Iron / Hover / both, Iron then Hover */
    { uint8_t t[4];
      CHECK(qbs_plan_boots(0, 0, t) == 0, "plan: no pair owned -> no tile");
      CHECK(qbs_plan_boots(1, 0, t) == 1 && t[0] == QBS_BOOTS_IRON, "plan: Iron only -> one tile, Iron");
      CHECK(qbs_plan_boots(0, 1, t) == 1 && t[0] == QBS_BOOTS_HOVER, "plan: Hover only -> one tile, Hover");
      CHECK(qbs_plan_boots(1, 1, t) == 2 && t[0] == QBS_BOOTS_IRON && t[1] == QBS_BOOTS_HOVER, "plan: both -> Iron, Hover in that order");
      CHECK(qbs_plan_boots(5, 3, t) == 2, "plan: any non-zero count is owned");
      CHECK(qbs_plan_boots(-1, 0, t) == 0, "plan: an unreadable count (-1) is not owned"); }
    /* the cursor starts on the slot's pair */
    { uint8_t t[2] = { QBS_BOOTS_IRON, QBS_BOOTS_HOVER };
      CHECK(qbs_cursor_tile(QBS_BOOTS_IRON, t, 2) == 0, "cursor: on Iron when Iron is the slot's pair");
      CHECK(qbs_cursor_tile(QBS_BOOTS_HOVER, t, 2) == 1, "cursor: on Hover when Hover is the slot's pair");
      CHECK(qbs_cursor_tile(0, t, 2) == 0, "cursor: first tile when the pair is unknown");
      CHECK(qbs_cursor_tile(QBS_BOOTS_HOVER, t, 1) == 0, "cursor: first tile when the pair is not listed"); }
    /* the name label at open names the tile the cursor starts on */
    CHECK(qbs_caption_tile(0, 1, 1, 2) == 1, "caption: at the open refresh the label names the open tile (Iron slot's pair on tile 1)");
    CHECK(qbs_caption_tile(0, 0, 1, 2) == 0, "caption: not an open refresh: the game's own index");
    CHECK(qbs_caption_tile(0, 1, -1, 2) == 0, "caption: no open tile yet: the game's own index");
    CHECK(qbs_caption_tile(0, 1, 2, 2) == 0, "caption: an open tile past the list: the game's own index");
    /* the release's pair: the game's own selection, not the caption's stale tile 0 */
    { uint8_t t[2] = { QBS_BOOTS_IRON, QBS_BOOTS_HOVER };
      CHECK(qbs_release_item(0, t, 2, QBS_BOOTS_HOVER) == QBS_BOOTS_IRON, "release item: selection on tile 0 -> Iron");
      CHECK(qbs_release_item(1, t, 2, QBS_BOOTS_IRON) == QBS_BOOTS_HOVER, "release item: selection on tile 1 -> Hover, whatever the caption");
      /* play check: Iron worn, cursor opened on Iron (tile 0 of Iron+Hover) and not moved: the pair must be Iron, so the release changes nothing */
      CHECK(qbs_release_outcome(1, qbs_release_item(qbs_cursor_tile(QBS_BOOTS_IRON, t, 2), t, 2, QBS_BOOTS_HOVER), QBS_BOOTS_IRON) == QBS_REL_NOTHING, "release without moving on the worn Iron: nothing");
      /* ... and on the worn Hover (tile 1) with the caption stale on tile 0 */
      CHECK(qbs_release_outcome(1, qbs_release_item(qbs_cursor_tile(QBS_BOOTS_HOVER, t, 2), t, 2, QBS_BOOTS_IRON), QBS_BOOTS_HOVER) == QBS_REL_NOTHING, "release without moving on the worn Hover: nothing");
      CHECK(qbs_release_item(5, t, 2, QBS_BOOTS_HOVER) == QBS_BOOTS_HOVER, "release item: selection out of range -> the fallback");
      CHECK(qbs_release_item(-1, t, 2, QBS_BOOTS_IRON) == QBS_BOOTS_IRON, "release item: selection unreadable (-1) -> the fallback"); }
    /* hiding and restoring a pane we share with another drawer */
    CHECK(qbs_pane_hide(1) == 1, "pane hide: a visible pane is hidden by us");
    CHECK(qbs_pane_hide(0) == 0, "pane hide: an already hidden pane is not ours to put back");
    CHECK(qbs_pane_restore(1, 0) == 1, "pane restore: we hid it and it is still hidden -> show");
    CHECK(qbs_pane_restore(1, 1) == 0, "pane restore: we hid it but it is visible again -> leave");
    CHECK(qbs_pane_restore(0, 0) == 0, "pane restore: another drawer hid it -> leave hidden");
    CHECK(qbs_pane_restore(0, 1) == 0, "pane restore: we did not hide it, visible -> leave");
    /* the release outcome */
    CHECK(qbs_release_outcome(1, QBS_BOOTS_HOVER, QBS_BOOTS_IRON) == QBS_REL_EQUIP, "release on the other pair wears it");
    CHECK(qbs_release_outcome(1, QBS_BOOTS_IRON, QBS_BOOTS_IRON) == QBS_REL_NOTHING, "release on the current pair does nothing");
    CHECK(qbs_release_outcome(0, QBS_BOOTS_HOVER, QBS_BOOTS_IRON) == QBS_REL_NOTHING, "cancel (B): nothing, whatever the cursor");
    CHECK(qbs_release_outcome(1, QBS_BOOTS_HOVER, 0) == QBS_REL_EQUIP, "release with the slot's pair unknown: the cursor's pair is worn");
    CHECK(qbs_release_outcome(1, 0, QBS_BOOTS_IRON) == QBS_REL_NOTHING, "release on nothing: nothing");
    /* the open gate: adult, gameplay, at least one pair owned */
    CHECK(qbs_open_gate(1, 1, 3) == 1, "gate: adult, gameplay, both pairs -> open");
    CHECK(qbs_open_gate(1, 1, 1) == 1, "gate: one pair -> open (one tile)");
    CHECK(qbs_open_gate(0, 1, 3) == 0, "gate: child -> native");
    CHECK(qbs_open_gate(1, 0, 3) == 0, "gate: not gameplay (menu, event, loading) -> native");
    CHECK(qbs_open_gate(1, 1, 0) == 0, "gate: no special boots -> native");
    CHECK(qbs_open_gate(-1, 1, 3) == 0, "gate: age unreadable -> native");
    CHECK(qbs_open_gate(qbs_age_arg(0), 1, 3) == 0, "age latch child -> gate closed (native)");
    CHECK(qbs_open_gate(qbs_age_arg(1), 1, 3) == 1, "age latch adult -> gate open");
    CHECK(qbs_open_gate(qbs_age_arg(-1), 1, 3) == 1, "age latch not seen yet -> taken as adult");
    CHECK(qbs_age_rearm(0, 0, 1) == -1, "re-arm: child latch + gate rises -> unknown");
    CHECK(qbs_age_rearm(1, 0, 1) == -1, "re-arm: adult latch + gate rises -> unknown");
    CHECK(qbs_age_rearm(0, 1, 1) == 0, "re-arm: gate stays up keeps the child latch");
    CHECK(qbs_age_rearm(1, 1, 1) == 1, "re-arm: gate stays up keeps the adult latch");
    CHECK(qbs_age_rearm(0, 1, 0) == 0, "re-arm: gate falls keeps the latch");
    CHECK(qbs_age_rearm(0, 0, 0) == 0, "re-arm: gate stays down keeps the latch");
    CHECK(qbs_open_gate(qbs_age_arg(qbs_age_rearm(0, 0, 1)), 1, 3) == 1, "after time travel the adult hold opens the drawer again");
    CHECK(qbs_guard_ok(0, 0) == 1, "guard: nothing held, no other drawer -> ours");
    CHECK(qbs_guard_ok(QBS_R, 0) == 0, "guard: R held -> left to the game");
    CHECK(qbs_guard_ok(QBS_UP, 0) == 0, "guard: Up held -> left to the game");
    CHECK(qbs_guard_ok(QBS_DOWN, 1) == 0, "guard: another Quick Select open -> left to the game");
    CHECK(qbs_guard_ok(QBS_DOWN, 0) == 1, "guard: Down alone, none open -> ours");

    /* the prompt (brief 03c): due once per open, on the open the game just passed, whatever the array call's screen was */
    CHECK(qbs_prompt_due(1, 1, 1, 1, 3, 3, 2) == 1, "prompt: ours, fresh layout from this open, not yet applied -> due");
    CHECK(qbs_prompt_due(1, 1, 1, 1, 3, 3, 3) == 0, "prompt: already applied for this open -> not again");
    CHECK(qbs_prompt_due(1, 1, 1, 1, 2, 3, 2) == 0, "prompt: the layout is from an earlier open -> wait");
    CHECK(qbs_prompt_due(1, 1, 0, 1, 3, 3, 2) == 0, "prompt: no open method since the list build -> wait");
    CHECK(qbs_prompt_due(1, 1, 1, 0, 3, 3, 2) == 0, "prompt: no screen yet -> wait");
    CHECK(qbs_prompt_due(1, 0, 1, 1, 3, 3, 2) == 0, "prompt: not our drawer (R, Sync, mask) -> never");
    CHECK(qbs_prompt_due(0, 1, 1, 1, 3, 3, 2) == 0, "prompt: drawer not open (cancelled, closed) -> never");
    CHECK(qbs_sort_restore_due(1, 0, 1, 1) == 1, "sort restore: we wrote, not our open, same layout -> restore now");
    CHECK(qbs_sort_restore_due(1, 1, 1, 1) == 0, "sort restore: our own open -> no");
    CHECK(qbs_sort_restore_due(0, 0, 1, 1) == 0, "sort restore: nothing written -> no");
    CHECK(qbs_sort_restore_due(1, 0, 1, 0) == 0, "sort restore: another layout -> no");
    CHECK(qbs_sort_restore_due(1, 0, 0, 1) == 0, "sort restore: layout not plausible -> no");
    CHECK(qbs_prompt_keep_due(1, 1, 1, 1, 1) == 1, "prompt keep: applied this open on the same layout -> read back each frame");
    CHECK(qbs_prompt_keep_due(1, 1, 1, 0, 1) == 0, "prompt keep: not applied this open -> no");
    CHECK(qbs_prompt_keep_due(1, 1, 1, 1, 0) == 0, "prompt keep: another layout -> no");
    CHECK(qbs_prompt_keep_due(1, 0, 1, 1, 1) == 0, "prompt keep: another drawer -> no");
    CHECK(qbs_prompt_keep_due(0, 1, 1, 1, 1) == 0, "prompt keep: not open -> no");
    CHECK(qbs_scale_stale(0.5489f, 0.5489f, 0.5489f) == 0, "icon: scale as set -> not stale");
    CHECK(qbs_scale_stale(1.0f, 1.0f, 0.5489f) == 1, "icon: the game put the scale back to 1 -> stale");
    CHECK(qbs_scale_stale(0.5489f, 1.0f, 0.5489f) == 1, "icon: one axis rewritten -> stale");
    CHECK(qbs_scale_stale(0.5495f, 0.5485f, 0.5489f) == 0, "icon: float noise inside the tolerance -> not stale");

    printf(fails ? "\n%d FAILED\n" : "\nall input checks passed\n", fails);
    return fails != 0;
}
