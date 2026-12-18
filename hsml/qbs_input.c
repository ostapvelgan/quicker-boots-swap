/* Quicker Boots Swap: the D-pad Down state machine. Based on Hyrule Masquerade (PixelSage, MIT) lichii/hm_input.c at b22cceb (names
 * prefixed qbs_, its Quick Toggle behaviour, D-pad Down instead of Up).
 *
 * Runs after the game's controller update (main+0x36A220), where the frame's held-buttons word is in the controller; the game derives
 * pressed/released from it against the previous frame, so what this returns behaves exactly like a real press.
 *
 *   gameplay, D-pad Down pressed -> Down is hidden from the game for now
 *   released before the hold time -> the game's own tap is replayed (QBS_TAP_FRAMES frames of Down): its normal boots toggle
 *   held >= the hold time -> R is held for the game: its equipment drawer opens; Down stays hidden
 *   release Down -> R released: the drawer closes; the aimed pair is worn (the module checks the pair)
 *   B while open -> passed through (the game cancels); nothing is changed
 *   a new A press and Y while open -> hidden from the game (A marks the tile: see qbs_hsml.c); an A held at the open reaches the game
 *   tap_req (Unequip of the worn pair) -> after the drawer is closed and a short settle, the game's own Down tap is replayed
 *   press while the gate is closed (menus, events, loading, child) -> Down passes through untouched for that whole press
 * Integer code only (built -mgeneral-regs-only): this runs mid-function, with the game's vector registers live. */
#include "qbs_input.h"

/* Y stays hidden while the drawer is up, and after it until released (A is handled by its press: see QBS_OPEN) */
static uint32_t qbs_strip_y(QbsInput *s, uint32_t held) {
    if (held & QBS_Y) s->hide_y = 1;
    return held & ~QBS_Y;
}
/* a new A press (A held now, not in the previous update): counted for the drawer when count, hidden until released */
static uint32_t qbs_a_edge(QbsInput *s, uint32_t raw, uint32_t held, int count) {
    if (!(raw & QBS_A)) { s->a_old = 0; return held; }
    if (s->a_old) return held;
    s->a_old = 1; s->hide_a = 1;
    if (count) s->a_presses++;
    return held & ~QBS_A;
}

uint32_t qbs_input_step(QbsInput *s, uint32_t held, uint64_t now, uint64_t hold, int gate) {
    const uint32_t down = held & QBS_DOWN, raw_a = held & QBS_A;
    if (s->hide_y) { if (held & QBS_Y) held &= ~QBS_Y; else s->hide_y = 0; }
    if (s->hide_a) { if (held & QBS_A) held &= ~QBS_A; else s->hide_a = 0; }
    if (s->phase == QBS_IDLE && s->tap_req) {   /* the module's request: the game's own Down tap, once the gameplay gate is up (the close animation ignores it), after a short settle */
        if (gate) {
            s->tap_req = 0; s->tap_wait = 0; s->phase = QBS_SETTLE; s->frames = QBS_SETTLE_FRAMES;
            return held & ~QBS_DOWN;
        }
        if (++s->tap_wait > QBS_TAP_WAIT_FRAMES) { s->tap_req = 0; s->tap_wait = 0; s->giveups++; }
    }
    switch (s->phase) {
    case QBS_IDLE:
        if (!down) return held;
        if (!gate) { s->phase = QBS_PASS; return held; }
        s->phase = QBS_PENDING; s->t0 = now;
        return held & ~QBS_DOWN;
    case QBS_PASS:
        if (!down) s->phase = QBS_IDLE;
        return held;
    case QBS_PENDING:
        if (!down) {   /* a press shorter than the hold time is the game's own tap, replayed (this frame is the first of them) */
            s->taps++; s->phase = QBS_TAP; s->frames = QBS_TAP_FRAMES - 1; return held | QBS_DOWN;
        }
        if (now - s->t0 >= hold) {
            s->phase = QBS_OPEN; s->opens++; s->equip_ok = 0;
            s->a_old = raw_a ? 1 : 0; s->tap_req = 0;   /* an A already held at the open is not a press of the drawer's: it reaches the game */
            return (qbs_strip_y(s, held) & ~QBS_DOWN) | QBS_R;
        }
        return held & ~QBS_DOWN;
    case QBS_OPEN:
        held = qbs_a_edge(s, raw_a, qbs_strip_y(s, held), 1);
        if (!down) { s->phase = QBS_IDLE; s->equip_ok = 1; s->closes++; return held & ~QBS_DOWN & ~QBS_R; }
        if (held & QBS_B) { s->phase = QBS_CANCELLED; s->equip_ok = 0; s->cancels++; return (held & ~QBS_DOWN) | QBS_R; }
        return (held & ~QBS_DOWN) | QBS_R;
    case QBS_CANCELLED:
        held = qbs_a_edge(s, raw_a, qbs_strip_y(s, held), 0);
        if (!down) { s->phase = QBS_IDLE; return held & ~QBS_DOWN & ~QBS_R; }
        return (held & ~QBS_DOWN) | QBS_R;
    case QBS_SETTLE:
        if (--s->frames == 0) { s->phase = QBS_TAP; s->frames = QBS_TAP_FRAMES; s->rtaps++; }
        return held & ~QBS_DOWN;
    case QBS_TAP:
        if (--s->frames == 0) s->phase = down ? QBS_DONE : QBS_IDLE;
        return held | QBS_DOWN;                          /* the game's own D-pad Down */
    case QBS_DONE:
        if (!down) s->phase = QBS_IDLE;
        return held & ~QBS_DOWN;                         /* (the replayed tap is released; the player's hold stays hidden) */
    }
    s->phase = QBS_IDLE;
    return held;
}

int qbs_down_not_new(const QbsInput *s, uint32_t held, uint32_t prev) {
    return s->phase == QBS_IDLE && (held & QBS_DOWN) && (prev & QBS_DOWN);
}

int qbs_plan_boots(int iron_count, int hover_count, uint8_t *out) {
    int n = 0;
    if (iron_count >= 1) out[n++] = QBS_BOOTS_IRON;
    if (hover_count >= 1) out[n++] = QBS_BOOTS_HOVER;
    return n;
}
int qbs_cursor_tile(int cur, const uint8_t *tile, int n) {
    for (int i = 0; i < n; i++) if (cur && tile[i] == cur) return i;
    return 0;
}
int qbs_caption_tile(int sel, int open_site, int open_tile, int n) {
    return open_site && open_tile >= 0 && open_tile < n ? open_tile : sel;
}
int qbs_release_item(int sel, const uint8_t *tile, int n, int fallback) {
    return sel >= 0 && sel < n && tile[sel] > 0 ? tile[sel] : fallback;
}
int qbs_release_outcome(int equip_ok, int item, int cur) {
    if (!equip_ok || item <= 0) return QBS_REL_NOTHING;
    return item == cur ? QBS_REL_NOTHING : QBS_REL_EQUIP;
}
int qbs_open_gate(int adult, int gameplay, uint32_t owned) {
    return adult == 1 && gameplay && (owned & 3u) != 0;
}

int qbs_age_arg(int latch) { return latch == 0 ? 0 : 1; }

int qbs_age_rearm(int latch, int gate_was, int gate_now) { return (!gate_was && gate_now) ? -1 : latch; }
int qbs_guard_ok(uint32_t held, int other_open) { return !other_open && !(held & (QBS_R | QBS_UP)); }

int qbs_pane_hide(int visible_now) { return visible_now ? 1 : 0; }
int qbs_pane_restore(int we_hid, int visible_now) { return we_hid && !visible_now; }

int qbs_prompt_due(int open, int mine, int fresh, int have_screen, uint32_t sc_opens, uint32_t opens, uint32_t applied) {
    return open && mine && fresh && have_screen && sc_opens == opens && applied != opens;
}
int qbs_prompt_keep_due(int open, int mine, int fresh, int applied_this_open, int same_layout) {
    return open && mine && fresh && applied_this_open && same_layout;
}
int qbs_sort_restore_due(int written, int mine, int outer_ok, int same_layout) {
    return written && !mine && outer_ok && same_layout;
}
int qbs_scale_stale(float x, float y, float want) {
    const float dx = x - want, dy = y - want;
    return dx > 0.001f || dx < -0.001f || dy > 0.001f || dy < -0.001f;
}

/* Masquerade's hm_first_choice: only the selected, unworn pair offers Equip; the worn pair, an unreadable state and any other pair offer Unequip (a plain release already equips another pair) */
int qbs_first_choice(int is_current, int worn) { return is_current && worn == 0 ? QBS_CH_EQUIP : QBS_CH_UNEQUIP; }
void qbs_a_step(int mark, int choice, int item, int first, int *new_mark, int *new_choice) {
    *new_mark = item;
    *new_choice = mark == item ? (choice == QBS_CH_EQUIP ? QBS_CH_UNEQUIP : QBS_CH_EQUIP) : first;
}
int qbs_label_choice(int mark, int choice, int item, int first) { int m, c; if (mark < 0 || item < 0) return first; qbs_a_step(mark, choice, item, first, &m, &c); return c; }
int qbs_release_final(int equip_ok, int mark, int choice, int item, int cur, int worn) {
    if (!equip_ok || item <= 0) return QBS_REL_NOTHING;
    if (mark == item) {
        if (choice == QBS_CH_UNEQUIP) return item == cur ? (worn == 0 ? QBS_REL_NOTHING : QBS_REL_UNEQUIP_CUR) : QBS_REL_UNEQUIP_OTHER;
        if (item == cur) return worn == 0 ? QBS_REL_WEAR : QBS_REL_NOTHING;
        return QBS_REL_EQUIP;
    }
    return item == cur ? QBS_REL_NOTHING : QBS_REL_EQUIP;
}
void qbs_release_result(int outcome, int item, int cur, int worn, int *pair, int *worn_after) {
    switch (outcome) {
    case QBS_REL_EQUIP: case QBS_REL_WEAR: *pair = item; *worn_after = 1; return;
    case QBS_REL_UNEQUIP_CUR: case QBS_REL_UNEQUIP_OTHER: *pair = item; *worn_after = 0; return;
    }
    *pair = cur; *worn_after = worn;
}
int qbs_need_tap(int want_worn, int flag) { return (flag == 0 || flag == 1) && flag != want_worn; }
int qbs_release_steps(int outcome) {
    switch (outcome) {
    case QBS_REL_EQUIP: return QBS_STEP_SELECT;
    case QBS_REL_UNEQUIP_OTHER: return QBS_STEP_SELECT | QBS_STEP_TAKEOFF;
    }
    return 0;
}
int qbs_takeoff_now(int outcome, int flag) { return (qbs_release_steps(outcome) & QBS_STEP_TAKEOFF) && flag == 1; }
int qbs_look_open(int item, int cur, int worn, int mark, int choice) {
    int w = -1, h = -1;
    if (cur > 0) { if (worn == 1) w = cur; else h = cur; }
    if (mark > 0) { if (choice == QBS_CH_EQUIP) { w = mark; h = -1; } else { h = mark; w = -1; } }
    if (item > 0 && item == w) return QBS_LOOK_BLUE;
    if (item > 0 && item == h) return QBS_LOOK_BROWN;
    return QBS_LOOK_NORMAL;
}
int qbs_look_close(int item, int pair, int worn_after) { return qbs_look_open(item, pair, worn_after, -1, QBS_CH_EQUIP); }

int qbs_prompt_label(const uint8_t *game, uint32_t len, int choice, uint8_t *out, uint32_t cap) {
    const char *t = choice == QBS_CH_UNEQUIP ? " / Unequip  " : " / Equip  ";
    uint32_t tn = 0;
    while (t[tn]) tn++;
    if (len == 0 || len > QBS_PR_TEXT_MAX || len + tn + 1 > cap) return -1;
    for (uint32_t i = 0; i < len; i++) out[i] = game[i];
    for (uint32_t i = 0; i < tn; i++) out[len + i] = (uint8_t)t[i];
    out[len + tn] = 0;
    return (int)(len + tn);
}
int qbs_box_holds(uint64_t ptr, uint32_t len, uint64_t want_ptr, uint32_t want_len) { return want_ptr && ptr == want_ptr && len == want_len; }
int qbs_text_outside(uint64_t text, uint64_t lo, uint64_t hi) { return text >= 0x10000 && (text < lo || text >= hi); }

int qbs_poll_decide(int want, int flag, uint64_t elapsed_ms, uint64_t limit_ms, int cancel) {
    if (cancel) return QBS_POLL_CANCEL;
    if (flag == want) return QBS_POLL_DONE;
    if (elapsed_ms > limit_ms) return QBS_POLL_TIMEOUT;
    if (flag != 0 && flag != 1) return QBS_POLL_WAIT;
    return QBS_POLL_REPLAY;
}
int qbs_poll_cancel(uint32_t phase, int other_open, uint32_t gate_low_frames, int replayed, int age_a, int age_b) {
    if (phase == QBS_PASS || phase == QBS_PENDING || phase == QBS_OPEN || phase == QBS_CANCELLED) return 1;
    if (other_open) return 1;
    if (replayed && gate_low_frames > QBS_SETTLE_FRAMES) return 1;
    if (age_a >= 0 && age_b >= 0 && age_a != age_b) return 1;
    return 0;
}

/* ---- the Equipment sounds and the HUD bounce (slice 05) ---- */
int qbs_sound_kind(int pair) { return pair == QBS_BOOTS_IRON ? QBS_SND_GENERIC_A : pair == QBS_BOOTS_HOVER ? QBS_SND_GENERIC_B : 0; }
int qbs_step_sound(int pair, int choice, int *kind, int *before) {
    const int k = qbs_sound_kind(pair);
    if (!k) return 0;
    *kind = k; *before = choice == QBS_CH_UNEQUIP ? QBS_SND_BEFORE_EQUIPPED : QBS_SND_BEFORE_UNEQUIPPED;
    return 1;
}
int qbs_release_sound(int outcome, int item, int cur, int a_done, int *kind, int *before) {
    if (outcome == QBS_REL_NOTHING || a_done) return QBS_RS_PLAIN;
    switch (outcome) {
    case QBS_REL_EQUIP: case QBS_REL_WEAR:
        return qbs_step_sound(item, QBS_CH_EQUIP, kind, before) ? QBS_RS_SOUND : QBS_RS_PLAIN;
    case QBS_REL_UNEQUIP_CUR: case QBS_REL_UNEQUIP_OTHER:
        return qbs_step_sound(outcome == QBS_REL_UNEQUIP_CUR ? cur : item, QBS_CH_UNEQUIP, kind, before) ? QBS_RS_SOUND : QBS_RS_PLAIN;
    }
    return QBS_RS_PLAIN;
}
int qbs_slot_changed(int cur, int worn, int fin_pair, int fin_worn) { return cur != fin_pair || (worn != 0) != (fin_worn != 0); }
int64_t qbs_hop_delay_ns(int cur, int fin_pair) { return cur && cur == fin_pair ? QBS_HOP_DELAY_SAME_NS : QBS_HOP_DELAY_OTHER_NS; }
/* Measured by the lead on the 88% build (1440p recording, selected tile 395 zoomed px inside): Hover body 260 wide, bottom 55 above the tile's bottom; Iron body 275 wide.
   Wanted: a margin of ~8 raw px under the shoe and at its sides. Factors over 88%: Hover x1.40 -> 123, Iron x1.19 -> 105. The Y shifts (up, +Y assumed) are the lead's
   9 and 4 raw px at the selected size, times 0.68 layout units per raw px (1440p/1080 layout, selected tile 1.11x): 6.1 and 2.7. The ratio is an estimate, not proven. */
int qbs_icon_pct(int pair) { /* round 4: both pairs share one scale (Hover at 123% looked too big) */  (void)pair; return 108; }
float qbs_icon_dy(int pair) { return pair == 2 ? -0.3f : 4.4f; }
int qbs_hop_hold(int64_t pending_ns, int64_t now_ns, int part_match) {
    return pending_ns != 0 && part_match && now_ns >= pending_ns && now_ns - pending_ns <= QBS_HOP_HOLD_NS;
}
int qbs_hop_step(int64_t due_ns, int64_t now_ns, int back) {
    if (!due_ns) return QBS_HOP_IDLE;
    if (now_ns < due_ns) return QBS_HOP_WAIT;
    if (now_ns - due_ns > QBS_HOP_HOLD_NS) return QBS_HOP_DROP;
    return back ? QBS_HOP_FIRE : QBS_HOP_WAIT;
}
