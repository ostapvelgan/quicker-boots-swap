/* Quicker Boots Swap 1.0.1 (HSML edition): as adult Link, hold D-pad Down (200 ms) and the game's own Quick Select opens as a drawer with the boots pairs
   you own (Iron, Hover); a tap stays the game's own toggle. Release on the other pair wears it; a plain release on the current pair changes nothing;
   A marks Equip / Unequip (the release carries it out), B cancels, Y does nothing. Child Link, menus, events and other open drawers keep the game's D-pad Down.
   The hooks and the way the drawer is borrowed are taken from Hyrule Masquerade (PixelSage, MIT) at b22cceb (its mask drawer), with the list
   filter, open check and assignment turned to the two boots pairs. Names are prefixed qbs_. Log lines start with [quicker-boots-swap].
   A hook acts only while the open drawer is ours (boots_mode); every other drawer (R, Masquerade's, Sync's) goes straight to the game's own call. */
#include "hhs.h"
#include "qbs_input.h"
#include <stdio.h>
#include <string.h>

void f_8038a220(Ctx *c);   /* the controller update */
void f_833ab4c0(Ctx *c);   /* the UI manager update's callee */
void f_80a8f730(Ctx *c);   /* the list builder's container getter */
void f_80a8ef20(Ctx *c);   /* the entry getter */
void f_805b6af0(Ctx *c);   /* the list filter */
void f_80a8f690(Ctx *c);   /* the screen's array getter */
void f_81231c00(Ctx *c);   /* the shortcut assignment */
void f_80a95ef0(Ctx *c);   /* the slot setup (icon) */
void f_8022fd90(Ctx *c);   /* GameData GetBool (the sort setting) */
void f_83794350(Ctx *c);   /* the slide's set-selection */
void f_8331efa0(Ctx *c);   /* the Quick Select open check */
void f_80a8e0d0(Ctx *c);   /* the list builder (kind) */
void f_833e8f50(Ctx *c);   /* the name label refresh (x0 = the screen, x1 = the tile index) */
void f_833e9270(Ctx *c);   /* the stock grid update */
void f_833dce60(Ctx *c);   /* the tile state setter */
void f_833dcf90(Ctx *c);   /* the tile Assign animation */
void f_80228350(Ctx *c);   /* the sort panes setup in the shortcut screen's open method */

#define RA(off) (HHS_MAIN + (uint64_t)(off))
enum {
    OWNED_COUNT = 0x5963E0, EQUIP_NAME = 0xA7ACD0, EQUIP_EVENT = 0x33AC230, ICON_REQUEST = 0xA73920, EQUIP_ARRAY = 0xA6F790,
    SET_VISIBLE = 0x20AEA0, READ_EQUIPPED = 0xA7A860, MASK_VISIBLE = 0x2D04A0, GAME_DATA_CELL = 0x4C7E180, POUCH_STRUCT = 0x3BC0,
    POUCH_CELL = 0x4C7E0D0, SET_FRAME = 0x2D2D90, OPEN_SETTER = 0x834960, GRID_FIND_PANE = 0x43E1E0, PANE_SET_TEXT = 0x439520,
    TEXT_FROM_LABEL = 0xA6B060, SET_TRANSLATE = 0x20A3E0, SET_SCALE = 0xB29B20, TEXT_MANAGER_CELL = 0x4E982E0, TEXT_INIT = 0xA66F70,
    TILE_ASSIGN_PLAY = 0x33BCF90, SOUND_POST = 0xAA65D0, SET_USING = 0x33BACF0, GRID_SLOT_AT = 0x1505A40, TILE_AT = 0x377BEB0, WEAR_SETTER = 0x33A7760
};
#define TILE_PATTERN 0x58   /* a tile's icon pattern animation */
#define HOLD_NS 200000000ULL
/* the boots icons sit inside the tile frame as Hyrule Masquerade's mask icons do (its ICON_SCALE / ICON_X / ICON_Y at b22cceb, the same tile layout) */
#define ICON_SCALE 0.62379748f
#define ICON_X 6.5143161f
/* the icon's size and Y offset are per pair (qbs_icon_pct / qbs_icon_dy in qbs_input.c, host-checked); ICON_Y is the base translate, as Masquerade's */
#define ICON_Y0 (-5.4285407f)

static QbsInput input = { 0 };
static volatile LONG open_tile = -1, cap_logged;   /* the tile the cursor starts on this open; whether this open's caption line was logged */
static volatile uint64_t opener_seen;   /* hos_now_ns() of the last opening button of another drawer on any pad */
static volatile LONG age_latch = -1, other_open, rearm_logs;   /* the last age the list filter was given: 1 adult, 0 child, -1 not seen yet */
static volatile LONG boots_mode, gate_open, owned_bits, tile_count, icon_idx1, build_kind, logs, tap_logs, fail_logged, icon_logs, sel_logs, sort_logs, pr_kept_logs;
static volatile uint64_t boots_screen, dn_ctl, sc_screen, sc_fresh, sc_opens, pr_outer, pr_written, pr_wait, styled[16], pr_applied, hid_outer, we_hid_guide, we_hid_sort, sp_outer, sp_screen, sp_fresh, sp_opens;
static uint8_t tile_pair[8];
static uint64_t pr_guide_pane, pr_lbl_guide, pr_buf, pr_icon_pane, pr_guide1_pane, pr_file, pr_lbl_icon, pr_sortwin, g_ready;
static const char *const boots_lit[3] = { 0, "Armor_Adult_HeavyBoot", "Armor_Adult_HoverBoot" };

static int plausible(uint64_t p) { return p >= 0x10000 && !(p & 7); }
static void qlog(const char *fmt, const char *s) {   /* capped; host strings only through %s */
    if (InterlockedIncrement(&logs) > 80) return;
    hos_log(fmt, s);
}
static int guest_str_is(uint64_t str, const char *n) {
    int i = 0;
    for (; n[i]; i++) if ((char)hhs_u8(str + i) != n[i]) return 0;
    return !hhs_u8(str + i);
}
static int boots_name(uint64_t str) {   /* 1 Iron, 2 Hover, 0 anything else */
    if (str < 0x10000) return 0;
    if (guest_str_is(str, boots_lit[1])) return 1;
    if (guest_str_is(str, boots_lit[2])) return 2;
    return 0;
}
static void gname(uint64_t p, char *o) {
    int i = 0;
    if (p >= 0x10000) for (; i < 47; i++) {
        const uint8_t ch = hhs_u8(p + i);
        if (!ch) break;
        o[i] = (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == '_' ? (char)ch : '?';
    }
    o[i] = 0;
}
/* a game string object {char *, capacity, chars} at guest address o (0x50 bytes) */
static uint64_t str_obj(uint64_t o, const char *s, const char *suffix) {
    char t[64]; snprintf(t, sizeof t, "%s%s", s, suffix ? suffix : "");
    hhs_store64(o, o + 0x0c); hhs_store32(o + 8, 0x40);
    for (size_t i = 0; i <= strlen(t) && i < 0x40; i++) hhs_store8(o + 0x0c + i, (uint8_t)t[i]);
    hhs_store8(o + 0x0c + 0x3f, 0);
    return o;
}
static void ensure_init(void) {   /* guest strings, made once, on first use */
    if (g_ready) return;
    uint8_t zero[256]; memset(zero, 0, sizeof zero);
    pr_buf = hhs_guest_bytes(zero, sizeof zero);
    pr_icon_pane = hhs_guest_copy("Pa_Guide_00/T_Icon_00");
    pr_guide1_pane = hhs_guest_copy("Pa_Guide_01");
    pr_sortwin = hhs_guest_copy("Pa_SortWindow_00");
    pr_file = hhs_guest_copy("LayoutMsg/ShortCut_01");
    pr_lbl_icon = hhs_guest_copy("Pa_Guide_00-T_Icon_00");
    pr_guide_pane = hhs_guest_copy("Pa_Guide_00/T_Guide_00");
    pr_lbl_guide = hhs_guest_copy("Pa_Guide_00-T_Guide_00");
    g_ready = 1;
}
static int mine(void) { return boots_mode != 0; }
/* the prompt's label part: the game's own label of Pa_Guide_00/T_Guide_00 ("Select") kept, our "Select / Equip|Unequip" written over it */
static uint8_t pr_orig[QBS_PR_TEXT_MAX]; static uint32_t pr_orig_len, pr_icon_len = 3, pr_lab_len[2]; static uint64_t pr_orig_outer; static int pr_both; static volatile LONG pr_lab_logs;
static uint64_t lab_slot(int ch) { return pr_buf + (ch == QBS_CH_UNEQUIP ? 128 : 32); }

/* the worn state, read only: the place-10 visible flag and the 0x6AA85AB3 record's pair (0 none, 1 Iron, 2 Hover), -1 unreadable */
static void boots_read(Ctx *c, int *flag, int *rec, char *nm) {
    const uint64_t pc = hhs_u64(HHS_M(POUCH_CELL)), pouch = plausible(pc) ? hhs_u64(pc) : 0;
    const uint64_t cell = hhs_u64(HHS_M(GAME_DATA_CELL)), gd = plausible(cell) ? hhs_u64(cell) : 0;
    *flag = -1; *rec = -1; nm[0] = 0;
    if (!plausible(pouch) || !plausible(gd)) return;
    uint64_t sp0; const uint64_t s = hhs_scratch(c, &sp0, 0x40);
    if (s) {
        hhs_store64(s, 0);
        const int ok = (int)(hhs_call5(c, READ_EQUIPPED, gd, s, pouch + POUCH_STRUCT, 0x6AA85AB3u, 0) & 1);
        if (ok) { gname(hhs_u64(s), nm); *rec = boots_name(hhs_u64(s)); }
        *flag = (int)(hhs_call(c, MASK_VISIBLE, pouch, 10) & 1);
    }
    hhs_scratch_end(c, sp0);
}
static int current_pair(Ctx *c) { int f, r; char nm[48]; boots_read(c, &f, &r, nm); return r > 0 ? r : 0; }
static void boots_snap(Ctx *c, const char *tag) {
    int f, r; char nm[48], b[160];
    boots_read(c, &f, &r, nm);
    snprintf(b, sizeof b, "%s: worn_flag=%d record=%s", tag, f, nm[0] ? nm : "none");
    qlog("[quicker-boots-swap] %s", b);
}

/* pairs the pouch holds, bit 0 Iron, bit 1 Hover; the pouch as Masquerade reads it */
static void refresh_owned(Ctx *c) {
    const uint64_t pc = hhs_u64(HHS_M(POUCH_CELL)), pouch = plausible(pc) ? hhs_u64(pc) : 0;
    if (!plausible(pouch)) return;
    uint64_t sp0; const uint64_t s = hhs_scratch(c, &sp0, 0x100);
    if (s) {
        LONG b = 0;
        for (int k = 1; k <= 2; k++)
            if ((int32_t)(uint32_t)hhs_call5(c, OWNED_COUNT, pouch, str_obj(s + 0x50 * (k - 1), boots_lit[k], 0), 1, 0, 0) >= 1) b |= 1 << (k - 1);
        InterlockedExchange(&owned_bits, b);
    }
    hhs_scratch_end(c, sp0);
}

/* ---- the A mark and the tile looks (ported from Hyrule Masquerade QT at b22cceb: mark_sync, the bl_* tile colour writes, its grid/state hooks) ---- */
static int mk_item = -1, mk_choice, cur_item = -1, rec_cur = -1, rec_worn;   /* the marked pair and its choice; the pair under the cursor; the worn pair and flag at open */
static uint32_t mk_open, mk_seen, sp_close_a, sp_a_open, sp_asg, fin_open, bl_open;
static int fin_pair, fin_worn, bl_reflog, bl_lflog, bl_flog;
static uint64_t sp_tile[16], sp_tile_scr;
static uint32_t sp_snd; static int sp_snd_kind, sp_snd_before;   /* an A press whose Equipment sound is still to play (made by the next cursor update) */
static int64_t hop_pending_ns, hop_due_ns, hop_delay_ns;   /* a release changed what the slot shows (0 = none); the bounce's due time */
static uint64_t hop_g, drawer_slept;   /* the HUD guide of the bounce; the drawer's emitter put to sleep at the last close */
static uint64_t pause_emitter(void) {   /* the pause screen's sound emitter [[pl+0x198]+8], 0 when the pause screen is not found */
    const uint64_t mgr = hhs_u64(HHS_M(0x4e84518)), arr = plausible(mgr) ? hhs_u64(mgr + 0x10) : 0;
    const uint32_t cnt = plausible(mgr) ? hhs_u32(mgr + 8) : 0;
    uint64_t pl = 0;
    for (uint32_t i = 0; plausible(arr) && i < cnt && i < 256; i++) {
        const uint64_t o = hhs_u64(arr + 8ull * i);
        if (plausible(o) && hhs_u64(o) == HHS_M(0x4bebaa8)) { pl = o; break; }
    }
    const uint64_t pc = pl ? hhs_u64(pl + 0x198) : 0, pe = plausible(pc) ? hhs_u64(pc + 8) : 0;
    return plausible(pe) ? pe : 0;
}
/* An Equipment-screen sound (ported from Hyrule Masquerade QT 1.3, b22cceb): the pause screen's emitter E gets the sound's variant from two properties,
   u32 [E+0x180] = the kind and u32 [E+0x184] = the state before the press (1 = unequipped, the press equips; 2 = equipped, the press unequips), and the
   sound is posted once. E sleeps while bit 1 of byte [E+0x18] is set: cleared for the one post and put back. 1 = posted. */
static int equip_sound(Ctx *c, uint32_t kind, uint32_t before) {
    static uint64_t nm;
    if (!nm) nm = hhs_guest_copy("button_decide_EquipmentMenu_Impl");
    const uint64_t pe = pause_emitter();
    if (!nm || !pe) return 0;
    uint64_t sp0; const uint64_t buf = hhs_scratch(c, &sp0, 0x40);
    if (!buf) { hhs_scratch_end(c, sp0); return 0; }
    hhs_store32(pe + 0x180, kind); hhs_store32(pe + 0x184, before);
    const uint64_t x8 = c->x[8];
    c->x[8] = buf;
    const uint8_t f0 = hhs_u8(pe + 0x18);
    if (f0 & 2) hhs_store8(pe + 0x18, (uint8_t)(f0 & ~2));
    hhs_call_at5(c, HHS_M(SOUND_POST), pe, nm, 0, 0, 0);
    if (f0 & 2) hhs_store8(pe + 0x18, (uint8_t)(hhs_u8(pe + 0x18) | 2));
    c->x[8] = x8;
    hhs_scratch_end(c, sp0);
    return 1;
}
static int first_of(int m) { return m < 0 ? QBS_CH_EQUIP : qbs_first_choice(m == rec_cur, rec_worn); }
static int open_ok(void) { return input.phase == QBS_OPEN && sc_fresh && sc_opens == input.opens; }
static void mark_sync(void) {
    const uint32_t op = input.opens + 1;
    if (mk_open != op) { mk_open = op; mk_item = -1; mk_seen = input.a_presses; }
    if (input.phase == QBS_CANCELLED) { mk_item = -1; mk_seen = input.a_presses; return; }
    uint32_t n = input.a_presses - mk_seen; if (n > 64) n = 64; mk_seen = input.a_presses;
    while (n--) {
        if (cur_item < 0) continue;
        int nm, nc; qbs_a_step(mk_item, mk_choice, cur_item, first_of(cur_item), &nm, &nc);
        mk_item = nm; mk_choice = nc; sp_a_open = op; sp_asg = 1;
        { int k, b; if (qbs_step_sound(nm, nc, &k, &b)) { sp_snd = 1; sp_snd_kind = k; sp_snd_before = b; } }
    }
}
static const uint32_t BL_S[3][3][3] = {   /* [look: 0 normal, 1 light brown, 2 blue][vec3][word], the tile's three colour vectors */
    { {0x3d21fb3c,0x3ca63434,0x3bc6354b},{0x3b9c87fe,0x3b46eb61,0x3b33070b},{0x3db59110,0x3d73c210,0x3d2796b2} },
    { {0x3e3ce703,0x3d810b66,0x3c89afa0},{0x3e99e0e1,0x3e29186a,0x3cf2212d},{0x3e0ae377,0x3cc5e63b,0x3b46eb61} },
    { {0x3ca0a0a1,0x3ca0a0a1,0x3dd8d8d9},{0x3d171965,0x3ddb2eee,0x3ebb8577},{0x3e10a753,0x3e8014c0,0x3f469c49} }
};
static void bl_sync_open(void) {
    const uint32_t id = input.opens + 1;
    if (bl_open == id) return;
    bl_open = id; bl_reflog = bl_lflog = bl_flog = 0;
}
static int sp_not_ready(uint64_t screen) {   /* 1 = the screen is not the settled, open drawer of ours */
    if (!mine() || !boots_screen || screen != boots_screen) return 1;
    if (!open_ok() || sp_tile_scr != boots_screen || tile_count < 2) return 1;
    const uint64_t a = hhs_u64(screen + 0x60), b = hhs_u64(screen + 0x20), d = hhs_u64(screen + 0x18);
    if (!a || hhs_u32(a + 0x10)) return 1;
    if (!b || hhs_u8(b + 0x3a) != 2) return 1;
    if (!d || ((hhs_u8(d + 0x1a5) >> 7) & 1) || hhs_u8(d + 0x1a6) != 2) return 1;
    return hhs_u8(screen + 0x29c) & 1;
}
static uint64_t root_of(uint64_t tl) {   /* the layout root a tile's colour vectors hang off (layout type 23), 0 when not so */
    const uint64_t key = plausible(tl) ? hhs_u64(tl + 0x20) : 0, lay = plausible(key) ? hhs_u64(key + 0x80) : 0;
    if (!plausible(lay) || hhs_u16(lay + 0x13c) != 23) return 0;
    return hhs_u64(lay + 0x100);
}
static uint64_t fresh_tile(Ctx *c, uint64_t screen, int k, uint64_t *rootp) {
    const uint64_t slide = hhs_u64(screen + 0x68), lt = hhs_u64(screen + 0x20);
    if (!plausible(slide) || !plausible(lt)) return 0;
    const uint64_t list = hhs_u64(slide + 0x30), grid = hhs_u64(lt + 0x28);
    if (!plausible(list) || !plausible(grid) || k < 0 || (uint32_t)k >= hhs_u32(list + 0x124)) return 0;
    const uint64_t gs = hhs_call(c, GRID_SLOT_AT, list, (uint64_t)k);
    if (!plausible(gs)) return 0;
    const uint64_t key = hhs_u64(gs + 0xa0);
    if (!plausible(key)) return 0;
    const uint64_t tile = hhs_call(c, TILE_AT, grid, key);
    if (!plausible(tile) || hhs_u64(tile + 0x20) != key) return 0;
    const uint64_t root = root_of(tile);
    if (!root) return 0;
    *rootp = root; return tile;
}
static void bl_refuse(const char *why) {
    bl_sync_open();
    if (bl_reflog++) return;
    char b[120]; snprintf(b, sizeof b, "tile looks: no write (%s)", why); qlog("[quicker-boots-swap] %s", b);
}
static int bl_class(const uint32_t *w, int j) {
    for (int s = 0; s < 3; s++) if (w[0] == BL_S[s][j][0] && w[1] == BL_S[s][j][1] && w[2] == BL_S[s][j][2]) return s;
    return -1;
}
static int bl_read(uint64_t root, uint32_t *w, uint64_t *a, int *cls) {
    const uint64_t b4 = hhs_u64(root + 4 * 0xb0 + 8), b5 = hhs_u64(root + 5 * 0xb0 + 8);
    if (!plausible(b4) || !plausible(b5)) return 0;
    a[0] = b4 + 0x10; a[1] = b4 + 0x20; a[2] = b5 + 0x20;
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) w[j * 3 + i] = hhs_u32(a[j] + 4 * i);
    for (int j = 0; j < 3; j++) { cls[j] = bl_class(w + 3 * j, j); if (cls[j] < 0) return 0; }
    return 1;
}
static void bl_write(const uint64_t *a, const int *cls, int want) {
    for (int j = 0; j < 3; j++) if (cls[j] != want) for (int i = 0; i < 3; i++) hhs_store32(a[j] + 4 * i, BL_S[want][j][i]);
}
static void bl_look(uint64_t root, int want) {
    if (want < 0 || want > 2) return;
    uint32_t w[9]; uint64_t a[3]; int cls[3];
    if (!bl_read(root, w, a, cls)) { bl_refuse("the tile's colours are not known"); return; }
    bl_write(a, cls, want);
}
static void bl_one(Ctx *c, uint64_t screen, int k, int want) {
    uint64_t root = 0; const uint64_t tile = fresh_tile(c, screen, k, &root);
    if (!tile || tile != sp_tile[k]) { bl_refuse("the tile is not the recorded one"); return; }
    bl_look(root, want);
}
static void bl_tick(Ctx *c, uint64_t screen) {
    bl_sync_open();
    for (int k = 0; k < 16 && k < (int)tile_count; k++)
        if (sp_tile[k]) bl_one(c, screen, k, qbs_look_open(tile_pair[k], rec_cur, rec_worn, mk_item, mk_choice));
}
static int bl_final(int k) {   /* the look a tile ends the open with: after the release's outcome, or as at open */
    if (fin_open == input.opens + 1) return qbs_look_close(tile_pair[k], fin_pair, fin_worn);
    return qbs_look_open(tile_pair[k], rec_cur, rec_worn, -1, QBS_CH_EQUIP);
}
static int bl_ready_close(void) { return mine() && bl_open == input.opens + 1 && boots_screen && sp_tile_scr == boots_screen; }
static void bl_close(Ctx *c) {
    if (!bl_ready_close()) return;
    for (int k = 0; k < 16 && k < (int)tile_count; k++) if (sp_tile[k]) bl_one(c, boots_screen, k, bl_final(k));
}
static void bl_reapply(Ctx *c, uint64_t tl) {   /* after the game's own state/assign call on a tile: put our final look back */
    (void)c;
    if (!bl_ready_close()) return;
    for (int k = 0; k < 16 && k < (int)tile_count; k++) if (sp_tile[k] == tl) {
        const uint64_t root = root_of(tl);
        if (root) bl_look(root, bl_final(k));
        return;
    }
}
static void bl_leftover(uint64_t tl, int n) {   /* a tile outside our drawer that still has our colours goes back to normal / as the game set it */
    if (n < 0 || n > 1) return;
    const uint64_t root = root_of(tl);
    if (!root) return;
    uint32_t w[9]; uint64_t a[3]; int cls[3];
    if (!bl_read(root, w, a, cls)) {
        bl_sync_open();
        if (!bl_lflog++) qlog("[quicker-boots-swap] tile looks: a tile outside the drawer was left as it is%s", "");
        return;
    }
    bl_write(a, cls, n);
}
static int tile_frame(uint64_t tl) {   /* the frame (0 or 1) the game's pattern animation is at */
    const uint64_t an = plausible(tl) ? hhs_u64(tl + 0x38) : 0, in = plausible(an) ? hhs_u64(an + 0x20) : 0;
    if (!plausible(in)) return 0;
    const float f = hhs_bits_f32(hhs_u32(in + 0x18));
    if (f > -0.01f && f < 0.01f) return 0;
    if (f > 0.99f && f < 1.01f) return 1;
    bl_sync_open();
    if (!bl_flog++) qlog("[quicker-boots-swap] tile looks: a tile's frame is not 0 or 1, read as 0%s", "");
    return 0;
}
static int tile_index(uint64_t tl) {
    if (!tl) return -1;
    for (int k = 0; k < 16; k++) if (sp_tile[k] == tl) return k;
    return -1;
}
/* the grid update (replace): the game's own first, then the A mark, the Assign animation on the marked tile, and the tile looks */
int qbs_grid_update(Ctx *c) {
    const uint64_t screen = c->x[0];
    if (!mine() || !boots_screen || screen != boots_screen) return 0;
    f_833e9270(c);
    if (sp_not_ready(screen)) return 1;
    mark_sync();
    if (sp_asg) {
        sp_asg = 0;
        int ck = -1;
        for (int k = 0; k < 16 && k < (int)tile_count; k++) if (sp_tile[k] && cur_item >= 0 && tile_pair[k] == cur_item) { ck = k; break; }
        if (ck >= 0) { uint64_t root = 0; const uint64_t tile = fresh_tile(c, screen, ck, &root); if (tile && tile == sp_tile[ck]) hhs_call(c, TILE_ASSIGN_PLAY, tile, 0); }
    }
    bl_tick(c, screen);
    if (sp_snd) {   /* an A press: that pair's own Equipment sound for the step it marks */
        sp_snd = 0;
        const int ok = equip_sound(c, (uint32_t)sp_snd_kind, (uint32_t)sp_snd_before);
        static int al; if (al++ < 12) { char b[100]; snprintf(b, sizeof b, "A sound: kind %d before %d %s", sp_snd_kind, sp_snd_before, ok ? "posted" : "NOT posted (no pause screen emitter)"); qlog("[quicker-boots-swap] %s", b); }
    }
    return 1;
}
void qbs_close_state(Ctx *c) {
    if (mine() && sp_tile_scr == boots_screen && tile_index(c->x[0]) >= 0) c->x[1] = (uint64_t)tile_frame(c->x[0]);
    bl_close(c);
    const uint64_t tl = c->x[0];
    f_833dce60(c);
    bl_reapply(c, tl);
}
void qbs_close_assign(Ctx *c) {
    if (mine() && sp_close_a) return;   /* the A press already played the Assign animation: the close's would be a second one */
    const uint64_t tl = c->x[0];
    f_833dcf90(c);
    bl_reapply(c, tl);
}
void qbs_tile_equip(Ctx *c) {   /* the game sets a tile's state: ours get the frame and the look, others are left as the game wants */
    const int mode = mine() && sp_tile_scr == boots_screen;
    const uint64_t tl = c->x[0];
    const int k = mode ? tile_index(tl) : -1;
    if (k >= 0) { mark_sync(); c->x[1] = (uint64_t)tile_frame(tl); }
    const int stn = (int)c->x[1];
    f_833dce60(c);
    if (!mode) { bl_leftover(tl, stn); return; }
    if (k < 0 || k >= (int)tile_count) return;
    bl_sync_open();
    const uint64_t root = root_of(tl);
    if (root) bl_look(root, qbs_look_open(tile_pair[k], rec_cur, rec_worn, mk_item, mk_choice));
}

/* ---- input ---------------------------------------------------------------------------------------------------------------- */
static volatile LONG snap_req, before_flag = -2, before_rec = -2, poll_on, poll_cd, poll_rt0, poll_age, poll_low, poll_tries, poll_logs, poll_want = -1;
static uint64_t poll_t0;
static void poll_stop(const char *why, int flag, uint64_t ms) {
    char b[160]; snprintf(b, sizeof b, "requested tap poll ended: %s, worn flag %d, wanted %d, %d ms after the release (the game's cooldown included), %d extra replays", why, flag, (int)poll_want, (int)ms, (int)poll_tries);
    qlog("[quicker-boots-swap] %s", b);
    poll_on = 0; input.tap_req = 0;
}
void qbs_input_update(Ctx *c) {
    const uint64_t ctl = c->x[0];
    const uint32_t prev = plausible(ctl) ? hhs_u32(ctl + 0x114) : 0;
    f_8038a220(c);
    if (!plausible(ctl)) return;
    /* This runs once per pad (composite, children, stubs) and not every pad's held word carries L, so the other drawers' opening buttons are looked for
       across pads in time, before any early exit: with none seen for 100 ms the flag is stale (a cancel or Sync's own close never reached
       main+0x33C9AB8) and dropped, so the boots drawer opens again. */
    if (!qbs_other_open(other_open ? 1 : 0, hhs_u32(ctl + 0x114), (uint64_t)hos_now_ns(), &opener_seen, 100000000ULL) && other_open) InterlockedExchange(&other_open, 0);
    if (hhs_u8(ctl + 0x139) & 1) return;   /* the update's early exit: nothing was read this frame */
    if (input.phase != QBS_IDLE && dn_ctl && ctl != dn_ctl) return;   /* another controller: untouched */
    const uint32_t held = hhs_u32(ctl + 0x114);
    if (qbs_down_not_new(&input, held, prev)) return;
    dn_ctl = ctl;
    const QbsInput was = input;
    const int gate = qbs_open_gate(qbs_age_arg((int)age_latch), (int)gate_open, (uint32_t)owned_bits) && qbs_guard_ok(held, (int)other_open);   /* age: the filter's latch; adult until one was seen */
    const uint32_t out = qbs_input_step(&input, held, (uint64_t)hos_now_ns(), HOLD_NS, gate);
    if (out != held) {
        hhs_store32(ctl + 0x114, out);
        hhs_store32(ctl + 0x08, out & ~prev);
        hhs_store32(ctl + 0x0C, prev & ~out);
        hhs_store32(ctl + 0x10, hhs_u32(ctl + 0x10) & ~(held & ~out));
    }
    if (input.rtaps != was.rtaps) {
        InterlockedExchange(&poll_cd, QBS_POLL_EVERY);
        char b[160]; snprintf(b, sizeof b, "requested Down tap replayed to the game (waited %d updates for the gate, %d ms after the release)", (int)was.tap_wait, (int)((uint64_t)hos_now_ns() / 1000000u - poll_t0));
        qlog("[quicker-boots-swap] %s", b);
    }
    if (input.giveups != was.giveups) qlog("[quicker-boots-swap] requested Down tap given up: the gameplay gate never rose%s", "");
    if (input.opens != was.opens) qlog("[quicker-boots-swap] D-pad Down held: opening the boots drawer%s", "");
    if (input.cancels != was.cancels) qlog("[quicker-boots-swap] B: boots drawer cancelled%s", "");
    if (input.taps != was.taps) { qlog("[quicker-boots-swap] D-pad Down tap replayed to the game%s", ""); InterlockedExchange(&snap_req, 10); }
}

/* ---- the gameplay gate and the per-frame part ------------------------------------------------------------------------------ */
static void prompt_tick(Ctx *c);
void qbs_ui(Ctx *c) {
    const uint64_t screens = hhs_screens();
    const LONG g = screens && hhs_hud_visible(c, screens) ? 1 : 0;
    static LONG was, frames;
    InterlockedExchange(&gate_open, g);
    f_833ab4c0(c);
    if (g && (!was || ++frames >= 30) && input.phase == QBS_IDLE) { frames = 0; refresh_owned(c); }
    if (qbs_age_rearm((int)age_latch, (int)was, (int)g) != (int)age_latch) {
        InterlockedExchange(&age_latch, -1);
        if (InterlockedIncrement(&rearm_logs) <= 8) hos_log("[quicker-boots-swap] gameplay gate rose: age latch re-armed (%s)", "read again at the next list build");
    }
    if (g && !was) InterlockedExchange(&other_open, 0);   /* a stuck flag clears when gameplay comes back */
    was = g;
    prompt_tick(c);   /* every frame: the open drawer hides the HUD, so the gameplay gate is down while it is up */
    if (poll_on) {   /* after the release's requested tap: read the flag right before each decision; stop at once when it is the wanted one */
        const uint64_t nowms = (uint64_t)hos_now_ns() / 1000000u, el = nowms - poll_t0;
        poll_low = g ? 0 : poll_low + 1;
        if (age_latch >= 0) { if (poll_age < 0) poll_age = age_latch; }
        const int cancel = qbs_poll_cancel(input.phase, (int)other_open, (uint32_t)poll_low, input.rtaps != (uint32_t)poll_rt0, (int)poll_age, (int)age_latch);
        if (cancel) poll_stop("cancelled by the player's input, a drawer, the gate or the age", -2, el);
        else if (input.giveups) { input.giveups = 0; poll_stop("the gate never rose", -2, el); }
        else if (g) {
            if (input.phase != QBS_IDLE || input.tap_req) poll_cd = QBS_POLL_EVERY;   /* our own replay is on its way */
            else if (--poll_cd <= 0) {
                int f, r; char nm[48]; boots_read(c, &f, &r, nm);   /* read right before deciding */
                const int d = qbs_poll_decide((int)poll_want, f, el, QBS_POLL_LIMIT_MS, 0);
                if (d == QBS_POLL_DONE) poll_stop("done", f, el);
                else if (d == QBS_POLL_TIMEOUT) poll_stop("timed out", f, el);
                else if (d == QBS_POLL_REPLAY) {
                    poll_tries++; input.tap_req = 1; poll_cd = QBS_POLL_EVERY;
                    if (InterlockedIncrement(&poll_logs) <= 20) { char b[120]; snprintf(b, sizeof b, "requested tap poll: flag %d, wanted %d, replaying again at %d ms after the release (attempt %d)", f, (int)poll_want, (int)el, (int)poll_tries); qlog("[quicker-boots-swap] %s", b); }
                } else poll_cd = QBS_POLL_EVERY;
            }
        }
    }
    if (!g) return;
    /* child-tap measurement: read only, its own cap of 6 */
    if (input.phase == QBS_PENDING && before_flag == -2) {
        int f, r; char nm[48]; boots_read(c, &f, &r, nm);
        InterlockedExchange(&before_flag, f); InterlockedExchange(&before_rec, r);
    } else if (input.phase == QBS_IDLE && !snap_req) before_flag = -2;
    if (snap_req && --snap_req == 0) {
        if (InterlockedIncrement(&tap_logs) <= 6) {
            int f, r; char nm[48], b[200]; boots_read(c, &f, &r, nm);
            snprintf(b, sizeof b, "tap measured: worn_flag %d -> %d, record %d -> %d (1 Iron, 2 Hover, 0 none, -1 unreadable)", (int)before_flag, f, (int)before_rec, r);
            hos_log("[quicker-boots-swap] %s", b);
        }
        before_flag = -2;
    }
}

/* ---- the list builder in boots mode ---------------------------------------------------------------------------------------- */
void qbs_container(Ctx *c) {
    InterlockedExchange(&boots_mode, input.phase == QBS_OPEN || input.phase == QBS_CANCELLED);
    InterlockedExchange(&tile_count, 0); InterlockedExchange(&icon_idx1, 0);
    memset(tile_pair, 0, sizeof tile_pair);
    InterlockedExchange(&open_tile, -1); InterlockedExchange(&cap_logged, 0);
    cur_item = -1;
    if (!mine()) { sc_fresh = 0; f_80a8f730(c); return; }
    sc_fresh = 0;   /* only an open method after this list build proves a layout */
    const uint64_t a[8] = { c->x[0], c->x[1], c->x[2], c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    f_80a8f730(c);
    c->x[0] = hhs_call8(c, EQUIP_ARRAY, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
}
void qbs_entry(Ctx *c) { if (mine()) c->x[1] = 1; f_80a8ef20(c); }
void qbs_sort(Ctx *c) {
    if (mine()) { c->x[0] = 0; return; }   /* By Type */
    f_8022fd90(c);
}
void qbs_build(Ctx *c) { InterlockedExchange(&build_kind, (LONG)(uint32_t)c->x[1]); f_80a8e0d0(c); }
void qbs_filter(Ctx *c) {
    const uint32_t child = (uint32_t)c->x[4] & 1;   /* the game gives Link's age to its filter in x4, bit 0 = child (as Sync relies on) */
    InterlockedExchange(&age_latch, child ? 0 : 1);
    if (!mine()) { f_805b6af0(c); return; }
    const uint64_t obj = c->x[1], str = plausible(obj) ? hhs_u64(obj) : 0;
    const int bk = boots_name(str);
    int listed = 0;
    if (bk && !child) {   /* both pairs are adult-only: a child build lists none, so the drawer does not open */
        const int cnt = (int32_t)(uint32_t)hhs_call5(c, OWNED_COUNT, c->x[0], obj, 1, 0, 0);
        listed = cnt >= 1;
        if (listed) {   /* the game's own call and pointer: the owned bits learn from it, and the tile is recorded in call order */
            InterlockedExchange(&owned_bits, owned_bits | (1 << (bk - 1)));
            if (tile_count < 8) { tile_pair[tile_count] = (uint8_t)bk; InterlockedIncrement(&tile_count); }
        }
    }
    c->x[0] = (uint64_t)listed;
}
int qbs_open_check(Ctx *c) {
    const uint64_t obj = c->x[0];
    f_8331efa0(c);
    if (mine() && (uint32_t)build_kind <= 2 && plausible(obj)) {   /* one pair listed opens too */
        const uint64_t pc = hhs_u64(HHS_M(POUCH_CELL)), b = plausible(pc) ? hhs_u64(pc) : 0;
        const uint32_t n = plausible(b) ? hhs_u32(b + 0x498) : 0xFFFF;
        if (n == 1) hhs_call(c, OPEN_SETTER, obj + 0x30, 1);
        else if (n == 0 && InterlockedExchange(&fail_logged, 1) == 0) hos_log("[quicker-boots-swap] open check: no pair listed, the game's own result stands%s", "");
    }
    return 1;
}
void qbs_array(Ctx *c) {
    const uint64_t lr = c->x[30];
    if (lr == RA(0x33CA170)) InterlockedExchange(&icon_idx1, plausible(c->x[20]) ? (LONG)hhs_u32(c->x[20]) + 1 : 0);
    if (mine()) {
        c->x[1] = 1;
        if (lr == RA(0x33C8C94)) { boots_screen = c->x[19]; memset(sp_tile, 0, sizeof sp_tile); sp_tile_scr = 0; sp_close_a = 0; sp_asg = 0; sp_snd = 0; }
    }
    else if (lr == RA(0x33C8C94)) boots_screen = 0;
    f_80a8f690(c);
}

/* ---- the tiles' icons ------------------------------------------------------------------------------------------------------- */
/* Sync's equipment tile (hhs_sync.c style_icon at armory-1.4) is the model: the game's setup gives a pooled button per-item scale and offsets on panes 1, 2 and 18
   (root+0xb0, +0x160, +0xc60), and the icon pane (root+0xd10, Pa_ReplaceIcon_00) sits inside them; Sync puts those back to plain, then sizes the icon pane, and hides the
   dark marker (+0x630) and the amiibo mark (+0xdc0). 88% of the tile size is Sync's own value for the tunic tiles; it is the starting point here (the user tunes it). */
#define ICON_SIZE_OF(pair) (ICON_SCALE * (float)qbs_icon_pct(pair) / 100.0f)
#define ICON_Y_OF(pair) (ICON_Y0 + qbs_icon_dy(pair))
static struct { uint32_t type; int ok; float pre[3][4]; uint32_t hid; } icon_diag;   /* what the last style_icon saw (for the log line) */
static uint64_t styled_hid[16], styled_open[16]; static int styled_pair[16];
static volatile LONG keep_logs;
static float f32_at(uint64_t a) { return hhs_bits_f32(hhs_u32(a)); }
static uint64_t icon_root_of(uint64_t slot) {   /* the slot's PaItemBtn_00 root, 0 when the chain is not what we expect */
    const uint64_t a = hhs_u64(slot + 0x20), lay = plausible(a) ? hhs_u64(a + 0x80) : 0;
    icon_diag.type = 0xFFFF;
    if (!plausible(lay)) return 0;
    icon_diag.type = hhs_u16(lay + 0x13c);
    if (icon_diag.type != 23) return 0;
    const uint64_t root = hhs_u64(lay + 0x100);
    return plausible(root) ? root : 0;
}
static int style_icon(Ctx *c, uint64_t slot, int pair) {   /* pair 1 Iron, 2 Hover, 0 stock */
    const int boots = pair != 0;   /* the tile's icon part: boots size/offset, or the game's own 1.0 / 0; 0 when the tile is not what we expect */
    icon_diag.ok = 0; icon_diag.hid = 0;
    const uint64_t root = icon_root_of(slot);
    if (!root) return 0;
    hhs_call(c, SET_VISIBLE, root + 0xd10, 1);
    if (boots) {
        const uint64_t q[3] = { root + 0xb0, root + 0x160, root + 0xc60 };
        for (int i = 0; i < 3; i++) {
            icon_diag.pre[i][0] = f32_at(q[i] + 0x60); icon_diag.pre[i][1] = f32_at(q[i] + 0x64);
            icon_diag.pre[i][2] = f32_at(q[i] + 0x6c); icon_diag.pre[i][3] = f32_at(q[i] + 0x70);
            if (hhs_u32(q[i] + 0x6c) || hhs_u32(q[i] + 0x70)) hhs_call_xy(c, SET_TRANSLATE, q[i], 0.0f, 0.0f);
            if (icon_diag.pre[i][0] != 1.0f || icon_diag.pre[i][1] != 1.0f) hhs_call_xy(c, SET_SCALE, q[i], 1.0f, 1.0f);
        }
        if (hhs_u8(root + 0x630 + 0xa8) & 1) { hhs_call(c, SET_VISIBLE, root + 0x630, 0); icon_diag.hid |= 1; }
        if (hhs_u8(root + 0xdc0 + 0xa8) & 1) { hhs_call(c, SET_VISIBLE, root + 0xdc0, 0); icon_diag.hid |= 2; }
    }
    hhs_call_xy(c, SET_SCALE, root + 0xd10, boots ? ICON_SIZE_OF(pair) : 1.0f, boots ? ICON_SIZE_OF(pair) : 1.0f);
    hhs_call_xy(c, SET_TRANSLATE, root + 0xd10, boots ? ICON_X : 0.0f, boots ? ICON_Y_OF(pair) : 0.0f);
    icon_diag.ok = 1;
    return 1;
}
static void unstyle(Ctx *c, uint64_t slot) {   /* a tile we sized goes back to stock before another drawer sets it up */
    for (int i = 0; i < 16; i++) if (styled[i] == slot) {
        styled[i] = 0;
        const uint64_t root = icon_root_of(slot);
        if (root) {   /* the two panes we hid come back as they were */
            if (styled_hid[i] & 1) hhs_call(c, SET_VISIBLE, root + 0x630, 1);
            if (styled_hid[i] & 2) hhs_call(c, SET_VISIBLE, root + 0xdc0, 1);
        }
        styled_hid[i] = 0;
        style_icon(c, slot, 0);
    }
}
static void note_styled(uint64_t slot, uint32_t hid, int pair) {
    for (int i = 0; i < 16; i++) if (styled[i] == slot) { styled_hid[i] |= hid; styled_open[i] = input.opens; styled_pair[i] = pair; return; }
    for (int i = 0; i < 16; i++) if (!styled[i]) { styled[i] = slot; styled_hid[i] = hid; styled_open[i] = input.opens; styled_pair[i] = pair; return; }
}
/* per frame while the open drawer is ours: a tile of this open whose icon pane is not at our size any more is sized again; the first time it is logged */
static void icon_keep(Ctx *c) {
    if (input.phase != QBS_OPEN || !mine()) return;
    for (int i = 0; i < 16; i++) {
        if (!styled[i] || styled_open[i] != input.opens) continue;
        const uint64_t root = icon_root_of(styled[i]);
        if (!root) continue;
        const float x = f32_at(root + 0xd10 + 0x60), y = f32_at(root + 0xd10 + 0x64);
        const int pr = styled_pair[i];
        if (!qbs_scale_stale(x, y, ICON_SIZE_OF(pr))) continue;
        hhs_call_xy(c, SET_SCALE, root + 0xd10, ICON_SIZE_OF(pr), ICON_SIZE_OF(pr));
        hhs_call_xy(c, SET_TRANSLATE, root + 0xd10, ICON_X, ICON_Y_OF(pr));
        if (InterlockedIncrement(&keep_logs) <= 6) {
            char b[120]; snprintf(b, sizeof b, "icon: the game rewrote the icon scale to %.3f / %.3f, set again", (double)x, (double)y);
            qlog("[quicker-boots-swap] %s", b);
        }
    }
}
void qbs_icon(Ctx *c) {
    const uint64_t slot = c->x[0], obj = c->x[1];
    if (!mine()) { unstyle(c, slot); f_80a95ef0(c); return; }
    const uint32_t idx = icon_idx1 ? (uint32_t)icon_idx1 - 1 : 8;
    int bk = plausible(obj) ? boots_name(hhs_u64(obj)) : 0;
    if (!bk && idx < (uint32_t)tile_count) bk = tile_pair[idx];
    if (!bk) { unstyle(c, slot); f_80a95ef0(c); return; }
    c->x[2] = 0xffffffffULL;   /* -1: no item texture is queued for this slot by the game */
    f_80a95ef0(c);
    const int styled_ok = style_icon(c, slot, bk);
    if (styled_ok) note_styled(slot, icon_diag.hid, bk);
    if (InterlockedIncrement(&icon_logs) <= 12) {   /* what the pane that draws holds now (read back), and what the game had put on panes 1, 2 and 18 */
        char b[300];
        if (styled_ok) {
            const uint64_t root = icon_root_of(slot);
            snprintf(b, sizeof b, "icon: pair %d sized at %d%%, read back scale %.3f / %.3f translate %.2f / %.2f; before: p1 %.2f/%.2f+%.1f/%.1f p2 %.2f/%.2f+%.1f/%.1f p18 %.2f/%.2f+%.1f/%.1f hid %u",
                     bk, qbs_icon_pct(bk), (double)f32_at(root + 0xd10 + 0x60), (double)f32_at(root + 0xd10 + 0x64), (double)f32_at(root + 0xd10 + 0x6c), (double)f32_at(root + 0xd10 + 0x70),
                     (double)icon_diag.pre[0][0], (double)icon_diag.pre[0][1], (double)icon_diag.pre[0][2], (double)icon_diag.pre[0][3],
                     (double)icon_diag.pre[1][0], (double)icon_diag.pre[1][1], (double)icon_diag.pre[1][2], (double)icon_diag.pre[1][3],
                     (double)icon_diag.pre[2][0], (double)icon_diag.pre[2][1], (double)icon_diag.pre[2][2], (double)icon_diag.pre[2][3], icon_diag.hid);
        } else snprintf(b, sizeof b, "icon: NOT sized, the tile's layout type is %u (23 expected)", icon_diag.type);
        qlog("[quicker-boots-swap] %s", b);
    }
    {   /* the tile's object is recorded for the colour writes: a layout-23 tile whose position is known */
        const uint64_t ta = hhs_u64(slot + 0x20), tlay = plausible(ta) ? hhs_u64(ta + 0x80) : 0;
        if (idx < 16 && boots_screen && plausible(tlay) && hhs_u16(tlay + 0x13c) == 23 && hhs_u64(tlay + 0x100)) {
            for (int j = 0; j < 16; j++) if (sp_tile[j] == slot) sp_tile[j] = 0;
            sp_tile[idx] = slot; sp_tile_scr = boots_screen;
        }
    }
    const uint64_t pat = hhs_u64(slot + TILE_PATTERN);
    if (plausible(pat)) hhs_call_xy(c, SET_FRAME, pat, 0.0f, 0.0f);   /* a pooled tile keeps its last frame */
    const uint64_t part = hhs_u64(slot + 0x80);
    const uint64_t rep = plausible(part) ? hhs_u64(part + 0x30) : 0, sh = plausible(part) ? hhs_u64(part + 0x38) : 0;
    uint64_t sp0; const uint64_t s = hhs_scratch(c, &sp0, 0xc0);
    if (s) {
        if (plausible(rep)) hhs_call5(c, ICON_REQUEST, rep, str_obj(s, boots_lit[bk], 0), 1, 0, 0);
        if (plausible(sh)) hhs_call5(c, ICON_REQUEST, sh, str_obj(s + 0x60, boots_lit[bk], "_Sh"), 1, 0, 0);
    }
    hhs_scratch_end(c, sp0);
}
void qbs_select(Ctx *c) {   /* x1 = the tile index the cursor starts on */
    if (mine()) {   /* the pair worn and its flag at open: the A mark's first choice and the tile looks start from them */
        int f, r; char nm[48]; boots_read(c, &f, &r, nm);
        rec_cur = r > 0 ? r : 0; rec_worn = f == 1; mk_item = -1; cur_item = -1;
    }
    if (mine() && tile_count > 1) {
        const int at = qbs_cursor_tile(current_pair(c), tile_pair, (int)tile_count);
        if (at >= 0) c->x[1] = (uint64_t)at;
        InterlockedExchange(&open_tile, at);
        if (at >= 0 && at < (int)tile_count) cur_item = tile_pair[at];
        char b[96]; snprintf(b, sizeof b, "open: game selection set to tile %d of %d (worn pair %d)", at, (int)tile_count, current_pair(c));
        qlog("[quicker-boots-swap] %s", b);
    }
    f_83794350(c);
}

/* the name label refresh: at the open's own refresh the game names its index 0; name the tile the cursor starts on instead (Masquerade's hm_name) */
int qbs_name(Ctx *c) {
    if (!mine() || !boots_screen || c->x[0] != boots_screen || tile_count < 1) return 0;
    const uint64_t lr = c->x[30];
    const int open_site = lr == RA(0x33C8D28) || lr == RA(0x33C8EE4) || lr == RA(0x33C8F18);
    const int sel = (int)c->x[1], t = open_site ? qbs_caption_tile(sel, open_site, (int)open_tile, (int)tile_count) : sel;
    if (t != sel) {
        if (InterlockedExchange(&cap_logged, 1) == 0) { char b[96]; snprintf(b, sizeof b, "caption: open refresh names tile %d (game's index %d)", t, sel); qlog("[quicker-boots-swap] %s", b); }
        c->x[1] = (uint64_t)t;
    }
    f_833e8f50(c);
    if (t >= 0 && t < (int)tile_count) { mark_sync(); cur_item = tile_pair[t]; }   /* A presses before this move belong to the tile the cursor left */
    return 1;
}

/* ---- the release: the assignment ------------------------------------------------------------------------------------------- */
/* The close's sound. The close function (the caller at 0x33C9AB4) plays the double pop only when its local [x29 + 0x1c] differs from the R item it read
   (w20), else the plain close: as in Hyrule Masquerade QT, the local is set equal in every case that must not double-pop. A pair's own sound replaces the
   close sound: it is posted on the Equipment screen's emitter and the drawer's own emitter sleeps until the next open (woken in qbs_shortcut_open). */
static void close_plain(Ctx *c, const char *why) {
    if (c->x[30] == RA(0x33C9AB8) && plausible(c->x[29])) hhs_store32(c->x[29] + 0x1c, (uint32_t)c->x[20]);
    qlog("[quicker-boots-swap] close sound: plain (%s)", why);
}
static void close_sound(Ctx *c, uint64_t screen, int kind, int before) {
    if (!equip_sound(c, (uint32_t)kind, (uint32_t)before)) { qlog("[quicker-boots-swap] close sound: the Equipment sound could not be posted, the game's own%s", ""); return; }
    if (c->x[30] == RA(0x33C9AB8) && plausible(c->x[29])) hhs_store32(c->x[29] + 0x1c, (uint32_t)c->x[20]);   /* no double pop: the Equipment sound was played */
    const uint64_t dl = hhs_u64(screen + 0x18), de = plausible(dl) ? hhs_u64(dl + 0x198) : 0, dd = plausible(de) ? hhs_u64(de + 8) : 0;
    if (plausible(dd)) {
        const uint8_t f = hhs_u8(dd + 0x18);
        if (!(f & 2)) { hhs_store8(dd + 0x18, (uint8_t)(f | 2)); drawer_slept = dd; }
    }
    char b[60]; snprintf(b, sizeof b, "kind %d before %d", kind, before);
    qlog("[quicker-boots-swap] close sound: the Equipment sound (%s)", b);
}
void qbs_assign(Ctx *c) {
    const uint64_t screen = c->x[19], lr = c->x[30], pouch = c->x[0];
    if (!boots_screen || screen != boots_screen) {
        if (lr == RA(0x33C9AB8)) InterlockedExchange(&other_open, 0);   /* another Quick Select closed */
        f_81231c00(c); return;
    }
    if (lr == RA(0x33C8ED8)) { qlog("[quicker-boots-swap] blocked the open-time item assignment%s", ""); return; }   /* the game's would put an item in the R slot */
    const uint32_t ok = input.equip_ok; input.equip_ok = 0;
    mark_sync();
    const int mk = mk_item, mkc = mk_choice; mk_item = -1;
    int flag0, rec0; char nm0[48]; boots_read(c, &flag0, &rec0, nm0);
    const int cur = rec0 > 0 ? rec0 : 0, worn = flag0 == 1;
    fin_open = input.opens + 1; fin_pair = cur; fin_worn = worn;   /* what the tiles end the open with (changed below when the release acts) */
    sp_close_a = (sp_a_open == input.opens + 1 && ok) ? 1 : 0;
    const int cap = boots_name(hhs_u64(screen + 0x2b0));   /* the caption's pair: stale (tile 0) after an open */
    const uint64_t slide = hhs_u64(screen + 0x68);
    const int sel = plausible(slide) ? (int)hhs_u32(slide + 0x4c) : -1;   /* the game's own selection, as Masquerade reads it */
    const int bk = qbs_release_item(sel, tile_pair, (int)tile_count, cap);
    if (ok && InterlockedIncrement(&sel_logs) <= 40) {
        char b[160]; snprintf(b, sizeof b, "close: selection tile %d of %d -> pair %d (caption pair %d), mark %d choice %d", sel, (int)tile_count, bk, cap, mk, mkc);
        qlog("[quicker-boots-swap] %s", b);
    }
    if (!ok) { qlog("[quicker-boots-swap] closed, nothing changed%s", ""); close_plain(c, "cancelled"); return; }
    if (!bk || !plausible(pouch)) { qlog("[quicker-boots-swap] close: the pair under the cursor is unreadable, nothing changed%s", ""); close_plain(c, "unreadable"); return; }
    const int rc = qbs_release_final((int)ok, mk, mkc, bk, cur, worn);
    qbs_release_result(rc, bk, cur, worn, &fin_pair, &fin_worn);
    int snd_kind = 0, snd_before = 0;
    const int a_done = sp_close_a && mk >= 0 && mk == bk;   /* this open's A mark is the pair released on: the A press already sounded */
    const int snd = qbs_release_sound(rc, bk, cur, a_done, &snd_kind, &snd_before) == QBS_RS_SOUND;
    if (qbs_slot_changed(cur, worn, fin_pair, fin_worn)) { hop_pending_ns = hos_now_ns(); hop_delay_ns = qbs_hop_delay_ns(cur, fin_pair); }   /* the HUD slot bounce (qbs_head_using) */
    if (rc == QBS_REL_NOTHING) { qlog("[quicker-boots-swap] release on the worn pair: nothing changed%s", ""); close_plain(c, "no change"); return; }
    boots_snap(c, "before equip");
    const int steps = qbs_release_steps(rc);
    int flag1, rec1; char nm1[48];
    if (steps & QBS_STEP_SELECT) {   /* the Equipment screen's first press: the other pair becomes the slot's pair (and is worn) */
        uint64_t sp0; const uint64_t s = hhs_scratch(c, &sp0, 0x100);
        if (s) {
            hhs_call5(c, EQUIP_NAME, pouch, str_obj(s, boots_lit[bk], 0), 3, 0, 0);
            hhs_call5(c, EQUIP_EVENT, pouch, str_obj(s + 0x80, boots_lit[bk], 0), 1, 0, 0);
        } else qlog("[quicker-boots-swap] release: no scratch space, the select step was skipped%s", "");
        hhs_scratch_end(c, sp0);
    }
    boots_read(c, &flag1, &rec1, nm1);
    if (qbs_takeoff_now(rc, flag1)) {   /* its second press, in the same call: the pair stays selected, nothing worn; gameplay sees no change */
        const int fb = flag1; const char *rb = nm1[0] ? nm1 : "none"; char rbs[48]; snprintf(rbs, sizeof rbs, "%s", rb);
        uint64_t sp0; const uint64_t s = hhs_scratch(c, &sp0, 0x100);
        if (s) {
            hhs_call5(c, WEAR_SETTER, pouch, 10, 0, 0, 0);
            hhs_call5(c, EQUIP_EVENT, pouch, str_obj(s + 0x80, boots_lit[bk], 0), 0, 0, 0);
        }
        hhs_scratch_end(c, sp0);
        boots_read(c, &flag1, &rec1, nm1);
        char sb[200];
        if (s) snprintf(sb, sizeof sb, "select-only: pair %d record %s->%s, flag %d->%d", bk, rbs, nm1[0] ? nm1 : "none", fb, flag1);
        else snprintf(sb, sizeof sb, "select-only: no scratch space, the take-off step was skipped (pair %d, flag %d)", bk, fb);
        qlog("[quicker-boots-swap] %s", sb);
    }
    /* the wanted worn state: the game's Down tap flips only the place-10 flag, so replay it when the flag is not what the outcome wants (the guard) */
    const int want_worn = (rc == QBS_REL_EQUIP || rc == QBS_REL_WEAR) ? 1 : 0;
    poll_want = want_worn; poll_tries = 0; poll_on = 0;
    if (qbs_need_tap(want_worn, flag1)) {
        input.tap_req = 1; input.giveups = 0;
        poll_on = 1; poll_t0 = (uint64_t)hos_now_ns() / 1000000u; poll_rt0 = input.rtaps; poll_low = 0; poll_cd = QBS_POLL_EVERY; poll_age = age_latch;
    }
    boots_snap(c, "after equip");
    if (snd) close_sound(c, screen, snd_kind, snd_before); else close_plain(c, "the A press sounded");
    char b[200]; snprintf(b, sizeof b, "release: outcome %d, pair %d worn %d wanted, read back flag %d record %s%s", rc, bk, want_worn, flag1, nm1[0] ? nm1 : "none", input.tap_req ? ", replaying the Down tap" : "");
    qlog("[quicker-boots-swap] %s", b);
}

/* ---- the prompt: "By Type / Sort" hidden, the right stick for Select -------------------------------------------------------- */
static uint64_t pane_box(uint64_t pane) {   /* a text pane's text box, 0 when it is none */
    if (!plausible(pane) || (hhs_u32(pane + 0xa8) & 0x3c00000u) != 0x800000u) return 0;
    const uint64_t a = hhs_u64(pane + 8), box = plausible(a) ? hhs_u64(a + 8) : 0;
    return plausible(box) ? box : 0;
}
static uint64_t box_read(uint64_t box, uint32_t *cp, uint32_t *len) {
    const uint64_t t = hhs_u64(box + 0xf0);
    *len = hhs_u32(box + 0x124); *cp = 0;
    if (t >= 0x10000) {
        const uint32_t b0 = hhs_u8(t), b1 = hhs_u8(t + 1), b2 = hhs_u8(t + 2);
        if (b0 < 0x80) *cp = b0; else if ((b0 & 0xF0) == 0xE0) *cp = ((b0 & 0xF) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
        else if ((b0 & 0xE0) == 0xC0) *cp = ((b0 & 0x1F) << 6) | (b1 & 0x3F);
    }
    return t;
}
static int prompt_label(Ctx *c, uint64_t pane, uint64_t s, uint64_t label) {   /* the game's own text for a label; s = 0x40 free scratch bytes */
    const uint64_t cell = hhs_u64(HHS_M(TEXT_MANAGER_CELL)), holder = plausible(cell) ? hhs_u64(cell + 0x38) : 0, mgr = plausible(holder) ? hhs_u64(holder + 0xc8) : 0;
    if (!plausible(mgr)) return 0;
    hhs_store64(s, pr_file); hhs_store64(s + 8, label); hhs_store64(s + 0x10, 0);
    hhs_call(c, TEXT_INIT, s + 0x20, 0);
    const uint32_t rc = (uint32_t)hhs_call5(c, TEXT_FROM_LABEL, mgr, s + 0x20, s, s + 8, 0);
    const uint64_t t = hhs_u64(s + 0x20);
    if (rc != 0 || !hhs_u32(s + 0x28) || (t >= s && t < s + 0x40)) return 0;
    hhs_call5(c, PANE_SET_TEXT, pane, s + 0x20, 0, 0, 0);
    return 1;
}
static int lab_want(void) { return qbs_label_choice(mk_item, mk_choice, cur_item, first_of(cur_item)); }
/* write the label of the choice now wanted, when the label box does not hold it already; s = 0x20 free scratch bytes; 1 when it was written */
static int lab_write(Ctx *c, uint64_t outer, uint64_t s) {
    const uint64_t pgl = hhs_call(c, GRID_FIND_PANE, outer, pr_guide_pane), bgl = pane_box(pgl);
    if (!bgl) return 0;
    const int w = lab_want(); uint32_t cp, len; const uint64_t t = box_read(bgl, &cp, &len);
    if (qbs_box_holds(t, len, lab_slot(w), pr_lab_len[w])) return 0;
    hhs_store64(s, lab_slot(w)); hhs_store64(s + 8, pr_lab_len[w]); hhs_store64(s + 0x10, ~0ull);
    hhs_call5(c, PANE_SET_TEXT, pgl, s, 0, 0, 0);
    const uint64_t t2 = box_read(bgl, &cp, &len);
    if (InterlockedIncrement(&pr_lab_logs) <= 12) {
        char b[120]; snprintf(b, sizeof b, "prompt: label set to %s, read back %s", w == QBS_CH_UNEQUIP ? "Unequip" : "Equip", qbs_box_holds(t2, len, lab_slot(w), pr_lab_len[w]) ? "ours" : "NOT ours");
        qlog("[quicker-boots-swap] %s", b);
    }
    return 1;
}
static void prompt_restore(Ctx *c, uint64_t outer) {   /* outer: the layout the game's open method just passed in */
    pr_written = 0;
    uint64_t sp; const uint64_t s = hhs_scratch(c, &sp, 0x80);
    if (s) {
        const uint64_t pi = hhs_call(c, GRID_FIND_PANE, outer, pr_icon_pane), pg = hhs_call(c, GRID_FIND_PANE, outer, pr_guide1_pane);
        const uint64_t bi = pane_box(pi);
        uint32_t cp, len;
        const uint64_t pgl = hhs_call(c, GRID_FIND_PANE, outer, pr_guide_pane), bgl = pane_box(pgl);
        if (bgl) {   /* our label still in the box: the game's own one comes back */
            box_read(bgl, &cp, &len);
            const uint64_t t = hhs_u64(bgl + 0xf0);
            if (qbs_box_holds(t, len, lab_slot(QBS_CH_EQUIP), pr_lab_len[0]) || qbs_box_holds(t, len, lab_slot(QBS_CH_UNEQUIP), pr_lab_len[1]))
                if (!prompt_label(c, pgl, s, pr_lbl_guide)) qlog("[quicker-boots-swap] prompt: the layout's own label could not be put back%s", "");
        }
        if (bi && box_read(bi, &cp, &len) == pr_buf && (len == 3 || len == 6)) {   /* still our text: the layout's own icon is put back */
            if (!prompt_label(c, pi, s, pr_lbl_icon)) qlog("[quicker-boots-swap] prompt: the layout's own icon could not be put back%s", "");
        }
        /* only a pane WE hid and that is still hidden comes back: another drawer (Sync's L) may have hidden it since, or recorded it as original */
        if (plausible(pg) && qbs_pane_restore(we_hid_guide != 0, (int)(hhs_u8(pg + 0xa8) & 1))) hhs_call(c, SET_VISIBLE, pg, 1);
        const uint64_t pw = hhs_call(c, GRID_FIND_PANE, outer, pr_sortwin);
        if (plausible(pw) && qbs_pane_restore(we_hid_sort != 0, (int)(hhs_u8(pw + 0xa8) & 1))) hhs_call(c, SET_VISIBLE, pw, 1);
        we_hid_guide = 0; we_hid_sort = 0;
        qlog("[quicker-boots-swap] prompt: the layout's own prompt is back%s", "");
    }
    hhs_scratch_end(c, sp);
}
static void prompt_apply(Ctx *c, uint64_t outer) {   /* outer: the layout the sort_panes call site passed (as Armory Sync takes it) */
    if (!plausible(outer)) return;
    uint64_t sp; const uint64_t s = hhs_scratch(c, &sp, 0x100);
    if (s) {
        const uint64_t pg = hhs_call(c, GRID_FIND_PANE, outer, pr_guide1_pane), pi = hhs_call(c, GRID_FIND_PANE, outer, pr_icon_pane);
        const uint64_t pw = hhs_call(c, GRID_FIND_PANE, outer, pr_sortwin);
        we_hid_guide = 0; we_hid_sort = 0;
        if (plausible(pg)) {   /* the Sort prompt goes; arrows and scroll bar stay. Hidden by us only if it was visible */
            if (qbs_pane_hide(hhs_u8(pg + 0xa8) & 1)) { hhs_call(c, SET_VISIBLE, pg, 0); we_hid_guide = 1; }
            hid_outer = outer; pr_written = 1; pr_outer = outer; }
        if (plausible(pw)) {   /* and the "By Type" sort-mode header */
            if (qbs_pane_hide(hhs_u8(pw + 0xa8) & 1)) { hhs_call(c, SET_VISIBLE, pw, 0); we_hid_sort = 1; }
            pr_written = 1; pr_outer = outer; }
        uint32_t rcp = 0, rlen = 0;
        const uint64_t bi = pane_box(pi);
        if (bi) {   /* the right stick for Select (U+E055), and with a readable game label also A (U+E040) and "Select / Equip|Unequip" */
            const uint64_t bgl = pane_box(hhs_call(c, GRID_FIND_PANE, outer, pr_guide_pane));
            pr_both = 0;
            if (bgl) {
                uint32_t gcp, glen; const uint64_t gt = box_read(bgl, &gcp, &glen);
                const int ours_now = qbs_box_holds(gt, glen, lab_slot(QBS_CH_EQUIP), pr_lab_len[0]) || qbs_box_holds(gt, glen, lab_slot(QBS_CH_UNEQUIP), pr_lab_len[1]);
                if (!ours_now && gt >= 0x10000 && glen > 0 && glen <= QBS_PR_TEXT_MAX) {
                    for (uint32_t i = 0; i < glen; i++) pr_orig[i] = hhs_u8(gt + i);
                    pr_orig_len = glen; pr_orig_outer = outer; pr_both = 1;
                } else if (ours_now && pr_orig_outer == outer && pr_orig_len > 0) pr_both = 1;
                if (pr_both) {
                    uint8_t lb[QBS_PR_LABEL_CAP];
                    for (int k = 0; k < 2 && pr_both; k++) {
                        const int n = qbs_prompt_label(pr_orig, pr_orig_len, k, lb, sizeof lb);
                        if (n < 0 || n + 1 > QBS_PR_LABEL_CAP) { pr_both = 0; break; }
                        for (int i = 0; i < n; i++) hhs_store8(lab_slot(k) + i, lb[i]);
                        hhs_store8(lab_slot(k) + n, 0); pr_lab_len[k] = (uint32_t)n;
                    }
                }
            }
            static const uint8_t ic[7] = { 0xEE, 0x81, 0x95, 0xEE, 0x81, 0x80, 0 };
            pr_icon_len = pr_both ? 6 : 3;
            for (uint32_t i = 0; i < pr_icon_len; i++) hhs_store8(pr_buf + i, ic[i]);
            hhs_store8(pr_buf + pr_icon_len, 0);
            hhs_store64(s, pr_buf); hhs_store64(s + 8, pr_icon_len); hhs_store64(s + 0x10, ~0ull);
            hhs_call5(c, PANE_SET_TEXT, pi, s, 0, 0, 0);
            uint32_t cp, len; box_read(bi, &cp, &len); rcp = cp; rlen = len;
            if (cp != 0xE055) { qlog("[quicker-boots-swap] prompt: the Select icon did not read back, restoring%s", ""); prompt_label(c, pi, s + 0x80, pr_lbl_icon); }
            else { pr_written = 1; pr_outer = outer; }
            if (pr_both) lab_write(c, outer, s + 0x40);
        } else qlog("[quicker-boots-swap] prompt: the icon pane is not a readable text pane, nothing written%s", "");
        if (!plausible(pg)) qlog("[quicker-boots-swap] prompt: the Sort prompt pane was not found%s", "");
        if (!plausible(pw)) qlog("[quicker-boots-swap] prompt: the By Type header pane was not found%s", "");
        char b[140]; snprintf(b, sizeof b, "prompt: Sort prompt %s, By Type header %s, Select icon read back U+%04X (len %u)", plausible(pg) ? "hidden" : "not found", plausible(pw) ? "hidden" : "not found", rcp, rlen);
        qlog("[quicker-boots-swap] %s", b);
    }
    hhs_scratch_end(c, sp);
}
/* the per-frame keep: while the open is ours and the prompt was applied for it, a changed icon text or a shown pane is written again (Masquerade's prompt_keep) */
static void prompt_keep(Ctx *c) {
    const uint64_t outer = sp_outer;
    if (!qbs_prompt_keep_due(input.phase == QBS_OPEN, mine(), sp_fresh != 0, pr_applied == input.opens && pr_written, plausible(outer) && outer == pr_outer)) return;
    uint64_t sp; const uint64_t s = hhs_scratch(c, &sp, 0x100);
    if (!s) return;
    if (pr_both) lab_write(c, outer, s + 0x40);   /* every frame: the label follows the cursor and the mark (one lookup and a text read) */
    static unsigned keep_n; if (++keep_n % 10) { hhs_scratch_end(c, sp); return; }   /* the panes and the icon: every 10th frame is enough */
    int fixed = 0;
    const uint64_t pg = hhs_call(c, GRID_FIND_PANE, outer, pr_guide1_pane), pw = hhs_call(c, GRID_FIND_PANE, outer, pr_sortwin), pi = hhs_call(c, GRID_FIND_PANE, outer, pr_icon_pane);
    if (plausible(pg) && (hhs_u8(pg + 0xa8) & 1)) { hhs_call(c, SET_VISIBLE, pg, 0); we_hid_guide = 1; fixed = 1; }
    if (plausible(pw) && (hhs_u8(pw + 0xa8) & 1)) { hhs_call(c, SET_VISIBLE, pw, 0); we_hid_sort = 1; fixed = 1; }
    const uint64_t bi = pane_box(pi);
    uint32_t cp = 0, len = 0;
    if (bi) {
        box_read(bi, &cp, &len);
        if (cp != 0xE055) {
            hhs_store64(s, pr_buf); hhs_store64(s + 8, pr_icon_len); hhs_store64(s + 0x10, ~0ull);   /* the bytes are still in our block */
            hhs_call5(c, PANE_SET_TEXT, pi, s, 0, 0, 0);
            fixed = 1;
        }
    }
    if (fixed && InterlockedIncrement(&pr_kept_logs) <= 6) {
        char b[120]; snprintf(b, sizeof b, "prompt: the game changed it again (icon was U+%04X), set again", cp);
        qlog("[quicker-boots-swap] %s", b);
    }
    hhs_scratch_end(c, sp);
}
static void prompt_tick(Ctx *c) {
    ensure_init();
    icon_keep(c);
    /* "this open is ours": the mode flag, a layout seen by this open's sort_panes call, and the open the game just passed (no screen-identity test: the array call's screen is another object) */
    if (qbs_prompt_due(input.phase == QBS_OPEN, mine(), sp_fresh != 0, plausible(sp_outer), (uint32_t)sp_opens, input.opens, (uint32_t)pr_applied)) {
        pr_applied = input.opens; pr_wait = 0;
        prompt_apply(c, sp_outer);
    } else if (input.phase == QBS_OPEN && pr_applied != input.opens && ++pr_wait == 60) {   /* one line per open saying what it waited for */
        char b[160]; snprintf(b, sizeof b, "prompt: still waiting after 60 frames: mine=%d fresh=%d outer=%d opens_same=%d", mine(), (int)sp_fresh, plausible(sp_outer), sp_opens == input.opens);
        qlog("[quicker-boots-swap] %s", b);
    }
    prompt_keep(c);
    if (input.phase != QBS_OPEN) pr_wait = 0;
}
/* the sort_panes call site (the same one Armory Sync chains): x19 = the enclosing UIShortCutScreen, [x19+0x28] its layout, which owns the sort window and the button guide parts */
void qbs_sort_panes(Ctx *c) {
    const uint64_t scr = c->x[19], outer = plausible(scr) ? hhs_u64(scr + 0x28) : 0;
    sp_screen = scr; sp_outer = plausible(outer) ? outer : 0; sp_fresh = sp_outer ? 1 : 0; sp_opens = input.opens;
    if (pr_written && sp_outer != pr_outer) pr_written = 0;   /* another layout: the old one may be gone, nothing is called on it */
    if (InterlockedIncrement(&sort_logs) <= 3) {   /* diagnostic only: how the screens relate */
        char b[160]; snprintf(b, sizeof b, "sort_panes: mine=%d x19==sc_screen=%d x19==boots_screen=%d outer_plausible=%d", mine(), scr == sc_screen, scr == boots_screen, sp_outer != 0);
        qlog("[quicker-boots-swap] %s", b);
    }
    f_80228350(c);
    /* synchronous restore, on the layout the game just passed: before Sync's sync_ui can record our hidden panes as original */
    if (qbs_sort_restore_due(pr_written != 0, mine(), sp_outer != 0, sp_outer == pr_outer)) prompt_restore(c, sp_outer);
}
/* the shortcut screen's open method: only records which screen is live (an entry hook, the game's method runs after) */
void qbs_shortcut_open(Ctx *c) {
    const uint64_t screen = c->x[0];
    if (drawer_slept) {   /* the drawer's emitter was put to sleep at the last close: awake again, only if the bit is still set (it is ours); before the plausibility return so an implausible screen can't leave it asleep */
        if (plausible(drawer_slept)) { const uint8_t f = hhs_u8(drawer_slept + 0x18); if (f & 2) hhs_store8(drawer_slept + 0x18, (uint8_t)(f & ~2)); }
        drawer_slept = 0;
    }
    if (!plausible(screen)) { sc_screen = 0; sc_fresh = 0; return; }
    sc_screen = screen; sc_fresh = 1; sc_opens = input.opens;
    InterlockedExchange(&other_open, mine() ? 0 : 1);   /* a Quick Select that is not ours is open: D-pad Down is the game's */
    sp_fresh = 0;   /* a layout counts only once this open's sort_panes call has passed it */
}

/* The HUD slot bounce (ported from Hyrule Masquerade QT 1.3). A release that changed what the D-pad Down slot shows leaves a pending hop. The HUD guide's
   update (0x2D4970, x0 = the guide G) calls SetUsing(boots part [G+0x70], using [G+0x178], animate) at 0x2D4B3C: the first such call after the release is
   passed animate = 0 (the slot changes without its bounce), and the bounce is made later (qbs_hop_delay_ns: QBS_HOP_DELAY_SAME_NS on the same pair, QBS_HOP_DELAY_OTHER_NS on the other) from the entry hook of the same update (never from a stored
   pointer: x0 must be G again). The timing decisions are qbs_hop_hold / qbs_hop_step. */
void qbs_head_using(Ctx *c) {
    if (hop_pending_ns) {
        const uint64_t g = c->x[19];
        const int64_t now = hos_now_ns();
        if (qbs_hop_hold(hop_pending_ns, now, plausible(g) && hhs_u64(g + 0x70) == c->x[0])) {
            c->x[2] = 0;
            hop_g = g; hop_due_ns = now + hop_delay_ns; hop_pending_ns = 0;
            qlog("[quicker-boots-swap] bounce: the slot changes without its animation, the bounce follows%s", "");
        } else if (now - hop_pending_ns > QBS_HOP_HOLD_NS) hop_pending_ns = 0;   /* too old: dropped */
    }
    a64_lookup(0x833dacf0ULL)(c);
}
void qbs_head_update(Ctx *c) {
    if (!hop_due_ns) return;   /* most frames: this one comparison */
    const int64_t now = hos_now_ns();
    const int st = qbs_hop_step(hop_due_ns, now, c->x[0] == hop_g);
    if (st == QBS_HOP_WAIT) return;
    hop_due_ns = 0;
    if (st != QBS_HOP_FIRE) { qlog("[quicker-boots-swap] bounce: dropped (the HUD guide did not come back)%s", ""); return; }
    const uint64_t g = hop_g, part = plausible(g) ? hhs_u64(g + 0x70) : 0;
    if (!plausible(part)) return;
    hhs_call_at5(c, HHS_M(SET_USING), part, hhs_u8(g + 0x178), 1, 0, 0);
    qlog("[quicker-boots-swap] bounce: done%s", "");
}
