/* Based on Hyrule Masquerade (PixelSage, MIT) lichii/hm_input.h at b22cceb, names prefixed qbs_. Not wired in yet: slice 03 uses the D-pad Down bits. */
/* Hyrule Masquerade (Lichii) - the D-pad Up state machine's shared definitions (qbs_input.c, qbs_module.c, test_input.c).
 * Bits of the game's held word (sead::Controller pad indices; user's Lichii trace for A, B, L, R, Up, right stick):
 *   A 0, B 1, X 3, Y 4, L 13, R 14, D-pad Up 16, left stick 20-23, right stick 24-27. */
#pragma once
#include <stdint.h>
/* A build variant's switch (the HSML build's per-variant include folder): hsml/variants/<id>/qbs_variant.h defines QBS_QUICK_TOGGLE.
   Without that header (Standard, the Lichii build) nothing below changes. */
#if defined(__has_include)
#if __has_include("qbs_variant.h")
#include "qbs_variant.h"
#endif
#endif

#define QBS_A      (1u << 0)
#define QBS_B      (1u << 1)
#define QBS_Y      (1u << 4)            /* Nintendo Y = PlayStation Square = Xbox X (Lichii's positional mapping) */
#define QBS_R      (1u << 14)
#define QBS_UP     (1u << 16)
#define QBS_STICKS 0x0FF00000u          /* left and right stick directions */

#define QBS_SETTLE_FRAMES 30            /* Mask On/Off: frames for the Quick Select to close before D-pad Up is replayed */
#define QBS_TAP_FRAMES    6            /* a real tap lasts about 100 ms */

enum { QBS_IDLE, QBS_PASS, QBS_PENDING, QBS_OPEN, QBS_CANCELLED, QBS_TOGGLE_SETTLE, QBS_TOGGLE_TAP, QBS_DONE };

typedef struct {
    uint32_t phase, frames;
    uint64_t t0;
    uint32_t aimed;                    /* a stick moved while the selector was open */
    uint32_t equip_ok;                 /* latched when the selector closes: 1 = equip the aimed mask, 0 = change nothing */
    uint32_t hide_y;                   /* the Mask On/Off press stays hidden until Y is released (Y is an item button) */
    uint32_t toggle_req;               /* Mask On/Off asked: done by the module at the selector's close (it has the pouch) */
    uint32_t opens, taps, cancels, toggles, closes;   /* counters for the log */
#ifdef QBS_QUICK_TOGGLE
    uint32_t a_old;                    /* A was already held when the drawer opened: not a new press until it is released */
    uint32_t hide_a;                   /* an A press that armed a tile stays hidden until A is released */
    uint32_t tap_req;                  /* the module asks for the game's own D-pad Up tap, replayed (Lens armed by A) */
    uint32_t a_presses;                /* new A presses in the open drawer (the module marks a choice for each; A no longer closes it) */
#endif
} QbsInput;

uint32_t qbs_input_step(QbsInput *s, uint32_t held, uint64_t now, uint64_t hold, int gate);
/* The drawer's close sound: the close function plays the item-change sound (double pop) when its local differs from the R item w20 it read
   before, else the plain close. qbs_close_changed: the worn record or its shown state differs between the start and the end of the close, or a
   replayed toggle was asked. qbs_close_local: the value for the local: unchanged gives w20; changed keeps a different local, else any other value. */
#if defined(QBS_QUICK_TOGGLE) || defined(HHS_RUNTIME)   /* the HSML builds (both variants); the Lichii build has no close-sound hook */
int qbs_close_changed(int before_item, int before_shown, int after_item, int after_shown, int tap_asked);
uint32_t qbs_close_local(int changed, uint32_t local, uint32_t w20);
#endif
#ifdef QBS_QUICK_TOGGLE
/* Quick Toggle: 1 when Up is held now but was already held in this controller's previous update, and no press is being tracked:
   not a new press (the game derives about three controllers from the main one an update later; they carry its Up). The module
   calls this before stepping and leaves such an update untouched. */
int qbs_up_not_new(const QbsInput *s, uint32_t held, uint32_t prev);
#endif
#if defined(QBS_QUICK_TOGGLE) || defined(HHS_RUNTIME)   /* the HSML build (both variants) reads the Happy Mask Shop's own schedule; the Lichii build does not */
#define QBS_SHOP_KEATON_OPEN 1u   /* GameData bool 0x19898D14 (the Castle Town gate guard opening) */
#define QBS_SHOP_TRUTH_DEMO  2u   /* GameData bool 3306404271 (the first Mask of Truth hand-over scene is playing) */
uint32_t qbs_shop_listed(int step, uint32_t flags, int32_t owed, uint32_t held);
#endif
#ifdef QBS_QUICK_TOGGLE
/* Amiibo masks (mask indices 8..10, bits 0x700 of the held / obtained words). "Obtained" = the game's own GameData bool
   IsGet.Armor_Child_Mask_Amiibo<n> (murmur3 of that name) reads true; "held" = in the pouch now. */
#define QBS_AMIIBO_FIRST 8
#define QBS_LENS 11   /* the Lens of Truth's tile index: after the 8 shop and 3 amiibo masks */
#define QBS_NTILE 12
#define QBS_AMIIBO_BITS  0x700u
#define QBS_ISGET_AMIIBO0 0x06F13BB2u   /* IsGet.Armor_Child_Mask_Amiibo0 */
#define QBS_ISGET_AMIIBO1 0x09DF9D25u   /* IsGet.Armor_Child_Mask_Amiibo1 */
#define QBS_ISGET_AMIIBO2 0x1A29C471u   /* IsGet.Armor_Child_Mask_Amiibo2 (read fails without the Majora's Mask mod: not obtained) */
uint32_t qbs_amiibo_listed(uint32_t held, uint32_t obtained);
uint32_t qbs_amiibo_returns(int pick, uint32_t held, uint32_t obtained);
int qbs_type_order(uint32_t listed, uint8_t *out);
enum { QBS_REL_MASK = 0, QBS_REL_ARM, QBS_REL_NOTHING };
int qbs_release_action(int tile_lens, int rec_lens);
/* What A does on a drawer tile. tile_lens = the tile is the Lens's; rec_item = the head-item record already names this tile's item;
   on = it reads shown. */
enum { QBS_A_NOTHING = 0, QBS_A_SWAP, QBS_A_TOGGLE, QBS_A_ARM_TAP, QBS_A_TAP };
int qbs_a_action(int tile_lens, int rec_item, int on);
/* A marks a choice (Quick Toggle). Items are told by mask number or QBS_LENS, never by tile index; -1 = none. */
enum { QBS_CH_EQUIP = 0, QBS_CH_UNEQUIP };
enum { QBS_RC_PLAIN = 0, QBS_RC_MASK_OFF, QBS_RC_LENS_ON, QBS_RC_LENS_OFF };   /* what the release carries out */
int qbs_first_choice(int tile_lens, int is_current, int shown);   /* the choice a tile offers before any A */
void qbs_a_step(int mark, int choice, int item, int first, int *new_mark, int *new_choice);   /* an A on item: mark it with first, or flip its choice */
int qbs_release_choice(int mark, int choice, int item);   /* released on item: a plain release unless it is the marked item */
int qbs_label_choice(int mark, int choice, int item, int first);   /* the choice the label shows with the cursor on item: what A would make of it (qbs_a_step's new choice) */
#ifdef QBS_QUICK_TOGGLE
/* A plain release on the current item changes nothing: QBS_RC_NOTHING (no mark on it, and it is the head-item record's item, cur; -1 = none, -2 = unreadable).
   Otherwise what qbs_release_choice says (an Equip mark on the current mask still puts it on). */
enum { QBS_RC_NOTHING = QBS_RC_LENS_OFF + 1 };
int qbs_release_final(int mark, int choice, int item, int cur);
/* The Equipment sound for a close (brief 02). The pause screen's Equipment sound takes a kind (+0x180 on its emitter) and the state before the press (+0x184);
   measured: mask 12, Lens 22; before 1 = unequipped (the press equips), 2 = equipped (the press unequips). */
#define QBS_SND_MASK 12u
#define QBS_SND_LENS 22u
enum { QBS_RS_PLAIN = 0, QBS_RS_SOUND, QBS_RS_DOUBLE };   /* plain close / the Equipment sound (kind, before) plus a plain close / brief 01's double pop */
typedef struct { int act; uint32_t kind, before; } QbsRelSound;
/* rc = the release's QBS_RC_*, item = the released item (-1 none), a_is_item = this open's A mark is the released item (A already sounded), changed = qbs_close_changed. */
QbsRelSound qbs_release_sound(int rc, int item, int a_is_item, int changed);
/* The Lens's Equip label: the game's label + " / Equip " + green "Consumes magic." + colour back + two spaces, zero after (length without it, -1 when it does not fit). */
#define QBS_PR_LENS_CAP 128
int qbs_prompt_lens_label(const uint8_t *game, uint32_t len, uint8_t *out, uint32_t cap);
/* The head slot bounce. hold: a hop is pending (set at ns, 0 = none), no more than 2 s old, and the game's item is the one it was for. step: for a hop held due at
   due_ns (0 = none): idle / wait / fire (due and the guide part is back) / drop (2 s past due without it). */
enum { QBS_HOP_IDLE = 0, QBS_HOP_WAIT, QBS_HOP_FIRE, QBS_HOP_DROP };
#define QBS_HOP_HOLD_NS 2000000000LL
#define QBS_HOP_DELAY_NS 150000000LL
int qbs_hop_hold(int64_t pending_ns, int64_t now_ns, int item_match);
int qbs_hop_step(int64_t due_ns, int64_t now_ns, int back);
/* The tile looks: worn (blue) or armed and hidden (light brown) once the release is carried out, else normal. The indices are the module's table rows. */
enum { QBS_LOOK_NORMAL = 0, QBS_LOOK_BROWN = 1, QBS_LOOK_BLUE = 2 };
/* item = the tile's item; cur / shown = the record at the open (cur as above, shown = it is worn); mark / choice = the open's mark; cursor = -1 for the view while the
   drawer is open, else the item the release is on (the close). */
int qbs_tile_look(int item, int cur, int shown, int mark, int choice, int cursor);
#endif
/* the Lens's bit in the listed word: only when the builder offered its entry AND OWNED_COUNT read >= 1 (count -1 = unreadable) */
uint32_t qbs_lens_listed(int offered, int count);
int qbs_arm_ok(int rec_lens, int visible);
int qbs_cursor_tile(int cur, const uint8_t *tile, int n);
/* The drawer's tile plan (pure; the module only reads guest memory before it and writes the plan after it). */
typedef struct { int n; uint8_t order[QBS_NTILE]; int8_t real[QBS_NTILE]; int8_t src; } QbsTilePlan;   /* per tile: its mask; the builder entry index kept there, -1 = a cloned node; src = the entry whose record clones copy: the first non-Lens entry, -1 if none */
enum { QBS_PLAN_OK = 0, QBS_PLAN_COUNT, QBS_PLAN_UNKNOWN_ENTRY, QBS_PLAN_CAPACITY, QBS_PLAN_FEWER, QBS_PLAN_SPARE };
int qbs_plan_tiles(const uint64_t *ent, const uint64_t *rec, uint32_t count, uint32_t cap, uint32_t spare,
                  const uint64_t *real_ent, const uint8_t *real_m, uint32_t nreal, uint32_t extra,
                  int recent, const uint8_t *picks, int npicks, QbsTilePlan *p);
int qbs_order_tiles(const uint8_t *type, int n, const uint8_t *picks, int npicks, int recent, uint8_t *out);
int qbs_prompt_may_apply(uint64_t outer, int fresh, int drawer, int open_match);
int qbs_prompt_may_keep(uint64_t outer, int fresh, int same_screen, int same_outer, int drawer, int applied, int open_match);
int qbs_prompt_may_restore(uint64_t outer, int fresh, int same_screen, int same_outer, int written);
int qbs_text_outside(uint64_t text, uint64_t lo, uint64_t hi);
/* What the prompt shows: both = the right stick and A icons plus the game's label with " / Equip  " or " / Unequip  " after it; stick = the right stick alone
   (the label is left as the game has it); none = nothing is written. */
enum { QBS_PR_NONE = 0, QBS_PR_BOTH, QBS_PR_STICK };
#define QBS_PR_TEXT_MAX 64     /* the longest game label (bytes) the prompt appends to */
#define QBS_PR_LABEL_CAP 96    /* our label buffer: the game's text, the tail and a zero */
int qbs_prompt_mode(int icon_box, int label_readable, uint32_t label_len);
int qbs_prompt_icons(int mode, uint8_t *out);   /* the icon box's bytes (UTF-8); returns their length (at most 6) */
int qbs_prompt_tail(int choice, uint8_t *out);  /* the label's tail for a choice (' / Equip  ' 10 bytes, ' / Unequip  ' 12); returns its byte length */
int qbs_prompt_label(const uint8_t *game, uint32_t len, uint8_t *out, uint32_t cap, int choice);   /* game text + tail + zero into out; the length without the zero, -1 when it does not fit */
int qbs_caption_tile(int sel, int open_site, int open_tile, int n);   /* the tile a caption refresh names */
int qbs_prompt_holds(uint64_t ptr, uint32_t len, uint64_t want_ptr, uint32_t want_len);
int qbs_prompt_stale(int mode, int icon_ours, int label_ours);
int qbs_prompt_restored(uint32_t cp);
int qbs_prompt_hide(int touched, uint32_t cp);
#endif
