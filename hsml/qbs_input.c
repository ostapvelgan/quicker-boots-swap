/* Based on Hyrule Masquerade (PixelSage, MIT) lichii/hm_input.c at b22cceb, names prefixed qbs_. Not wired in yet (slice 03 adapts it to D-pad Down). */
/* Hyrule Masquerade (Lichii) test 0.2 - D-pad Up opens the mask selector (the native Quick Select, opened as if R were
 * held); the game's own D-pad Up mask on/off is replaced by a Mask On/Off button inside the selector.
 *
 * Runs at main+0x36A358, where the game stores the frame's held-buttons word (`str w8, [x19, #0x114]`); the game then
 * derives pressed/released from it against the previous frame, so what this returns behaves exactly like a real press.
 *
 *   gameplay, D-pad Up pressed -> Up is hidden from the game (it no longer toggles the mask by itself)
 *   released before the hold time -> nothing
 *   held >= the hold time -> R is held for the game: its Quick Select opens (in mask mode); Up stays hidden
 *   release Up -> R released: the Quick Select closes; the aimed mask is equipped only if a stick moved while open
 *   B while open -> passed through (the game cancels); nothing is equipped
 *   Y while open (Square / X) -> Mask On/Off: R released; the Quick Select's close (Masquerade's assign handler) takes
 *       the current mask off, or puts it back on; Up stays hidden until released
 *   press while the gate is closed (menus, events, loading) -> Up passes through untouched for that whole press
 * Integer code only (built -mgeneral-regs-only): this runs mid-function, with the game's vector registers live. */
#include "qbs_input.h"

/* held: the game's new held word; now/hold in timer ticks; gate: 1 when a selector may open now */
uint32_t qbs_input_step(QbsInput *s, uint32_t held, uint64_t now, uint64_t hold, int gate) {
    const uint32_t up = held & QBS_UP;
    if (s->hide_y) {
        if (held & QBS_Y) held &= ~QBS_Y; else s->hide_y = 0;
    }
#ifdef QBS_QUICK_TOGGLE   /* an A that armed a tile stays hidden until it is released (A is a gameplay button) */
    if (s->hide_a) {
        if (held & QBS_A) held &= ~QBS_A; else s->hide_a = 0;
    }
#endif
    switch (s->phase) {
    case QBS_IDLE:
#ifdef QBS_QUICK_TOGGLE   /* the Lens armed by A: the game's own D-pad Up is replayed (after the drawer has closed) */
        if (s->tap_req) { s->tap_req = 0; s->phase = QBS_TOGGLE_SETTLE; s->frames = QBS_SETTLE_FRAMES; return held & ~QBS_UP & ~QBS_R & ~QBS_Y; }
#endif
        if (!up) return held;
        if (!gate) { s->phase = QBS_PASS; return held; }
        s->phase = QBS_PENDING; s->t0 = now;
        return held & ~QBS_UP;
    case QBS_PASS:
        if (!up) s->phase = QBS_IDLE;
        return held;
    case QBS_PENDING:
        if (!up) {
#ifdef QBS_QUICK_TOGGLE
            /* Quick Toggle: a press shorter than the hold time is the game's own D-pad Up, replayed as a tap of QBS_TAP_FRAMES
               (this frame is the first of them) */
            s->taps++; s->phase = QBS_TOGGLE_TAP; s->frames = QBS_TAP_FRAMES - 1; return held | QBS_UP;
#else
            s->phase = QBS_IDLE; s->taps++; return held;
#endif
        }
        if (now - s->t0 >= hold) {
            s->phase = QBS_OPEN; s->opens++; s->aimed = 0; s->equip_ok = 0;
#ifdef QBS_QUICK_TOGGLE
            s->a_old = (held & QBS_A) != 0; s->tap_req = 0;   /* an A already held is not a press in the drawer */
#endif
            return (held & ~QBS_UP) | QBS_R;
        }
        return held & ~QBS_UP;
    case QBS_OPEN:
        if (held & QBS_STICKS) s->aimed = 1;
#ifdef QBS_QUICK_TOGGLE
        if (!(held & QBS_A)) s->a_old = 0;
#endif
#ifdef QBS_QUICK_TOGGLE   /* Quick Toggle: a release always equips the focused mask (it starts on the one held), moved or not */
        if (!up) { s->phase = QBS_IDLE; s->equip_ok = 1; s->closes++; return held & ~QBS_UP & ~QBS_R; }
#else
        if (!up) { s->phase = QBS_IDLE; s->equip_ok = s->aimed; s->closes++; return held & ~QBS_UP & ~QBS_R; }
#endif
        if (held & QBS_B) { s->phase = QBS_CANCELLED; s->equip_ok = 0; s->cancels++; return (held & ~QBS_UP) | QBS_R; }
#ifdef QBS_QUICK_TOGGLE   /* a new A press marks a choice: counted (the module reads a_presses), hidden from the game until released; the drawer stays open */
        if ((held & QBS_A) && !s->a_old) {
            s->a_old = 1; s->hide_a = 1; s->a_presses++;
            return (held & ~QBS_UP & ~QBS_A) | QBS_R;
        }
#endif
#ifndef QBS_QUICK_TOGGLE   /* Quick Toggle: Y reaches the game (its Sort); Mask On/Off is the D-pad Up tap */
        if (held & QBS_Y) {   /* Mask On/Off: R released, the Quick Select closes, and its close does the toggle */
            s->phase = up ? QBS_DONE : QBS_IDLE; s->equip_ok = 0; s->hide_y = 1; s->toggle_req = 1; s->toggles++;
            return held & ~QBS_UP & ~QBS_R & ~QBS_Y;
        }
#endif
        return (held & ~QBS_UP) | QBS_R;
    case QBS_CANCELLED:
        if (!up) { s->phase = QBS_IDLE; return held & ~QBS_UP & ~QBS_R; }
        return (held & ~QBS_UP) | QBS_R;
    case QBS_TOGGLE_SETTLE:
        if (--s->frames == 0) { s->phase = QBS_TOGGLE_TAP; s->frames = QBS_TAP_FRAMES; }
        return held & ~QBS_UP & ~QBS_R & ~QBS_Y;
    case QBS_TOGGLE_TAP:
        if (--s->frames == 0) s->phase = up ? QBS_DONE : QBS_IDLE;
        return (held & ~QBS_R & ~QBS_Y) | QBS_UP;      /* the game's own D-pad Up: mask on / off */
    case QBS_DONE:
#ifdef QBS_QUICK_TOGGLE
        if (s->tap_req) { s->tap_req = 0; s->phase = QBS_TOGGLE_SETTLE; s->frames = QBS_SETTLE_FRAMES; return held & ~QBS_UP & ~QBS_R & ~QBS_Y; }
#endif
        if (!up) s->phase = QBS_IDLE;
        return held & ~QBS_UP & ~QBS_Y;               /* (the replayed tap is released; the player's hold stays hidden) */
    }
    s->phase = QBS_IDLE;
    return held;
}

#ifdef QBS_QUICK_TOGGLE
int qbs_up_not_new(const QbsInput *s, uint32_t held, uint32_t prev) {
    return s->phase == QBS_IDLE && (held & QBS_UP) && (prev & QBS_UP);
}
/* The drawer's tile order. type[0..n) is the By Type order (shop order). By Type (recent == 0), or By Recently Selected with no
   usable picks: out = type. Otherwise the picks (latest first, each once, only masks that are in type) come first, then the rest
   By Type. Returns n. out has room for n entries. */
int qbs_order_tiles(const uint8_t *type, int n, const uint8_t *picks, int npicks, int recent, uint8_t *out) {
    int k = 0;
    if (recent) {
        for (int i = 0; i < npicks; i++) {
            int in_list = 0, dup = 0;
            for (int j = 0; j < n; j++) if (type[j] == picks[i]) in_list = 1;
            for (int j = 0; j < k; j++) if (out[j] == picks[i]) dup = 1;
            if (in_list && !dup) out[k++] = picks[i];
        }
    }
    for (int j = 0; j < n; j++) {
        int used = 0;
        for (int i = 0; i < k; i++) if (out[i] == type[j]) used = 1;
        if (!used) out[k++] = type[j];
    }
    return k;
}
/* The drawer's By Type order: bit m of listed = mask m is listed (0..7 the shop masks in shop order, 8..10 the amiibo masks in slot order,
   11 the Lens of Truth); out = the amiibo masks (slot order), then the shop masks (shop order), then the Lens last.
   Returns the count (out has room for 12). */
int qbs_type_order(uint32_t listed, uint8_t *out) {
    int n = 0;
    for (int m = QBS_AMIIBO_FIRST; m < QBS_AMIIBO_FIRST + 3; m++) if (listed & (1u << m)) out[n++] = (uint8_t)m;
    for (int m = 0; m < QBS_AMIIBO_FIRST; m++) if (listed & (1u << m)) out[n++] = (uint8_t)m;
    if (listed & (1u << QBS_LENS)) out[n++] = (uint8_t)QBS_LENS;
    return n;
}
/* What a release on a drawer tile does. tile_lens = the tile is the Lens's; rec_lens = the head-item record already names the
   Lens (on or off). Lens tile, Lens already the record: nothing is called. Lens tile otherwise: arm it. A mask tile: the mask is
   equipped as before (which also takes the Lens off, the record being replaced). */
int qbs_release_action(int tile_lens, int rec_lens) {
    if (!tile_lens) return QBS_REL_MASK;
    return rec_lens ? QBS_REL_NOTHING : QBS_REL_ARM;
}
/* An arm is good when the record reads back as the Lens and the Lens is off (visible 0: armed, not worn). */
uint32_t qbs_lens_listed(int offered, int count) { return (offered && count >= 1) ? (1u << QBS_LENS) : 0u; }
int qbs_arm_ok(int rec_lens, int visible) { return rec_lens && !visible; }
/* What A does on a drawer tile (A arms: the item becomes the record and is not worn). tile_lens = the Lens's tile; rec_item = the head-item
   record already names this tile's item; on = it reads shown. A mask not the record: swap it in (a release's swap), hidden. The current
   mask on: toggle it off (it stays the record). The armed, hidden mask: nothing. The Lens not the record: arm it, then the game's own
   D-pad Up is replayed to switch it on. The Lens armed and off: the replayed tap only. The Lens on: nothing. */
int qbs_a_action(int tile_lens, int rec_item, int on) {
    if (!tile_lens) return !rec_item ? QBS_A_SWAP : on ? QBS_A_TOGGLE : QBS_A_NOTHING;
    return !rec_item ? QBS_A_ARM_TAP : on ? QBS_A_NOTHING : QBS_A_TAP;
}
/* The choice a tile offers before any A: the Lens on = Unequip, off or not current = Equip; a mask worn (current, shown) = Unequip, the armed,
   hidden mask (current, not shown) = Equip, any other mask = Unequip. */
int qbs_first_choice(int tile_lens, int is_current, int shown) {
    if (tile_lens) return is_current && shown ? QBS_CH_UNEQUIP : QBS_CH_EQUIP;
    return is_current && !shown ? QBS_CH_EQUIP : QBS_CH_UNEQUIP;
}
/* An A press on item: the marked item flips its choice; any other item is marked with its first choice. */
void qbs_a_step(int mark, int choice, int item, int first, int *new_mark, int *new_choice) {
    *new_mark = item;
    *new_choice = (mark == item) ? (choice == QBS_CH_EQUIP ? QBS_CH_UNEQUIP : QBS_CH_EQUIP) : first;
}
/* The release of D-pad Up with the cursor on item: only the marked item carries its choice out. Mask Equip is a plain release. */
int qbs_release_choice(int mark, int choice, int item) {
    if (mark < 0 || mark != item) return QBS_RC_PLAIN;
    if (item == QBS_LENS) return choice == QBS_CH_EQUIP ? QBS_RC_LENS_ON : QBS_RC_LENS_OFF;
    return choice == QBS_CH_EQUIP ? QBS_RC_PLAIN : QBS_RC_MASK_OFF;
}
#ifdef QBS_QUICK_TOGGLE
int qbs_release_final(int mark, int choice, int item, int cur) {
    const int rc = qbs_release_choice(mark, choice, item);
    if (rc == QBS_RC_PLAIN && mark != item && cur >= 0 && item == cur) return QBS_RC_NOTHING;
    return rc;
}
/* Who is worn / armed hidden once the release is carried out (-1 = nobody). */
int qbs_tile_look(int item, int cur, int shown, int mark, int choice, int cursor) {
    int worn = -1, hidden = -1;
    if (item < 0) return QBS_LOOK_NORMAL;
    if (cur >= 0) { if (shown) worn = cur; else hidden = cur; }
    if (cursor < 0) {   /* the view while open: the mark shows what A chose */
        if (mark >= 0) { if (choice == QBS_CH_EQUIP) { worn = mark; hidden = -1; } else { hidden = mark; worn = -1; } }
    } else {
        const int rc = qbs_release_final(mark, choice, cursor, cur);
        if (rc == QBS_RC_LENS_ON) { worn = QBS_LENS; hidden = -1; }
        else if (rc == QBS_RC_LENS_OFF || rc == QBS_RC_MASK_OFF) { hidden = cursor; worn = -1; }
        else if (rc == QBS_RC_PLAIN) {
            if (cursor == QBS_LENS && mark != cursor) { hidden = QBS_LENS; worn = -1; }   /* the Lens not on: a plain release arms it off */
            else { worn = cursor; hidden = -1; }
        }
    }
    return item == worn ? QBS_LOOK_BLUE : item == hidden ? QBS_LOOK_BROWN : QBS_LOOK_NORMAL;
}
#endif
/* The choice the label shows with the cursor on item: the marked item its choice, any other tile its first choice. */
int qbs_label_choice(int mark, int choice, int item, int first) { int m, c; if (mark < 0 || item < 0) return first; qbs_a_step(mark, choice, item, first, &m, &c); return c; }
/* Where the drawer opens: the tile whose mask is cur (the record's mask, or QBS_LENS), else -1 (the caller's other rules apply). */
int qbs_cursor_tile(int cur, const uint8_t *tile, int n) {
    if (cur < 0) return -1;
    for (int i = 0; i < n; i++) if (tile[i] == (uint8_t)cur) return i;
    return -1;
}
/* The drawer's plan. ent[j] / rec[j] = the builder's j-th entry and its record pointer (count of them), cap = the builder's capacity,
   spare = the free-list nodes available; real_ent / real_m = what the list filter saw held (entry, mask; nreal of them); extra = masks to
   list beyond the held ones (bits 0..10; the Lens, bit 11, comes only from a real entry); recent / picks = By Recently Selected. Each real entry is told by its entry or record, else by
   call order when counts match. Returns QBS_PLAN_OK with p filled, or the reason nothing should change (p untouched). */
int qbs_plan_tiles(const uint64_t *ent, const uint64_t *rec, uint32_t count, uint32_t cap, uint32_t spare,
                  const uint64_t *real_ent, const uint8_t *real_m, uint32_t nreal, uint32_t extra,
                  int recent, const uint8_t *picks, int npicks, QbsTilePlan *p) {
    if (count < 1 || count > QBS_NTILE) return QBS_PLAN_COUNT;
    uint32_t have = 0; int slot_of[QBS_NTILE] = {0};
    for (uint32_t j = 0; j < count; j++) {
        int m = -1;
        for (uint32_t k = 0; k < nreal; k++) if (real_ent[k] == ent[j] || (rec[j] && real_ent[k] == rec[j])) { m = real_m[k]; break; }
        if (m < 0 && count == nreal) m = real_m[j];
        if (m < 0 || m >= QBS_NTILE || (have >> m & 1)) return QBS_PLAN_UNKNOWN_ENTRY;
        slot_of[m] = (int)j; have |= 1u << m;
    }
    uint8_t type[QBS_NTILE], order[QBS_NTILE];
    int src = -1;   /* the first builder entry that is not the Lens: the clone source */
    for (uint32_t j = 0; j < count && src < 0; j++) if (!(have >> QBS_LENS & 1) || slot_of[QBS_LENS] != (int)j) src = (int)j;
    if (src < 0) extra = 0;   /* only the Lens is real: the real entries alone, no clones */
    int n = qbs_type_order(have | (extra & 0x7FFu), type);
    if (recent) qbs_order_tiles(type, n, picks, npicks, 1, order); else for (int i = 0; i < n; i++) order[i] = type[i];
    if ((uint32_t)n > cap) return QBS_PLAN_CAPACITY;
    if ((uint32_t)n < count) return QBS_PLAN_FEWER;
    if (spare < (uint32_t)n - count) return QBS_PLAN_SPARE;
    p->n = n; p->src = (int8_t)src;
    for (int i = 0; i < n; i++) { p->order[i] = order[i]; p->real[i] = (have >> order[i] & 1) ? (int8_t)slot_of[order[i]] : (int8_t)-1; }
    return QBS_PLAN_OK;
}
/* The amiibo masks the drawer lists: every one held, plus every one the game has marked obtained (IsGet); bits 8..10 only. */
uint32_t qbs_amiibo_listed(uint32_t held, uint32_t obtained) { return (held | obtained) & QBS_AMIIBO_BITS; }
/* The amiibo masks to take out of the pouch after picking mask `pick`: only for an amiibo pick, every other amiibo mask that is
   held AND obtained (a held one the game has not marked obtained is never taken out; shop masks are never in this set). */
uint32_t qbs_amiibo_returns(int pick, uint32_t held, uint32_t obtained) {
    if (pick < QBS_AMIIBO_FIRST || pick > QBS_AMIIBO_FIRST + 2) return 0;
    return held & obtained & QBS_AMIIBO_BITS & ~(1u << pick);
}
/* The shortcut screen's prompt (right stick + A, "Select / Equip" or "Select / Unequip"). All decisions are pure; the module reads and writes guest memory. */
/* A write goes only to a layout proven to belong to the screen: its outer layout was just read from a freshly opened screen, or was
   the one recorded for this very screen. */
/* the prompt's game calls (round 2): the layout is the one the game's open method passed after this open's list build ("fresh"), read now */
int qbs_prompt_may_apply(uint64_t outer, int fresh, int drawer, int open_match) { return outer && fresh && drawer && open_match; }
int qbs_prompt_may_keep(uint64_t outer, int fresh, int same_screen, int same_outer, int drawer, int applied, int open_match) { return outer && fresh && same_screen && same_outer && drawer && applied && open_match; }
int qbs_prompt_may_restore(uint64_t outer, int fresh, int same_screen, int same_outer, int written) { return outer && fresh && same_screen && same_outer && written; }
/* A text the game keeps must not live in scratch memory: [lo, hi) is the scratch window. */
int qbs_text_outside(uint64_t text, uint64_t lo, uint64_t hi) { return text >= 0x10000 && (text < lo || text >= hi); }
/* One decision for what the prompt shows: the icon box must be readable at all; the label is added to only when it is readable and its
   text is 1..QBS_PR_TEXT_MAX bytes; otherwise the right stick alone is shown and the label is left as the game has it. */
int qbs_prompt_mode(int icon_box, int label_readable, uint32_t label_len) {
    if (!icon_box) return QBS_PR_NONE;
    return label_readable && label_len > 0 && label_len <= QBS_PR_TEXT_MAX ? QBS_PR_BOTH : QBS_PR_STICK;
}
/* the icon box's text: U+E055 (right stick) and, for both, U+E040 (A) */
int qbs_prompt_icons(int mode, uint8_t *out) {
    static const uint8_t b[6] = { 0xEE, 0x81, 0x95, 0xEE, 0x81, 0x80 };
    const int n = mode == QBS_PR_BOTH ? 6 : mode == QBS_PR_STICK ? 3 : 0;
    for (int i = 0; i < n; i++) out[i] = b[i];
    return n;
}
/* the label's tail: " / Equip" or " / Unequip" and two plain spaces (the game's own gap before the icon); English in every language */
int qbs_prompt_tail(int choice, uint8_t *out) {
    const char *t = choice == QBS_CH_UNEQUIP ? " / Unequip  " : " / Equip  ";
    int n = 0;
    while (t[n]) { out[n] = (uint8_t)t[n]; n++; }
    return n;
}
/* the game's label bytes, then the tail, then a zero; nothing is written when the text is empty, over the limit, or the buffer is short */
int qbs_prompt_label(const uint8_t *game, uint32_t len, uint8_t *out, uint32_t cap, int choice) {
    uint8_t tail[16];
    if (len == 0 || len > QBS_PR_TEXT_MAX) return -1;
    const uint32_t tn = (uint32_t)qbs_prompt_tail(choice, tail);
    if (len + tn + 1 > cap) return -1;
    for (uint32_t i = 0; i < len; i++) out[i] = game[i];
    for (uint32_t i = 0; i < tn; i++) out[len + i] = tail[i];
    out[len + tn] = 0;
    return (int)(len + tn);
}
/* The caption refresh the game makes right after the open's set-selection passes its own index; at an open the first caption names the
   tile the drawer opens on (open_tile, -1 = none known); any other refresh keeps the index it was given. */
int qbs_caption_tile(int sel, int open_site, int open_tile, int n) { return open_site && open_tile >= 0 && open_tile < n ? open_tile : sel; }
/* A box holds our text when its pointer and byte length are the ones we set. */
int qbs_prompt_holds(uint64_t ptr, uint32_t len, uint64_t want_ptr, uint32_t want_len) { return want_ptr && ptr == want_ptr && len == want_len; }
/* Set again when the prompt is shown and a box we wrote lost our text (with the stick alone only the icon box is ours). */
int qbs_prompt_stale(int mode, int icon_ours, int label_ours) { return mode != QBS_PR_NONE && !(icon_ours && (mode == QBS_PR_STICK || label_ours)); }
/* After a restore: the layout's own icon is the left stick. */
int qbs_prompt_restored(uint32_t cp) { return cp == 0xE054; }
/* Hide the prompt (as Sync does) when we put the icon back and it is still not confirmed, or when a set failed to read back. */
int qbs_prompt_hide(int touched, uint32_t cp) { return touched && !qbs_prompt_restored(cp); }
#endif
#if defined(QBS_QUICK_TOGGLE) || defined(HHS_RUNTIME)
/* The Happy Mask Shop's own schedule for the eight shop masks (shop-rule.md). step = the quest step index (0 NotReady, 1 Ready, 4 Step01,
   8 Step03, 12 Step05, 16 Step07, 18 Complete), -1 unknown; flags = QBS_SHOP_*; owed = the Int 3472691999 (a shelf index), -1 none read;
   held = the masks held now (bit per mask, masks[] order: Keaton, Skull, Spooky, Bunny, Goron, Zora, Gerudo, Truth).
   Returns the masks to list: every held one, plus each unlocked one whose shelf index is not the owed one. */
uint32_t qbs_shop_listed(int step, uint32_t flags, int32_t owed, uint32_t held) {
    static const uint8_t shelf[8] = { 1, 3, 0, 2, 5, 4, 6, 7 };       /* shelf index of each mask */
    static const uint8_t from[8] = { 0, 4, 8, 12, 16, 16, 16, 16 };   /* first quest step of Skull, Spooky, Bunny, then the other four */
    uint32_t out = held & 0xFFu;
    for (int m = 0; m < 8; m++) {
        int open;
        if (m == 0) open = (flags & QBS_SHOP_KEATON_OPEN) != 0;
        else open = step >= from[m];
        if (m == 7 && (flags & QBS_SHOP_TRUTH_DEMO)) open = 0;
        if (open && owed != (int32_t)shelf[m]) out |= 1u << m;
    }
    return out;
}
#endif

#if defined(QBS_QUICK_TOGGLE) || defined(HHS_RUNTIME)   /* the HSML builds (both variants); the Lichii build has no close-sound hook */
/* The close sound (see qbs_input.h): the same rule as Hyrule Armory Sync's drawer. */
int qbs_close_changed(int before_item, int before_shown, int after_item, int after_shown, int tap_asked) {
    return tap_asked || before_item != after_item || (before_shown != 0) != (after_shown != 0);
}
uint32_t qbs_close_local(int changed, uint32_t local, uint32_t w20) { return changed ? (local != w20 ? local : w20 ^ 1u) : w20; }
#endif

#ifdef QBS_QUICK_TOGGLE
QbsRelSound qbs_release_sound(int rc, int item, int a_is_item, int changed) {
    QbsRelSound r = { QBS_RS_DOUBLE, 0, 0 };
    if (!changed || a_is_item) { r.act = QBS_RS_PLAIN; return r; }
    if (rc == QBS_RC_NOTHING || item < 0) return r;
    r.act = QBS_RS_SOUND;
    r.kind = item == QBS_LENS ? QBS_SND_LENS : QBS_SND_MASK;
    r.before = (rc == QBS_RC_MASK_OFF || rc == QBS_RC_LENS_OFF || (rc == QBS_RC_PLAIN && item == QBS_LENS)) ? 2 : 1;
    return r;
}
int qbs_prompt_lens_label(const uint8_t *game, uint32_t len, uint8_t *out, uint32_t cap) {
    static const uint8_t head[] = " / Equip ", on[9] = { 0x0e, 0, 0, 3, 0, 2, 0, 3, 0 }, off[9] = { 0x0e, 0, 0, 3, 0, 2, 0, 0xff, 0xff }, mid[] = "Consumes magic.";
    const uint32_t hn = sizeof head - 1, mn = sizeof mid - 1, total = len + hn + 9 + mn + 9 + 2;
    if (!game || !out || len == 0 || len > QBS_PR_TEXT_MAX || total + 1 > cap) return -1;
    uint32_t k = 0, i;
    for (i = 0; i < len; i++) out[k + i] = game[i];
    k += len;
    for (i = 0; i < hn; i++) out[k + i] = head[i];
    k += hn;
    for (i = 0; i < 9; i++) out[k + i] = on[i];
    k += 9;
    for (i = 0; i < mn; i++) out[k + i] = mid[i];
    k += mn;
    for (i = 0; i < 9; i++) out[k + i] = off[i];
    k += 9;
    out[k++] = ' '; out[k++] = ' '; out[k] = 0;
    return (int)k;
}
int qbs_hop_hold(int64_t pending_ns, int64_t now_ns, int item_match) {
    return pending_ns != 0 && item_match && now_ns >= pending_ns && now_ns - pending_ns <= QBS_HOP_HOLD_NS;
}
int qbs_hop_step(int64_t due_ns, int64_t now_ns, int back) {
    if (!due_ns) return QBS_HOP_IDLE;
    if (now_ns < due_ns) return QBS_HOP_WAIT;
    if (now_ns - due_ns > QBS_HOP_HOLD_NS) return QBS_HOP_DROP;
    return back ? QBS_HOP_FIRE : QBS_HOP_WAIT;
}
#endif
