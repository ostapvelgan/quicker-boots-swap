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
    CHECK(s.phase == QBS_OPEN && !(o & QBS_Y) && (o & QBS_A), "Y held at the open: hidden; A held at the open reaches the game");
    CHECK(s.a_presses == 0 && !s.hide_a, "A held at the open: not a press of the drawer's, not hidden");
    o = step(QBS_DOWN | QBS_A, 1); CHECK((o & QBS_A) && s.a_presses == 0, "A held on through the open: still the game's, no press counted");
    o = step(QBS_DOWN, 1); CHECK(!(o & QBS_A) && s.a_presses == 0, "A released");
    o = step(QBS_DOWN | QBS_A, 1); CHECK(!(o & QBS_A) && s.a_presses == 1 && s.hide_a, "a new A press after that: counted once, hidden");
    o = step(QBS_DOWN | QBS_A, 1); CHECK(!(o & QBS_A) && s.a_presses == 1, "A held on: not counted again, still hidden");
    o = step(QBS_DOWN, 1); o = step(QBS_DOWN | QBS_A, 1); CHECK(s.a_presses == 2 && !(o & QBS_A), "a second press counts");
    /* A held when the drawer closes stays hidden until released (it was a press of the drawer's) */
    o = step(QBS_A, 1); CHECK(!(o & QBS_A) && s.phase == QBS_IDLE, "A held through the release: hidden");
    o = step(0, 1); o = step(QBS_A, 1); CHECK((o & QBS_A), "a new A press afterwards reaches the game");
    /* A held at the open and kept to the close is the game's the whole time */
    reset(); hold_for(200); step(QBS_DOWN | QBS_A, 1); o = step(0 | QBS_A, 1);
    CHECK((o & QBS_A) && s.phase == QBS_IDLE && s.a_presses == 0, "A held at the open, drawer released: A still passes");
    /* the Down tap the release asks for (tap_req): after a settle, the game's own Down for QBS_TAP_FRAMES frames; not a player tap */
    reset(); hold_for(201); step(0, 1); s.tap_req = 1;
    o = step(0, 1); CHECK(s.phase == QBS_SETTLE && s.tap_req == 0 && !(o & QBS_DOWN), "tap_req: settle first, no Down yet");
    { int n = 0, sf = 0; for (int i = 0; i < 40 && s.phase != QBS_IDLE; i++) { o = step(0, 1); if (s.phase == QBS_SETTLE) sf++; if (o & QBS_DOWN) n++; }
      CHECK(n == QBS_TAP_FRAMES && sf >= 1 && s.phase == QBS_IDLE && s.taps == 0, "tap_req: replayed Down for QBS_TAP_FRAMES frames, then idle, not counted as a player tap"); }
    /* round 2: the replay waits for the gameplay gate (the drawer's close animation hides the HUD; the game ignores a Down tap then) */
    reset(); hold_for(201); step(0, 1); s.tap_req = 1;
    { int n = 0; for (int i = 0; i < 30; i++) { o = step(0, 0); if (o & QBS_DOWN) n++; }
      CHECK(n == 0 && s.phase == QBS_IDLE && s.tap_req == 1, "tap_req: not replayed while the gate is closed, stays asked for");
      o = step(0, 1); CHECK(s.phase == QBS_SETTLE && s.tap_req == 0, "tap_req: the gate rising starts the settle");
      n = 0; for (int i = 0; i < 40 && s.phase != QBS_IDLE; i++) { o = step(0, 1); if (o & QBS_DOWN) n++; }
      CHECK(n == QBS_TAP_FRAMES && s.rtaps == 1, "tap_req: replayed after the gate rose, counted as a requested tap"); }
    reset(); hold_for(201); step(0, 1); s.tap_req = 1;
    for (int i = 0; i < QBS_TAP_WAIT_FRAMES + 5; i++) step(0, 0);
    CHECK(s.tap_req == 0 && s.giveups == 1 && s.phase == QBS_IDLE, "tap_req: given up when the gate never rises (no stale tap later)");
    o = step(0, 1); CHECK(s.phase == QBS_IDLE && !(o & QBS_DOWN), "tap_req: nothing replayed after the give-up");
    /* the user's cases from the play check, as observable release outcomes (item, cur, worn) */
    { int pair, wa, rc, nm, nc;
      qbs_a_step(-1, 0, 1, qbs_first_choice(1 == 1, 1), &nm, &nc);   /* worn Iron: the first A reads Unequip */
      rc = qbs_release_final(1, nm, nc, 1, 1, 1); qbs_release_result(rc, 1, 1, 1, &pair, &wa);
      CHECK(nc == QBS_CH_UNEQUIP && rc == QBS_REL_UNEQUIP_CUR && wa == 0 && qbs_need_tap(0, 1), "case: worn Iron, A -> Unequip, release -> wanted not worn, a tap is due");
      qbs_a_step(-1, 0, 2, qbs_first_choice(2 == 1, 1), &nm, &nc);   /* unworn Hover while Iron is worn: the first A reads Equip */
      rc = qbs_release_final(1, nm, nc, 2, 1, 1); qbs_release_result(rc, 2, 1, 1, &pair, &wa);
      CHECK(nc == QBS_CH_UNEQUIP && rc == QBS_REL_UNEQUIP_OTHER && pair == 2 && wa == 0, "case: other pair, first A -> Unequip, release -> selected, not worn");
      rc = qbs_release_final(1, -1, 0, 2, 1, 1); qbs_release_result(rc, 2, 1, 1, &pair, &wa);
      CHECK(rc == QBS_REL_EQUIP && pair == 2 && wa == 1, "case: other pair, no A -> a plain release equips it");
      qbs_a_step(2, QBS_CH_UNEQUIP, 2, qbs_first_choice(0, 1), &nm, &nc);
      rc = qbs_release_final(1, nm, nc, 2, 1, 1); qbs_release_result(rc, 2, 1, 1, &pair, &wa);
      CHECK(nc == QBS_CH_EQUIP && rc == QBS_REL_EQUIP && pair == 2 && wa == 1, "case: other pair, second A -> Equip, release -> selected and worn");
      qbs_a_step(-1, 0, 1, qbs_first_choice(1 == 1, 0), &nm, &nc);   /* slot's pair Iron, not worn: the first A reads Equip */
      rc = qbs_release_final(1, nm, nc, 1, 1, 0); qbs_release_result(rc, 1, 1, 0, &pair, &wa);
      CHECK(nc == QBS_CH_EQUIP && rc == QBS_REL_WEAR && wa == 1 && qbs_need_tap(1, 0), "case: unworn slot pair, A -> Equip, release -> wanted worn, a tap is due");
      rc = qbs_release_final(1, 2, QBS_CH_UNEQUIP, 2, 1, 1); qbs_release_result(rc, 2, 1, 1, &pair, &wa);
      CHECK(rc == QBS_REL_UNEQUIP_OTHER && pair == 2 && wa == 0, "case: release on the other pair with its mark Unequip -> selected, not worn");
      rc = qbs_release_final(1, 1, QBS_CH_UNEQUIP, 2, 1, 1); CHECK(rc != QBS_REL_NOTHING, "case: a mark on the other tile never silences the release");
      qbs_a_step(1, QBS_CH_UNEQUIP, 1, 1, &nm, &nc); CHECK(nc == QBS_CH_EQUIP, "case: a second A on the same tile flips Unequip back to Equip"); }
    /* a tap_req left over from before an open is dropped by the open (never replayed inside the drawer) */
    reset(); step(QBS_DOWN, 1); s.tap_req = 1; hold_for(205);
    CHECK(s.phase == QBS_OPEN && s.tap_req == 0, "tap_req left pending at the open is cleared, never replayed inside the drawer");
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
    { uint64_t last = 5000; CHECK(!qbs_other_open(1, QBS_B, 1000, &last, ~0ULL), "other_open: a clock behind the last sighting does not wrap into a kept flag"); }
    /* sticky other_open: the update runs per pad and some pads' held words lack L, so the opening buttons of ANOTHER drawer are looked for across pads, in time */
    { const uint64_t W = 100000000ULL, F = 16000000ULL; uint64_t last = 0, t = F; int ok = 1;
      const uint32_t openers[] = { 1u << 12, 1u << 13, 1u << 14, 1u << 15, QBS_UP };
      for (int i = 0; i < 5; i++) { last = 0; t += F; if (!qbs_other_open(1, openers[i], t, &last, W)) ok = 0; }
      CHECK(ok, "other_open: stands while L, R, ZL, ZR or D-pad Up (the mask drawer) is held");
      last = 0; t = F; int kept = 1;
      for (int i = 0; i < 125; i++) { t += F; if (!qbs_other_open(1, (1u << 13) | QBS_DOWN, t, &last, W)) kept = 0;
        if (!qbs_other_open(1, QBS_DOWN, t, &last, W)) kept = 0; if (!qbs_other_open(1, 0, t, &last, W)) kept = 0; }
      CHECK(kept, "other_open: pads without the button between pads with it do not drop the flag");
      int gone = 0; for (int i = 0; i < 10; i++) { t += F; if (!qbs_other_open(1, QBS_B, t, &last, W)) { gone = 1; break; } }
      CHECK(gone, "other_open: dead once no pad had an opening button for 100 ms (cancel, then release)");
      CHECK(!qbs_other_open(1, QBS_B, t + 5 * F, &last, W) && !qbs_other_open(1, 0, t + 50 * F, &last, W), "other_open: stays dead");
      last = 0; t = F; int dn = 1; for (int i = 0; i < 30; i++) { t += F; if (qbs_other_open(1, QBS_DOWN, t, &last, W) && i > 7) dn = 0; }
      CHECK(dn, "other_open: our own Down held after a cancel does not keep the flag (the boots drawer can open)");
      last = 0; CHECK(!qbs_other_open(1, QBS_B, F, &last, W), "other_open: no opening button ever seen: no flag");
      last = 0; CHECK(!qbs_other_open(0, 1u << 14, F, &last, W), "other_open: no flag, no other drawer"); }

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

    /* the A step: the mark and the next action (Masquerade's a_step) */
    CHECK(qbs_first_choice(1, 1) == QBS_CH_UNEQUIP, "first choice: the worn pair offers Unequip");
    CHECK(qbs_first_choice(1, 0) == QBS_CH_EQUIP, "first choice: the slot's pair not worn offers Equip");
    CHECK(qbs_first_choice(0, 1) == QBS_CH_UNEQUIP && qbs_first_choice(0, 0) == QBS_CH_UNEQUIP, "first choice: another pair offers Unequip (a plain release already equips it)");
    CHECK(qbs_first_choice(1, -1) == QBS_CH_UNEQUIP, "first choice: worn state unreadable on the current pair offers Unequip");
    { int nm, nc;
      qbs_a_step(-1, QBS_CH_EQUIP, 2, QBS_CH_EQUIP, &nm, &nc); CHECK(nm == 2 && nc == QBS_CH_EQUIP, "A on Hover (not marked): marked Equip");
      qbs_a_step(2, QBS_CH_EQUIP, 2, QBS_CH_EQUIP, &nm, &nc);  CHECK(nm == 2 && nc == QBS_CH_UNEQUIP, "A again on Hover: Unequip");
      qbs_a_step(2, QBS_CH_UNEQUIP, 2, QBS_CH_EQUIP, &nm, &nc); CHECK(nm == 2 && nc == QBS_CH_EQUIP, "A a third time: Equip again");
      qbs_a_step(2, QBS_CH_UNEQUIP, 1, QBS_CH_UNEQUIP, &nm, &nc); CHECK(nm == 1 && nc == QBS_CH_UNEQUIP, "A on Iron (worn pair): the mark moves, first action Unequip");
      qbs_a_step(2, QBS_CH_EQUIP, 1, QBS_CH_EQUIP, &nm, &nc); CHECK(nm == 1 && nc == QBS_CH_EQUIP, "A on Iron after Hover: the mark moves, Equip"); }
    /* the label names what the NEXT A would do (hm_label_choice): a pure function of (mark, choice, tile, first) */
    CHECK(qbs_label_choice(2, QBS_CH_UNEQUIP, 2, QBS_CH_EQUIP) == QBS_CH_EQUIP, "label: the marked tile shows what the next A makes of its mark (Unequip -> Equip)");
    CHECK(qbs_label_choice(2, QBS_CH_EQUIP, 2, QBS_CH_EQUIP) == QBS_CH_UNEQUIP, "label: the marked tile shows what the next A makes of its mark (Equip -> Unequip)");
    CHECK(qbs_label_choice(2, QBS_CH_UNEQUIP, 1, QBS_CH_UNEQUIP) == QBS_CH_UNEQUIP, "label: another tile shows its own first action (Unequip)");
    CHECK(qbs_label_choice(2, QBS_CH_UNEQUIP, 1, QBS_CH_EQUIP) == QBS_CH_EQUIP, "label: another tile shows its own first action (Equip)");
    { /* the sequence that went out of phase: A, A, A on one tile; then A on tile 1, move to tile 2, A */
      int m = -1, ch = QBS_CH_EQUIP, nm, nc, first = QBS_CH_EQUIP, shown, i;
      int want[3] = { QBS_CH_EQUIP, QBS_CH_UNEQUIP, QBS_CH_EQUIP };   /* the label before each press = what that press then marks */
      for (i = 0; i < 3; i++) {
          shown = qbs_label_choice(m, ch, 2, first);
          qbs_a_step(m, ch, 2, first, &nm, &nc);
          CHECK(shown == want[i] && shown == nc, "label: before each of A, A, A on one tile the label equals what that press marks");
          m = nm; ch = nc;
      }
      qbs_a_step(m, ch, 1, QBS_CH_UNEQUIP, &nm, &nc); m = nm; ch = nc;   /* A on tile 1 (worn) */
      CHECK(qbs_label_choice(m, ch, 1, QBS_CH_UNEQUIP) == QBS_CH_EQUIP, "label: on the marked tile 1 the next A would Equip");
      CHECK(qbs_label_choice(m, ch, 2, QBS_CH_EQUIP) == QBS_CH_EQUIP, "label: moved to tile 2 (unmarked) shows its first action");
    }
    CHECK(qbs_label_choice(-1, QBS_CH_UNEQUIP, 1, QBS_CH_EQUIP) == QBS_CH_EQUIP, "label: no mark shows the first action");
    /* the release with a mark */
    CHECK(qbs_release_final(1, -1, 0, 2, 1, 1) == QBS_REL_EQUIP, "release: plain, another pair -> equip it");
    CHECK(qbs_release_final(1, -1, 0, 1, 1, 1) == QBS_REL_NOTHING, "release: plain on the slot's pair, worn -> nothing");
    CHECK(qbs_release_final(1, -1, 0, 1, 1, 0) == QBS_REL_NOTHING, "release: plain on the slot's pair, not worn -> nothing (Equip is a mark)");
    CHECK(qbs_release_final(0, 2, QBS_CH_EQUIP, 2, 1, 1) == QBS_REL_NOTHING, "release: B -> nothing, mark or not");
    CHECK(qbs_release_final(1, 2, QBS_CH_EQUIP, 2, 1, 1) == QBS_REL_EQUIP, "release: Equip on Hover -> equip it");
    CHECK(qbs_release_final(1, 2, QBS_CH_UNEQUIP, 2, 1, 1) == QBS_REL_UNEQUIP_OTHER, "release: Unequip on Hover (Iron is the pair) -> Hover becomes the pair, not worn");
    CHECK(qbs_release_final(1, 1, QBS_CH_UNEQUIP, 1, 1, 1) == QBS_REL_UNEQUIP_CUR, "release: Unequip on the worn pair -> it comes off");
    CHECK(qbs_release_final(1, 1, QBS_CH_UNEQUIP, 1, 1, 0) == QBS_REL_NOTHING, "release: Unequip on the pair that is already off -> nothing to do");
    CHECK(qbs_release_final(1, 1, QBS_CH_EQUIP, 1, 1, 0) == QBS_REL_WEAR, "release: Equip on the slot's pair that is off -> wear it");
    CHECK(qbs_release_final(1, 1, QBS_CH_EQUIP, 1, 1, 1) == QBS_REL_NOTHING, "release: Equip on the worn pair -> nothing");
    CHECK(qbs_release_final(1, 1, QBS_CH_UNEQUIP, 2, 1, 1) == QBS_REL_EQUIP, "release: the mark is on another tile than the cursor -> plain release of the cursor's");
    { int pair, wa;
      qbs_release_result(QBS_REL_EQUIP, 2, 1, 1, &pair, &wa); CHECK(pair == 2 && wa == 1, "result: equip -> that pair, worn");
      qbs_release_result(QBS_REL_UNEQUIP_OTHER, 2, 1, 1, &pair, &wa); CHECK(pair == 2 && wa == 0, "result: unequip on another pair -> it is the pair, not worn");
      qbs_release_result(QBS_REL_UNEQUIP_CUR, 1, 1, 1, &pair, &wa); CHECK(pair == 1 && wa == 0, "result: unequip on the worn pair -> still the pair, off");
      qbs_release_result(QBS_REL_NOTHING, 2, 1, 0, &pair, &wa); CHECK(pair == 1 && wa == 0, "result: nothing -> as it was");
      qbs_release_result(QBS_REL_WEAR, 1, 1, 0, &pair, &wa); CHECK(pair == 1 && wa == 1, "result: wear -> worn"); }
    CHECK(qbs_need_tap(1, 0) == 1 && qbs_need_tap(0, 1) == 1 && qbs_need_tap(1, 1) == 0 && qbs_need_tap(0, 0) == 0 && qbs_need_tap(1, -1) == 0, "need tap: only when the worn flag is known and differs");
    CHECK(qbs_release_steps(QBS_REL_EQUIP) == QBS_STEP_SELECT && qbs_release_steps(QBS_REL_UNEQUIP_OTHER) == (QBS_STEP_SELECT | QBS_STEP_TAKEOFF), "steps: equip selects and wears; unequip on another pair selects, then takes off");
    CHECK(qbs_release_steps(QBS_REL_WEAR) == 0 && qbs_release_steps(QBS_REL_UNEQUIP_CUR) == 0 && qbs_release_steps(QBS_REL_NOTHING) == 0, "steps: the same-pair outcomes make no calls of their own (the game's tap)");
    CHECK(qbs_takeoff_now(QBS_REL_UNEQUIP_OTHER, 1) == 1 && qbs_takeoff_now(QBS_REL_UNEQUIP_OTHER, 0) == 0 && qbs_takeoff_now(QBS_REL_UNEQUIP_OTHER, -1) == 0, "take-off: only when the select left the pair worn, never on an unreadable flag");
    CHECK(qbs_takeoff_now(QBS_REL_EQUIP, 1) == 0 && qbs_takeoff_now(QBS_REL_WEAR, 1) == 0 && qbs_takeoff_now(QBS_REL_UNEQUIP_CUR, 1) == 0 && qbs_takeoff_now(QBS_REL_NOTHING, 1) == 0, "take-off: never for an outcome that ends worn or has no select");
    /* the poll after a release's requested tap: decide from the flag read right before, bounded by time, the user's input wins */
    CHECK(qbs_poll_decide(0, 0, 100, QBS_POLL_LIMIT_MS, 0) == QBS_POLL_DONE && qbs_poll_decide(1, 1, 100, QBS_POLL_LIMIT_MS, 0) == QBS_POLL_DONE, "poll: the flag equals the wanted state -> stop, never a replay (no double flip)");
    CHECK(qbs_poll_decide(0, 1, 100, QBS_POLL_LIMIT_MS, 0) == QBS_POLL_REPLAY && qbs_poll_decide(1, 0, 2900, QBS_POLL_LIMIT_MS, 0) == QBS_POLL_REPLAY, "poll: the flag differs, within the time -> replay again");
    CHECK(qbs_poll_decide(0, 1, QBS_POLL_LIMIT_MS + 1, QBS_POLL_LIMIT_MS, 0) == QBS_POLL_TIMEOUT && qbs_poll_decide(0, 1, QBS_POLL_LIMIT_MS, QBS_POLL_LIMIT_MS, 0) == QBS_POLL_REPLAY, "poll: past the time bound -> give up (no retry count)");
    CHECK(qbs_poll_decide(0, 1, 100, QBS_POLL_LIMIT_MS, 1) == QBS_POLL_CANCEL && qbs_poll_decide(0, 0, 100, QBS_POLL_LIMIT_MS, 1) == QBS_POLL_CANCEL, "poll: the user's input cancels, whatever the flag");
    CHECK(qbs_poll_decide(0, -1, 100, QBS_POLL_LIMIT_MS, 0) == QBS_POLL_WAIT && qbs_poll_decide(0, -1, QBS_POLL_LIMIT_MS + 5, QBS_POLL_LIMIT_MS, 0) == QBS_POLL_TIMEOUT, "poll: an unreadable flag is never replayed on, it waits until the bound");
    CHECK(qbs_poll_cancel(QBS_PASS, 0, 0, 1, 1, 1) == 1 && qbs_poll_cancel(QBS_PENDING, 0, 0, 1, 1, 1) == 1 && qbs_poll_cancel(QBS_OPEN, 0, 0, 1, 1, 1) == 1 && qbs_poll_cancel(QBS_CANCELLED, 0, 0, 1, 1, 1) == 1, "cancel: the user's Down (pass, pending, open, cancelled) cancels");
    CHECK(qbs_poll_cancel(QBS_IDLE, 0, 0, 1, 1, 1) == 0 && qbs_poll_cancel(QBS_SETTLE, 0, 0, 1, 1, 1) == 0 && qbs_poll_cancel(QBS_TAP, 0, 0, 1, 1, 1) == 0 && qbs_poll_cancel(QBS_DONE, 0, 0, 1, 1, 1) == 0, "cancel: our own replay phases do not cancel");
    CHECK(qbs_poll_cancel(QBS_IDLE, 1, 0, 1, 1, 1) == 1, "cancel: another drawer open cancels");
    CHECK(qbs_poll_cancel(QBS_IDLE, 0, QBS_SETTLE_FRAMES + 1, 1, 1, 1) == 1 && qbs_poll_cancel(QBS_IDLE, 0, QBS_SETTLE_FRAMES, 1, 1, 1) == 0, "cancel: the gate down longer than the settle, after a replay, cancels");
    CHECK(qbs_poll_cancel(QBS_IDLE, 0, 100, 0, 1, 1) == 0, "cancel: before the first replay a closed gate is only waited for");
    CHECK(qbs_poll_cancel(QBS_IDLE, 0, 0, 1, 1, 0) == 1 && qbs_poll_cancel(QBS_IDLE, 0, 0, 1, 0, 1) == 1 && qbs_poll_cancel(QBS_IDLE, 0, 0, 1, -1, 1) == 0 && qbs_poll_cancel(QBS_IDLE, 0, 0, 1, 0, 0) == 0, "cancel: the age changing between two known values cancels, unknown does not");
    /* tile looks while open */
    CHECK(qbs_look_open(1, 1, 1, -1, 0) == QBS_LOOK_BLUE && qbs_look_open(2, 1, 1, -1, 0) == QBS_LOOK_NORMAL, "look: worn pair blue, other normal");
    CHECK(qbs_look_open(1, 1, 0, -1, 0) == QBS_LOOK_BROWN && qbs_look_open(2, 1, 0, -1, 0) == QBS_LOOK_NORMAL, "look: slot's pair not worn is light brown");
    CHECK(qbs_look_open(2, 1, 1, 2, QBS_CH_EQUIP) == QBS_LOOK_BLUE && qbs_look_open(1, 1, 1, 2, QBS_CH_EQUIP) == QBS_LOOK_NORMAL, "look: Equip on Hover -> Hover blue, Iron normal");
    CHECK(qbs_look_open(2, 1, 1, 2, QBS_CH_UNEQUIP) == QBS_LOOK_BROWN && qbs_look_open(1, 1, 1, 2, QBS_CH_UNEQUIP) == QBS_LOOK_NORMAL, "look: Unequip on Hover -> Hover brown, Iron normal");
    CHECK(qbs_look_open(1, 1, 1, 1, QBS_CH_UNEQUIP) == QBS_LOOK_BROWN, "look: Unequip on the worn pair -> brown");
    CHECK(qbs_look_open(1, 1, 0, 1, QBS_CH_EQUIP) == QBS_LOOK_BLUE, "look: Equip on the slot's pair that is off -> blue");
    CHECK(qbs_look_open(1, 0, 0, -1, 0) == QBS_LOOK_NORMAL, "look: unknown pair -> normal");
    CHECK(qbs_look_open(2, 1, 1, 2, QBS_CH_EQUIP) != qbs_look_open(2, 1, 1, 2, QBS_CH_UNEQUIP), "look: the mark's action changes the look");
    CHECK(qbs_look_close(2, 2, 0) == QBS_LOOK_BROWN && qbs_look_close(1, 2, 0) == QBS_LOOK_NORMAL && qbs_look_close(2, 2, 1) == QBS_LOOK_BLUE, "look at close: from the release's pair and worn state");

    /* the prompt label: the game's own text, then " / Equip  " or " / Unequip  " (two plain spaces), then a zero */
    { uint8_t o[96]; const uint8_t g[] = { 'S','e','l','e','c','t' };
      int n = qbs_prompt_label(g, 6, QBS_CH_EQUIP, o, sizeof o);
      CHECK(n == 16 && memcmp(o, "Select / Equip  ", 16) == 0 && o[16] == 0, "label: Select / Equip, two spaces, a zero after");
      n = qbs_prompt_label(g, 6, QBS_CH_UNEQUIP, o, sizeof o);
      CHECK(n == 18 && memcmp(o, "Select / Unequip  ", 18) == 0 && o[18] == 0, "label: Select / Unequip");
      CHECK(qbs_prompt_label(g, 0, QBS_CH_EQUIP, o, sizeof o) == -1, "label: an empty game text is refused");
      CHECK(qbs_prompt_label(g, 65, QBS_CH_EQUIP, o, sizeof o) == -1, "label: a game text over 64 bytes is refused");
      CHECK(qbs_prompt_label(g, 6, QBS_CH_UNEQUIP, o, 18) == -1 && qbs_prompt_label(g, 6, QBS_CH_UNEQUIP, o, 19) == 18, "label: the zero must fit in the buffer");
      CHECK(qbs_prompt_label(g, 6, 7, o, sizeof o) == 16, "label: an unknown choice reads as Equip"); }
    CHECK(qbs_box_holds(0x5000, 3, 0x5000, 3) == 1 && qbs_box_holds(0x5000, 3, 0x5000, 4) == 0 && qbs_box_holds(0x5008, 3, 0x5000, 3) == 0 && qbs_box_holds(0, 3, 0, 3) == 0, "box holds: same pointer and length, never a null pointer");
    CHECK(qbs_text_outside(0x90000, 0x20000, 0x20100) == 1 && qbs_text_outside(0x20010, 0x20000, 0x20100) == 0 && qbs_text_outside(0x100, 0x20000, 0x20100) == 0, "text outside: not in the scratch window, not a small value");

    /* slice 05: the Equipment sounds per step, the release's sound plan, the bounce */
    { int k = 0, b = 0;
      CHECK(qbs_step_sound(QBS_BOOTS_IRON, QBS_CH_EQUIP, &k, &b) == 1 && k == QBS_SND_GENERIC_A && b == QBS_SND_BEFORE_UNEQUIPPED, "step sound: Equip on Iron = Iron's kind, before unequipped");
      CHECK(qbs_step_sound(QBS_BOOTS_HOVER, QBS_CH_EQUIP, &k, &b) == 1 && k == QBS_SND_GENERIC_B && b == QBS_SND_BEFORE_UNEQUIPPED, "step sound: Equip on Hover = Hover's kind");
      CHECK(qbs_step_sound(QBS_BOOTS_HOVER, QBS_CH_UNEQUIP, &k, &b) == 1 && k == QBS_SND_GENERIC_B && b == QBS_SND_BEFORE_EQUIPPED, "step sound: Unequip on Hover = Hover's kind, before equipped");
      CHECK(qbs_step_sound(QBS_BOOTS_IRON, QBS_CH_UNEQUIP, &k, &b) == 1 && k == QBS_SND_GENERIC_A && b == QBS_SND_BEFORE_EQUIPPED, "step sound: Unequip on Iron");
      CHECK(qbs_step_sound(0, QBS_CH_EQUIP, &k, &b) == 0 && qbs_step_sound(3, QBS_CH_EQUIP, &k, &b) == 0, "step sound: an unknown pair has none");
      CHECK(QBS_SND_GENERIC_A != QBS_SND_GENERIC_B && QBS_SND_GENERIC_A != 12 && QBS_SND_GENERIC_B != 12 && QBS_SND_GENERIC_A != 22 && QBS_SND_GENERIC_B != 22, "step sound: boots kinds differ from each other and from mask 12 / Lens 22");
      /* the release: Iron worn (cur=1, worn) */
      CHECK(qbs_release_sound(QBS_REL_EQUIP, QBS_BOOTS_HOVER, QBS_BOOTS_IRON, 0, &k, &b) == QBS_RS_SOUND && k == QBS_SND_GENERIC_B && b == QBS_SND_BEFORE_UNEQUIPPED, "release sound: wearing Hover plays Hover's equip sound");
      CHECK(qbs_release_sound(QBS_REL_WEAR, QBS_BOOTS_IRON, QBS_BOOTS_IRON, 0, &k, &b) == QBS_RS_SOUND && k == QBS_SND_GENERIC_A && b == QBS_SND_BEFORE_UNEQUIPPED, "release sound: putting the slot's pair on plays its equip sound");
      CHECK(qbs_release_sound(QBS_REL_UNEQUIP_CUR, QBS_BOOTS_IRON, QBS_BOOTS_IRON, 0, &k, &b) == QBS_RS_SOUND && k == QBS_SND_GENERIC_A && b == QBS_SND_BEFORE_EQUIPPED, "release sound: taking the worn pair off plays its unequip sound");
      CHECK(qbs_release_sound(QBS_REL_UNEQUIP_CUR, QBS_BOOTS_HOVER, QBS_BOOTS_IRON, 0, &k, &b) == QBS_RS_SOUND && k == QBS_SND_GENERIC_A && b == QBS_SND_BEFORE_EQUIPPED, "release sound: taking off the worn pair plays the worn pair's sound, not the selected one's");
      CHECK(qbs_release_sound(QBS_REL_UNEQUIP_OTHER, QBS_BOOTS_HOVER, QBS_BOOTS_IRON, 0, &k, &b) == QBS_RS_SOUND && k == QBS_SND_GENERIC_B && b == QBS_SND_BEFORE_EQUIPPED, "release sound: selecting the other pair unworn plays the unequip sound");
      CHECK(qbs_release_sound(QBS_REL_NOTHING, QBS_BOOTS_IRON, QBS_BOOTS_IRON, 0, &k, &b) == QBS_RS_PLAIN, "release sound: no change = the plain close");
      CHECK(qbs_release_sound(QBS_REL_EQUIP, QBS_BOOTS_HOVER, QBS_BOOTS_IRON, 1, &k, &b) == QBS_RS_PLAIN && qbs_release_sound(QBS_REL_UNEQUIP_CUR, QBS_BOOTS_IRON, QBS_BOOTS_IRON, 1, &k, &b) == QBS_RS_PLAIN, "release sound: an A mark already sounded = the plain close");
      CHECK(qbs_release_sound(QBS_REL_EQUIP, 0, QBS_BOOTS_IRON, 0, &k, &b) == QBS_RS_PLAIN, "release sound: an unknown pair = the plain close"); }
    CHECK(qbs_slot_changed(1, 1, 2, 1) == 1 && qbs_slot_changed(1, 1, 1, 0) == 1 && qbs_slot_changed(1, 0, 2, 0) == 1 && qbs_slot_changed(1, 1, 1, 1) == 0 && qbs_slot_changed(1, 0, 1, 0) == 0, "slot changed: another pair or another worn state");
    CHECK(qbs_hop_hold(1000, 2000, 1) == 1 && qbs_hop_hold(0, 2000, 1) == 0 && qbs_hop_hold(1000, 2000, 0) == 0 && qbs_hop_hold(1000, 999, 1) == 0, "hop hold: pending, matching part, not before the close");
    CHECK(qbs_hop_hold(1000, 1000 + QBS_HOP_HOLD_NS, 1) == 1 && qbs_hop_hold(1000, 1001 + QBS_HOP_HOLD_NS, 1) == 0, "hop hold: at most 2 s old");
    CHECK(qbs_hop_step(0, 5, 1) == QBS_HOP_IDLE && qbs_hop_step(100, 99, 1) == QBS_HOP_WAIT && qbs_hop_step(100, 100, 1) == QBS_HOP_FIRE, "hop step: idle, wait, fire when due");
    CHECK(qbs_hop_step(100, 100, 0) == QBS_HOP_WAIT && qbs_hop_step(100, 100 + QBS_HOP_HOLD_NS, 0) == QBS_HOP_WAIT && qbs_hop_step(100, 101 + QBS_HOP_HOLD_NS, 1) == QBS_HOP_DROP, "hop step: waits for the guide, dropped when too late");
    CHECK(qbs_hop_delay_ns(1, 1) == 25000000LL && qbs_hop_delay_ns(2, 2) == 25000000LL, "hop delay: same pair 25 ms");
    CHECK(qbs_hop_delay_ns(1, 2) == 210000000LL && qbs_hop_delay_ns(2, 1) == 210000000LL, "hop delay: other pair 210 ms");
    CHECK(qbs_hop_delay_ns(0, 1) == 210000000LL, "hop delay: unknown current pair counts as other");
    CHECK(qbs_icon_pct(1) == 108 && qbs_icon_pct(2) == 108, "icon: Iron and Hover share 108%");
    CHECK(qbs_icon_dy(1) == 4.4f && qbs_icon_dy(2) == -0.3f, "icon: Iron up 4.4, Hover -0.3");
    CHECK(qbs_icon_pct(0) == qbs_icon_pct(1) && qbs_icon_dy(0) == qbs_icon_dy(1), "icon: unknown pair gets Iron's");

    printf(fails ? "\n%d FAILED\n" : "\nall input checks passed\n", fails);
    return fails != 0;
}
