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
 *   A and Y while open -> hidden (they do nothing)
 *   press while the gate is closed (menus, events, loading, child) -> Down passes through untouched for that whole press
 * Integer code only (built -mgeneral-regs-only): this runs mid-function, with the game's vector registers live. */
#include "qbs_input.h"

/* A and Y stay hidden while the drawer is up, and after it until released */
static uint32_t qbs_strip(QbsInput *s, uint32_t held) {
    if (held & QBS_A) s->hide_a = 1;
    if (held & QBS_Y) s->hide_y = 1;
    return held & ~(QBS_A | QBS_Y);
}

uint32_t qbs_input_step(QbsInput *s, uint32_t held, uint64_t now, uint64_t hold, int gate) {
    const uint32_t down = held & QBS_DOWN;
    if (s->hide_y) { if (held & QBS_Y) held &= ~QBS_Y; else s->hide_y = 0; }
    if (s->hide_a) { if (held & QBS_A) held &= ~QBS_A; else s->hide_a = 0; }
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
            return (qbs_strip(s, held) & ~QBS_DOWN) | QBS_R;
        }
        return held & ~QBS_DOWN;
    case QBS_OPEN:
        held = qbs_strip(s, held);
        if (!down) { s->phase = QBS_IDLE; s->equip_ok = 1; s->closes++; return held & ~QBS_DOWN & ~QBS_R; }
        if (held & QBS_B) { s->phase = QBS_CANCELLED; s->equip_ok = 0; s->cancels++; return (held & ~QBS_DOWN) | QBS_R; }
        return (held & ~QBS_DOWN) | QBS_R;
    case QBS_CANCELLED:
        held = qbs_strip(s, held);
        if (!down) { s->phase = QBS_IDLE; return held & ~QBS_DOWN & ~QBS_R; }
        return (held & ~QBS_DOWN) | QBS_R;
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
