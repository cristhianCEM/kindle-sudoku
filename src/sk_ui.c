#include "sk_ui.h"

#include <stdio.h>
#include <string.h>

static bool hit(SK_Rect r, int x, int y) {
    return (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h);
}

static void format_time(int sec, char *buf, size_t sz) {
    if (sec < 0) sec = 0;
    int h = sec / 3600;
    int m = (sec % 3600) / 60;
    int s = sec % 60;
    if (h > 0) snprintf(buf, sz, "%d:%02d:%02d", h, m, s);
    else       snprintf(buf, sz, "%02d:%02d", m, s);
}

static inline int sc(int val, int ref_h, int actual_h) {
    int out = (val * actual_h + ref_h / 2) / ref_h;
    return out < 1 ? 1 : out;
}

void sk_ui_layout(SK_Layout *l, int w, int h) {
    memset(l, 0, sizeof(*l));
    l->w = w;
    l->h = h;

    int pad_x = (24 * w) / 1072;
    if (pad_x < 12) pad_x = 12;
    int pad_y = (14 * h) / 1448;
    if (pad_y < 8) pad_y = 8;
    l->pad_x = pad_x;
    l->pad_y = pad_y;

    int inner_w = w - pad_x * 2;
    int header_h = sc(92, 1448, h);
    int gap = sc(14, 1448, h);
    if (gap < 8) gap = 8;
    int toolbar_h = sc(84, 1448, h);
    int numpad_h = sc(136, 1448, h);
    int footer_h = sc(28, 1448, h);

    l->header = (SK_Rect){ pad_x, pad_y, inner_w, header_h };

    int menu_w = sc(138, 1072, w);
    int menu_h = (header_h * 70) / 100;
    int btn_y = pad_y + (header_h - menu_h) / 2;
    l->btn_menu = (SK_Rect){ pad_x + inner_w - menu_w, btn_y, menu_w, menu_h };

    int timer_gap = sc(10, 1072, w);
    l->btn_quick = (SK_Rect){ l->btn_menu.x - timer_gap - menu_h, btn_y, menu_h, menu_h };

    int timer_w = sc(126, 1072, w);
    l->timer_pill = (SK_Rect){ l->btn_quick.x - timer_gap - timer_w, btn_y, timer_w, menu_h };

    int top_after_hdr = pad_y + header_h + gap;
    int bottom_zone = gap + toolbar_h + gap + numpad_h + gap + footer_h + pad_y;
    int avail_h = h - top_after_hdr - bottom_zone;
    int max_board = (inner_w < avail_h) ? inner_w : avail_h;
    l->cell_sz = max_board / 9;
    int board_px = l->cell_sz * 9;
    int bx = (w - board_px) / 2;
    int by = top_after_hdr + (avail_h - board_px) / 2;
    l->board = (SK_Rect){ bx, by, board_px, board_px };

    int tb_y = h - pad_y - footer_h - gap - numpad_h - gap - toolbar_h;
    int tb_gap = sc(8, 1072, w);
    if (tb_gap < 4) tb_gap = 4;
    int tb_w = (board_px - 6 * tb_gap) / 7;
    for (int i = 0; i < 7; i++) {
        int x = bx + i * (tb_w + tb_gap);
        int ww = (i == 6) ? (bx + board_px - x) : tb_w;
        l->toolbar[i] = (SK_Rect){ x, tb_y, ww, toolbar_h };
    }

    int np_y = tb_y + toolbar_h + gap;
    int np_gap = sc(8, 1072, w);
    if (np_gap < 4) np_gap = 4;
    int np_w = (board_px - 8 * np_gap) / 9;
    for (int i = 0; i < 9; i++) {
        int x = bx + i * (np_w + np_gap);
        int ww = (i == 8) ? (bx + board_px - x) : np_w;
        l->numpad[i] = (SK_Rect){ x, np_y, ww, numpad_h };
    }

    /* Solving progress panel occupies the numpad area so the board stays 100% visible */
    l->solve_panel = (SK_Rect){ bx, np_y, board_px, numpad_h };
    int sp_pad = sc(22, 1072, w);
    int cancel_w = sc(196, 1072, w);
    int cancel_h = (numpad_h * 64) / 100;
    l->solve_cancel = (SK_Rect){
        bx + board_px - sp_pad - cancel_w,
        np_y + (numpad_h - cancel_h) / 2,
        cancel_w, cancel_h
    };
    int bar_w = l->solve_cancel.x - (bx + sp_pad) - sc(24, 1072, w);
    int bar_h = sc(30, 1448, h);
    if (bar_h < 16) bar_h = 16;
    l->solve_bar = (SK_Rect){ bx + sp_pad, np_y + numpad_h - sp_pad - bar_h, bar_w, bar_h };

    /* Solve confirmation modal card */
    int scw = (w * 80) / 100;
    int sch = sc(380, 1448, h);
    int scx = (w - scw) / 2;
    int scy = (h - sch) / 2;
    int scpad = sc(36, 1072, w);
    int scbh = sc(86, 1448, h);
    int scbgap = sc(18, 1072, w);
    int scbw = (scw - scpad * 2 - scbgap) / 2;
    l->sc_card = (SK_Rect){ scx, scy, scw, sch };
    l->sc_cancel  = (SK_Rect){ scx + scpad, scy + sch - scpad - scbh, scbw, scbh };
    l->sc_confirm = (SK_Rect){ scx + scpad + scbw + scbgap, scy + sch - scpad - scbh,
                               scw - scpad * 2 - scbw - scbgap, scbh };

    l->footer = (SK_Rect){ bx, np_y + numpad_h + gap, board_px, footer_h };

    /* ---- Title Screen Layout ---- */
    int card_pad = sc(48, 1072, w);
    int cw = w - card_pad * 2;
    int cx = card_pad;
    int ty = sc(385, 1448, h);
    int btn_big = sc(106, 1448, h);
    int tgap = sc(18, 1448, h);

    l->t_continue = (SK_Rect){ cx, ty, cw, btn_big };
    ty += btn_big + sc(48, 1448, h);

    int dw = (cw - tgap) / 2;
    int dh = sc(118, 1448, h);
    l->t_diff[0] = (SK_Rect){ cx,            ty,           dw, dh };
    l->t_diff[1] = (SK_Rect){ cx + dw + tgap, ty,          cw - dw - tgap, dh };
    l->t_diff[2] = (SK_Rect){ cx,            ty + dh + tgap, dw, dh };
    l->t_diff[3] = (SK_Rect){ cx + dw + tgap, ty + dh + tgap, cw - dw - tgap, dh };
    ty += dh * 2 + tgap + sc(44, 1448, h);

    int btn_med = sc(96, 1448, h);
    l->t_puzzles = (SK_Rect){ cx, ty, dw, btn_med };
    l->t_create  = (SK_Rect){ cx + dw + tgap, ty, cw - dw - tgap, btn_med };
    ty += btn_med + tgap;
    l->t_options = (SK_Rect){ cx, ty, dw, btn_med };
    l->t_quit    = (SK_Rect){ cx + dw + tgap, ty, cw - dw - tgap, btn_med };

    /* ---- Browser / File & Folder Manager ---- */
    int nav_h = sc(78, 1448, h);
    int nav_w = sc(168, 1072, w);
    l->p_back      = (SK_Rect){ pad_x, pad_y + sc(10, 1448, h), nav_w, nav_h };
    l->p_right_top = (SK_Rect){ w - pad_x - sc(200, 1072, w), pad_y + sc(10, 1448, h), sc(200, 1072, w), nav_h };

    int bar_y = l->p_back.y + nav_h + sc(28, 1448, h);
    int pbar_h = sc(76, 1448, h);
    int bar_gap = sc(12, 1072, w);
    int bar_w3 = (inner_w - 2 * bar_gap) / 3;
    for (int i = 0; i < 3; i++) {
        int bx_i = pad_x + i * (bar_w3 + bar_gap);
        int bw_i = (i == 2) ? (pad_x + inner_w - bx_i) : bar_w3;
        l->p_bar[i] = (SK_Rect){ bx_i, bar_y, bw_i, pbar_h };
    }

    l->p_per_page = 6;
    int py = bar_y + pbar_h + sc(20, 1448, h);
    int row_h = sc(124, 1448, h);
    int rgap = sc(14, 1448, h);
    int more_w = sc(112, 1072, w);
    for (int i = 0; i < l->p_per_page; i++) {
        int ry = py + i * (row_h + rgap);
        l->p_rows[i] = (SK_Rect){ pad_x, ry, inner_w, row_h };
        l->p_row_more[i] = (SK_Rect){ pad_x + inner_w - more_w, ry, more_w, row_h };
    }
    int pnav_y = h - pad_y - sc(160, 1448, h);
    l->p_prev = (SK_Rect){ pad_x, pnav_y, sc(220, 1072, w), nav_h };
    l->p_next = (SK_Rect){ w - pad_x - sc(220, 1072, w), pnav_y, sc(220, 1072, w), nav_h };

    /* ---- Action / Confirm / Move Picker Modal ---- */
    int mw = (w * 84) / 100;
    int mh = sc(820, 1448, h);
    int mx = (w - mw) / 2;
    int my = (h - mh) / 2;
    int mp = sc(34, 1072, w);
    int mb_h = sc(86, 1448, h);
    int mb_gap = sc(14, 1448, h);
    l->m_card = (SK_Rect){ mx, my, mw, mh };
    for (int i = 0; i < 6; i++) {
        l->m_btns[i] = (SK_Rect){ mx + mp, my + sc(164, 1448, h) + i * (mb_h + mb_gap), mw - mp * 2, mb_h };
    }
    int mp_rh = sc(78, 1448, h);
    int mp_rg = sc(10, 1448, h);
    for (int i = 0; i < 6; i++) {
        l->mp_rows[i] = (SK_Rect){ mx + mp, my + sc(136, 1448, h) + i * (mp_rh + mp_rg), mw - mp * 2, mp_rh };
    }
    int mp_ny = my + mh - mp - sc(74, 1448, h);
    int mp_bw = (mw - mp * 2 - sc(24, 1072, w)) / 3;
    l->mp_prev   = (SK_Rect){ mx + mp, mp_ny, mp_bw, sc(74, 1448, h) };
    l->mp_cancel = (SK_Rect){ mx + mp + mp_bw + sc(12, 1072, w), mp_ny, mp_bw, sc(74, 1448, h) };
    l->mp_next   = (SK_Rect){ mx + mp + (mp_bw + sc(12, 1072, w)) * 2, mp_ny,
                              mw - mp * 2 - (mp_bw + sc(12, 1072, w)) * 2, sc(74, 1448, h) };

    /* ---- On-Screen Portrait Touch Keyboard ---- */
    int kw = (w * 96) / 100;
    int kh = sc(690, 1448, h);
    int kx = (w - kw) / 2;
    int ky = h - kh - sc(64, 1448, h);
    int kp = sc(18, 1072, w);
    int kg = sc(8, 1072, w);
    if (kg < 4) kg = 4;
    int kin_h = sc(82, 1448, h);
    l->kb_card = (SK_Rect){ kx, ky, kw, kh };
    l->kb_input = (SK_Rect){ kx + kp, ky + sc(78, 1448, h), kw - kp * 2, kin_h };
    int krow_y = l->kb_input.y + kin_h + sc(22, 1448, h);
    int key_h = sc(86, 1448, h);
    int key_w = (kw - kp * 2 - 9 * kg) / 10;
    for (int r = 0; r < 4; r++) {
        for (int col = 0; col < 10; col++) {
            int xx = kx + kp + col * (key_w + kg);
            int ww = (col == 9) ? (kx + kw - kp - xx) : key_w;
            l->kb_keys[r][col] = (SK_Rect){ xx, krow_y + r * (key_h + kg), ww, key_h };
        }
    }
    int r4y = krow_y + 4 * (key_h + kg);
    int unit = kw - kp * 2 - 4 * kg;
    int w_shift  = (unit * 15) / 100;
    int w_space  = (unit * 33) / 100;
    int w_clear  = (unit * 16) / 100;
    int w_cancel = (unit * 18) / 100;
    int w_ok     = unit - w_shift - w_space - w_clear - w_cancel;
    int curx = kx + kp;
    l->kb_shift  = (SK_Rect){ curx, r4y, w_shift, key_h };  curx += w_shift + kg;
    l->kb_space  = (SK_Rect){ curx, r4y, w_space, key_h };  curx += w_space + kg;
    l->kb_clear  = (SK_Rect){ curx, r4y, w_clear, key_h };  curx += w_clear + kg;
    l->kb_cancel = (SK_Rect){ curx, r4y, w_cancel, key_h }; curx += w_cancel + kg;
    l->kb_ok     = (SK_Rect){ curx, r4y, w_ok, key_h };

    /* ---- Editor Layout (reuses exact portrait board & numpad) ---- */
    l->ed_back = (SK_Rect){ pad_x + inner_w - sc(164, 1072, w), btn_y, sc(164, 1072, w), menu_h };
    l->ed_title_btn = (SK_Rect){ l->ed_back.x - sc(12, 1072, w) - sc(146, 1072, w),
                                 btn_y, sc(146, 1072, w), menu_h };
    int ed_gap = sc(10, 1072, w);
    if (ed_gap < 6) ed_gap = 6;
    int ed_tw = (board_px - 4 * ed_gap) / 5;
    for (int i = 0; i < 5; i++) {
        int x = bx + i * (ed_tw + ed_gap);
        int ww = (i == 4) ? (bx + board_px - x) : ed_tw;
        l->ed_toolbar[i] = (SK_Rect){ x, tb_y, ww, toolbar_h };
    }
    int ecw = (w * 82) / 100;
    int ech = sc(520, 1448, h);
    int ecx = (w - ecw) / 2;
    int ecy = (h - ech) / 2;
    int ecpad = sc(36, 1072, w);
    int ecbh = sc(84, 1448, h);
    int ecbgap = sc(16, 1072, w);
    int ecbw = (ecw - ecpad * 2 - ecbgap) / 2;
    l->ed_card = (SK_Rect){ ecx, ecy, ecw, ech };
    l->ed_play_now  = (SK_Rect){ ecx + ecpad, ecy + ech - ecpad - ecbh * 2 - sc(16, 1448, h),
                                 ecw - ecpad * 2, ecbh };
    l->ed_keep_edit = (SK_Rect){ ecx + ecpad, ecy + ech - ecpad - ecbh, ecbw, ecbh };
    l->ed_go_list   = (SK_Rect){ ecx + ecpad + ecbw + ecbgap, ecy + ech - ecpad - ecbh,
                                 ecw - ecpad * 2 - ecbw - ecbgap, ecbh };

    /* ---- Global Settings (AJUSTES) Screen ---- */
    l->o_back = (SK_Rect){ pad_x, pad_y + sc(10, 1448, h), nav_w, nav_h };
    int oy = l->o_back.y + nav_h + sc(46, 1448, h);
    int orow_h = sc(108, 1448, h);
    int ogap = sc(14, 1448, h);
    for (int i = 0; i < 7; i++) {
        l->o_rows[i] = (SK_Rect){ pad_x, oy + i * (orow_h + ogap), inner_w, orow_h };
    }
    int util_y = oy + 7 * (orow_h + ogap) + sc(30, 1448, h);
    int util_h = sc(84, 1448, h);
    l->o_quick_btn = (SK_Rect){ pad_x, util_y, inner_w, util_h };
    l->o_clean_screen = (SK_Rect){ pad_x, util_y + util_h + sc(16, 1448, h), inner_w, util_h };

    /* ---- In-Game Pause / Current-Puzzle Menu ---- */
    int gmw = (w * 84) / 100;
    int gmh = sc(780, 1448, h);
    int gmx = (w - gmw) / 2;
    int gmy = (h - gmh) / 2;
    int gmp = sc(34, 1072, w);
    int gmb_h = sc(86, 1448, h);
    int gmgap = sc(14, 1448, h);
    int gy = gmy + sc(184, 1448, h);
    l->gm_card = (SK_Rect){ gmx, gmy, gmw, gmh };
    l->gm_resume      = (SK_Rect){ gmx + gmp, gy, gmw - gmp * 2, gmb_h }; gy += gmb_h + gmgap;
    l->gm_restart     = (SK_Rect){ gmx + gmp, gy, gmw - gmp * 2, gmb_h }; gy += gmb_h + gmgap;
    l->gm_clear_notes = (SK_Rect){ gmx + gmp, gy, gmw - gmp * 2, gmb_h }; gy += gmb_h + gmgap;
    l->gm_solve       = (SK_Rect){ gmx + gmp, gy, gmw - gmp * 2, gmb_h }; gy += gmb_h + sc(42, 1448, h);
    int gmw2 = (gmw - gmp * 2 - gmgap) / 2;
    l->gm_settings = (SK_Rect){ gmx + gmp, gy, gmw2, gmb_h };
    l->gm_home     = (SK_Rect){ gmx + gmp + gmw2 + gmgap, gy, gmw - gmp * 2 - gmw2 - gmgap, gmb_h };

    /* ---- Victory Card ---- */
    int vw = (w * 82) / 100;
    int vh = sc(640, 1448, h);
    int vx = (w - vw) / 2;
    int vy = (h - vh) / 2;
    int vp = sc(40, 1072, w);
    int vb_h = sc(88, 1448, h);
    l->v_new  = (SK_Rect){ vx + vp, vy + vh - vp - vb_h * 2 - sc(18, 1448, h), vw - vp * 2, vb_h };
    int half_vw = (vw - vp * 2 - sc(16, 1072, w)) / 2;
    l->v_view = (SK_Rect){ vx + vp, vy + vh - vp - vb_h, half_vw, vb_h };
    l->v_menu = (SK_Rect){ vx + vp + half_vw + sc(16, 1072, w), vy + vh - vp - vb_h,
                           vw - vp * 2 - half_vw - sc(16, 1072, w), vb_h };
}

void sk_editor_reset(SK_Editor *ed) {
    memset(ed, 0, sizeof(*ed));
    ed->selected = 40;
    ed->edit_index = -1;
    snprintf(ed->status, sizeof(ed->status),
             "Toca casillas y coloca pistas (mín. 17) · Se guarda en /mnt/us/sudokus/");
}

void sk_kb_open(SK_Browser *br, SK_KbPurpose purpose, const char *prompt, const char *initial) {
    br->modal = SK_MOD_KEYBOARD;
    br->kb.purpose = purpose;
    br->kb.uppercase = false;
    snprintf(br->kb.prompt, sizeof(br->kb.prompt), "%s", prompt ? prompt : "Escribir nombre");
    snprintf(br->kb.text, sizeof(br->kb.text), "%s", initial ? initial : "");
}

void sk_ui_init(SK_UI *ui, int w, int h) {
    memset(ui, 0, sizeof(*ui));
    ui->screen = SK_SCREEN_TITLE;
    sk_editor_reset(&ui->ed);
    sk_ui_layout(&ui->lay, w, h);
}

void sk_ui_set_status(SK_UI *ui, const char *msg) {
    snprintf(ui->status_msg, sizeof(ui->status_msg), "%s", msg ? msg : "");
    ui->status_dirty = true;
}

/* ---------- Game Board Rendering ---------- */

static void draw_header(SK_Canvas *c, const SK_Layout *l, const SK_Game *g) {
    int title_h = sc(34, 1448, l->h);
    int sub_h = sc(21, 1448, l->h);
    int pad_r = l->timer_pill.x - l->header.x - sc(14, 1072, l->w);

    /* Title line: "SUDOKU" + vertical rule + puzzle title */
    sk_text_draw(c, l->header.x, l->header.y + sc(10, 1448, l->h), "SUDOKU", title_h, true, 0x00);
    int sw = sk_text_width("SUDOKU", title_h, true);
    int div_x = l->header.x + sw + sc(14, 1072, l->w);
    sk_fill_rect(c, div_x, l->header.y + sc(14, 1448, l->h), 2, sc(28, 1448, l->h), 0x88);

    int sub_title_h = sc(24, 1448, l->h);
    char clipped_title[48];
    snprintf(clipped_title, sizeof(clipped_title), "%s", g->title);
    int max_tw = pad_r - (div_x - l->header.x + sc(14, 1072, l->w));
    while (clipped_title[0] && sk_text_width(clipped_title, sub_title_h, false) > max_tw) {
        size_t len = strlen(clipped_title);
        if (len <= 3) break;
        /* Step back over UTF-8 continuation bytes */
        len--;
        while (len > 0 && ((unsigned char)clipped_title[len] & 0xC0) == 0x80) len--;
        clipped_title[len] = '\0';
    }
    sk_text_draw(c, div_x + sc(14, 1072, l->w), l->header.y + sc(17, 1448, l->h),
                 clipped_title, sub_title_h, false, 0x33);

    /* Subtitle stats */
    char stats[96];
    int filled = sk_count_filled(g->board);
    if (g->auto_solved) {
        snprintf(stats, sizeof(stats), "%d/81  ·  SOLUCIONADO AUTOMÁTICAMENTE", filled);
    } else if (g->notes_mode) {
        snprintf(stats, sizeof(stats), "%d/81  ·  PISTAS: %d  ·  MODO NOTAS ACTIVO", filled, g->hints_used);
    } else if (g->opts.error_mode == SK_ERR_SOLUTION) {
        snprintf(stats, sizeof(stats), "%d/81  ·  PISTAS: %d  ·  ERRORES: %d",
                 filled, g->hints_used, g->mistakes_count);
    } else {
        snprintf(stats, sizeof(stats), "%d/81  ·  PISTAS: %d  ·  %s",
                 filled, g->hints_used, g->is_custom ? "PERSONALIZADO" : "ALEATORIO");
    }
    sk_text_draw(c, l->header.x, l->header.y + sc(54, 1448, l->h), stats, sub_h, false, 0x55);

    /* Timer pill */
    if (g->opts.show_timer) {
        int rad = sc(12, 1448, l->h);
        sk_fill_round_rect(c, l->timer_pill.x, l->timer_pill.y,
                           l->timer_pill.w, l->timer_pill.h, rad, 0xF4);
        sk_round_rect_outline(c, l->timer_pill.x, l->timer_pill.y,
                              l->timer_pill.w, l->timer_pill.h, rad, 2, 0x77);
        char tbuf[16];
        format_time(g->elapsed_sec, tbuf, sizeof(tbuf));
        sk_text_draw_aligned(c, l->timer_pill.x, l->timer_pill.y,
                             l->timer_pill.w, l->timer_pill.h,
                             tbuf, sc(26, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);
    }

    /* Quick settings gear button */
    int mrad = sc(12, 1448, l->h);
    sk_fill_round_rect(c, l->btn_quick.x, l->btn_quick.y, l->btn_quick.w, l->btn_quick.h, mrad, 0xFF);
    sk_round_rect_outline(c, l->btn_quick.x, l->btn_quick.y, l->btn_quick.w, l->btn_quick.h, mrad, 2, 0x11);
    int gsz = (l->btn_quick.h * 56) / 100;
    sk_draw_icon(c, SK_ICON_GEAR, l->btn_quick.x + (l->btn_quick.w - gsz) / 2,
                 l->btn_quick.y + (l->btn_quick.h - gsz) / 2, gsz, 0x11);

    /* Menu button */
    sk_fill_round_rect(c, l->btn_menu.x, l->btn_menu.y, l->btn_menu.w, l->btn_menu.h, mrad, 0xFF);
    sk_round_rect_outline(c, l->btn_menu.x, l->btn_menu.y, l->btn_menu.w, l->btn_menu.h, mrad, 2, 0x11);
    int icon_sz = sc(28, 1448, l->h);
    int mtxt_h = sc(22, 1448, l->h);
    int mtxt_w = sk_text_width("MENÚ", mtxt_h, true);
    int total_mw = icon_sz + sc(8, 1072, l->w) + mtxt_w;
    int mx = l->btn_menu.x + (l->btn_menu.w - total_mw) / 2;
    sk_draw_icon(c, SK_ICON_MENU, mx, l->btn_menu.y + (l->btn_menu.h - icon_sz) / 2, icon_sz, 0x11);
    sk_text_draw_aligned(c, mx + icon_sz + sc(8, 1072, l->w), l->btn_menu.y,
                         mtxt_w, l->btn_menu.h, "MENÚ", mtxt_h, true, 0x11, SK_ALIGN_LEFT);

    /* Subtle hairline under header */
    sk_fill_rect(c, l->header.x, l->header.y + l->header.h - 1, l->header.w, 1, 0xCC);
}

static void draw_board(SK_Canvas *c, const SK_Layout *l, const SK_Game *g) {
    int bx = l->board.x;
    int by = l->board.y;
    int cs = l->cell_sz;
    int bp = l->board.w;
    int sel = g->selected;
    int sel_r = (sel >= 0) ? sel / 9 : -1;
    int sel_c = (sel >= 0) ? sel % 9 : -1;
    int sel_b = (sel >= 0) ? (sel_r / 3) * 3 + (sel_c / 3) : -1;
    int sel_val = (sel >= 0) ? g->board[sel] : 0;
    bool du_mode = (g->opts.refresh_mode == 0);
    bool du4_mode = (g->opts.refresh_mode == 1);

    int main_digit_given_h = (cs * 63) / 100;
    int main_digit_user_h  = (cs * 61) / 100;
    int mini_digit_h       = (cs * 23) / 100;
    if (mini_digit_h < 12) mini_digit_h = 12;

    /* 1. Cell backgrounds + content */
    for (int i = 0; i < SK_CELLS; i++) {
        int r = i / 9;
        int col = i % 9;
        int b = (r / 3) * 3 + (col / 3);
        int cx = bx + col * cs;
        int cy = by + r * cs;

        bool is_sel = (i == sel);
        bool is_peer = (sel >= 0 && !is_sel && (r == sel_r || col == sel_c || b == sel_b));
        bool is_same = (g->opts.highlight_same && sel_val > 0 && g->board[i] == sel_val && !is_sel);
        bool is_err = sk_game_cell_error(g, i);
        bool is_given = (g->given[i] != 0);

        /* Fill tailored for E-Ink waveform clarity */
        uint8_t bg = 0xFF;
        if (du_mode) {
            sk_fill_rect(c, cx, cy, cs, cs, 0xFF);
            if (is_peer && !is_same) {
                sk_fill_dots(c, cx + 2, cy + 2, cs - 4, cs - 4, (cs > 80 ? 12 : 9), 1, 0x00);
            }
            if (is_same) {
                int ins = 3;
                sk_rect_outline(c, cx + ins, cy + ins, cs - ins * 2, cs - ins * 2, 2, 0x00);
            }
        } else if (du4_mode) {
            if (is_sel)       bg = 0xFF;
            else if (is_same) bg = 0xB8;
            else if (is_peer) bg = 0xFF;
            sk_fill_rect(c, cx, cy, cs, cs, bg);
            if (is_peer && !is_same) {
                sk_fill_dots(c, cx + 2, cy + 2, cs - 4, cs - 4, (cs > 80 ? 10 : 8), 2, 0xAA);
            }
        } else {
            /* GL16 smooth 16-level editorial paper tones */
            if (is_sel)       bg = 0xC6;
            else if (is_same) bg = 0xD6;
            else if (is_peer) bg = 0xEE;
            sk_fill_rect(c, cx, cy, cs, cs, bg);
        }

        if (is_err) {
            int tri = cs / 4;
            if (tri < 14) tri = 14;
            int ins_e = is_sel ? (cs / 24 + 1) : 0;
            if (ins_e > 6) ins_e = 6;
            sk_fill_hatch(c, cx + 2, cy + 2, cs - 4, cs - 4, 11, du_mode ? 0x00 : 0x88);
            /* Re-clear digit core slightly so error numeral stays super readable */
            if (g->board[i] != 0) {
                int pad_c = cs / 6;
                sk_fill_round_rect(c, cx + pad_c, cy + pad_c, cs - pad_c * 2, cs - pad_c * 2,
                                   cs / 8, is_sel ? 0xD8 : 0xF5);
            }
            int tx = cx + cs - ins_e;
            int ty = cy + ins_e;
            sk_fill_triangle(c, tx - tri, ty, tx, ty, tx, ty + tri, 0x00);
            /* Tiny crisp exclamation bar centered neatly inside warning corner */
            if (tri >= 18) {
                int bar_h = tri / 3;
                int ex = tx - tri / 3;
                int ey = ty + tri / 10 + 1;
                sk_fill_rect(c, ex, ey, 2, bar_h, 0xFF);
                sk_fill_rect(c, ex, ey + bar_h + 2, 2, 2, 0xFF);
            }
        }

        if (g->board[i] != 0) {
            uint8_t fg = is_given ? 0x00 : (du_mode ? 0x00 : 0x22);
            int px_h = is_given ? main_digit_given_h : main_digit_user_h;
            sk_digit_draw_center(c, cx, cy, cs, cs, g->board[i], px_h, is_given, fg);

            /* Subtle printed-ink clue distinction for user-entered digits in DU mode */
            if (!is_given && du_mode) {
                int dot_r = 2;
                sk_fill_circle(c, cx + cs / 2, cy + cs - 8, dot_r, 0x00);
            }
            /* Subtle tiny corner pin on given clues in GL16/DU4 when not selected?
               Weight contrast (Bold 0x00 vs Regular 0x22) already reads beautifully! */
        } else if (g->notes[i] != 0) {
            /* Small corner guide numbers (3x3 mini-grid tucked neatly inside cell) */
            int npad = cs / 16;
            if (npad < 3) npad = 3;
            int inner = cs - npad * 2;
            int slot_sz = inner / 3;
            int off_extra = (inner - slot_sz * 3) / 2;

            for (int d = 1; d <= 9; d++) {
                if (!(g->notes[i] & (1u << d))) continue;
                int sr = (d - 1) / 3;
                int scol = (d - 1) % 3;
                int sx = cx + npad + off_extra + scol * slot_sz;
                int sy = cy + npad + off_extra + sr * slot_sz;
                bool match = (g->opts.highlight_same && sel_val == d);

                if (match) {
                    int bsz = slot_sz - 2;
                    if (bsz < 10) bsz = 10;
                    int bpx = sx + (slot_sz - bsz) / 2;
                    int bpy = sy + (slot_sz - bsz) / 2;
                    sk_fill_round_rect(c, bpx, bpy, bsz, bsz, bsz / 4, du_mode ? 0x00 : 0x22);
                    sk_digit_draw_center(c, sx, sy, slot_sz, slot_sz, d,
                                         mini_digit_h, true, 0xFF);
                } else {
                    sk_digit_draw_center(c, sx, sy, slot_sz, slot_sz, d,
                                         mini_digit_h, false, du_mode ? 0x00 : 0x33);
                }
            }
        }
    }

    /* 2. Crisp thin cell grid lines */
    uint8_t thin_col = du_mode ? 0x00 : 0x7A;
    for (int i = 1; i < 9; i++) {
        if (i % 3 == 0) continue;
        if (du_mode) {
            /* Dotted thin divider for maximum 1-bit readability */
            for (int k = 0; k < bp; k += 4) {
                sk_fill_rect(c, bx + i * cs, by + k, 1, 2, 0x00);
                sk_fill_rect(c, bx + k, by + i * cs, 2, 1, 0x00);
            }
        } else {
            sk_fill_rect(c, bx + i * cs, by, 1, bp, thin_col);
            sk_fill_rect(c, bx, by + i * cs, bp, 1, thin_col);
        }
    }

    /* 3. Bold 3x3 box dividers */
    int box_t = cs / 30;
    if (box_t < 2) box_t = 2;
    if (box_t > 5) box_t = 5;
    for (int i = 3; i < 9; i += 3) {
        sk_fill_rect(c, bx + i * cs - box_t / 2, by, box_t, bp, 0x00);
        sk_fill_rect(c, bx, by + i * cs - box_t / 2, bp, box_t, 0x00);
    }

    /* 4. Crisp outer board frame */
    int out_t = cs / 22;
    if (out_t < 3) out_t = 3;
    if (out_t > 7) out_t = 7;
    sk_rect_outline(c, bx - out_t / 2, by - out_t / 2, bp + out_t, bp + out_t, out_t, 0x00);

    /* 5. Selected cell crisp inset focus frame (drawn on top of grid lines!) */
    if (sel >= 0 && sel < SK_CELLS) {
        int sr = sel / 9, sc_i = sel % 9;
        int sx = bx + sc_i * cs;
        int sy = by + sr * cs;
        int ft = cs / 24;
        if (ft < 3) ft = 3;
        if (ft > 6) ft = 6;
        sk_rect_outline(c, sx, sy, cs + 1, cs + 1, ft, 0x00);

        /* Tiny inner white hairline inside thick black frame for extra pop */
        if (ft >= 4 && !g->notes_mode) {
            sk_rect_outline(c, sx + ft, sy + ft, cs + 1 - ft * 2, cs + 1 - ft * 2, 1, 0xFF);
        }
        /* When in NOTES mode, draw miniature corner brackets inside selected empty cell */
        if (g->notes_mode && g->board[sel] == 0) {
            int brk = cs / 6;
            int ins = ft + 2;
            int bt = 2;
            sk_fill_rect(c, sx + ins, sy + ins, brk, bt, 0x00);
            sk_fill_rect(c, sx + ins, sy + ins, bt, brk, 0x00);
            sk_fill_rect(c, sx + cs - ins - brk, sy + ins, brk, bt, 0x00);
            sk_fill_rect(c, sx + cs - ins - bt, sy + ins, bt, brk, 0x00);
            sk_fill_rect(c, sx + ins, sy + cs - ins - bt, brk, bt, 0x00);
            sk_fill_rect(c, sx + ins, sy + cs - ins - brk, bt, brk, 0x00);
            sk_fill_rect(c, sx + cs - ins - brk, sy + cs - ins - bt, brk, bt, 0x00);
            sk_fill_rect(c, sx + cs - ins - bt, sy + cs - ins - brk, bt, brk, 0x00);
        }
    }
}

static void draw_toolbar(SK_Canvas *c, const SK_Layout *l, const SK_Game *g, bool solving) {
    static const SK_Icon icons[7] = {
        SK_ICON_UNDO, SK_ICON_ERASE, SK_ICON_PENCIL,
        SK_ICON_AUTO, SK_ICON_HINT, SK_ICON_SOLVE, SK_ICON_CLEAR
    };
    static const char *labels[7] = {
        "DESH.", "BORRAR", "NOTAS", "AUTO", "PISTA", "RESOLV.", "LIMPIAR"
    };
    static const char *short_labels[7] = {
        "DESH", "BORR", "NOTA", "AUTO", "PIST", "SOLV", "LIMP"
    };
    bool use_short = (l->w < 740);
    int icon_sz = sc(28, 1448, l->h);
    int txt_h = sc(17, 1448, l->h);
    if (txt_h < 11) txt_h = 11;
    int rad = sc(14, 1448, l->h);

    for (int i = 0; i < 7; i++) {
        SK_Rect r = l->toolbar[i];
        bool active = (i == 2 && g->notes_mode && !solving) || (i == 5 && solving);
        bool disabled = (solving && i != 5) || (!solving && i == 0 && g->undo_len <= 0);

        uint8_t bg = active ? 0x11 : (disabled ? 0xF5 : 0xFF);
        uint8_t border = active ? 0x00 : (disabled ? 0xBB : 0x44);
        uint8_t fg = active ? 0xFF : (disabled ? 0x99 : 0x11);

        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, active ? 3 : 2, border);

        int ix = r.x + (r.w - icon_sz) / 2;
        int iy = r.y + (r.h - icon_sz - txt_h - sc(6, 1448, l->h)) / 2;
        sk_draw_icon(c, icons[i], ix, iy, icon_sz, fg);

        const char *lbl = use_short ? short_labels[i] : labels[i];
        sk_text_draw_aligned(c, r.x, iy + icon_sz + sc(4, 1448, l->h), r.w, txt_h + 2,
                             lbl, txt_h, active || i == 2, fg, SK_ALIGN_CENTER);

        if (i == 2 && g->notes_mode && !solving) {
            int dr = sc(6, 1448, l->h);
            sk_fill_circle(c, r.x + r.w - dr - sc(10, 1072, l->w), r.y + dr + sc(8, 1448, l->h), dr, 0xFF);
        }
    }
}

static void draw_solve_panel(SK_Canvas *c, const SK_Layout *l, const SK_UI *ui, const SK_Game *g) {
    SK_Rect p = l->solve_panel;
    int rad = sc(16, 1448, l->h);
    bool du_mode = (g->opts.refresh_mode == 0);
    sk_fill_round_rect(c, p.x, p.y, p.w, p.h, rad, du_mode ? 0xFF : 0xF5);
    sk_round_rect_outline(c, p.x, p.y, p.w, p.h, rad, 3, 0x11);

    int pct = ui->solve_pct;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;

    /* Status line + bold percentage above bar */
    int top_y = p.y + sc(22, 1448, l->h);
    int pct_h = sc(38, 1448, l->h);
    int msg_h = sc(23, 1448, l->h);
    char pbuf[16];
    snprintf(pbuf, sizeof(pbuf), "%d%%", pct);

    int pct_w = sk_text_width("100%", pct_h, true) + sc(8, 1072, l->w);
    sk_text_draw_aligned(c, l->solve_bar.x, top_y, l->solve_bar.w - pct_w, pct_h,
                         ui->solve_text[0] ? ui->solve_text : "Solucionando puzzle...",
                         msg_h, false, 0x22, SK_ALIGN_LEFT);
    sk_text_draw_aligned(c, l->solve_bar.x + l->solve_bar.w - pct_w, top_y, pct_w, pct_h,
                         pbuf, pct_h, true, 0x00, SK_ALIGN_RIGHT);

    /* Crisp rounded progress bar */
    SK_Rect b = l->solve_bar;
    int brad = b.h / 2;
    sk_fill_round_rect(c, b.x, b.y, b.w, b.h, brad, 0xFF);
    sk_round_rect_outline(c, b.x, b.y, b.w, b.h, brad, 2, 0x11);
    int fill_pad = 3;
    int inner_w = b.w - fill_pad * 2;
    int fill_w = (inner_w * pct) / 100;
    if (pct > 0 && fill_w < b.h - fill_pad * 2) fill_w = b.h - fill_pad * 2;
    if (fill_w > inner_w) fill_w = inner_w;
    if (fill_w > 0) {
        sk_fill_round_rect(c, b.x + fill_pad, b.y + fill_pad,
                           fill_w, b.h - fill_pad * 2, (b.h - fill_pad * 2) / 2, 0x11);
    }

    /* Prominent CANCELAR button */
    SK_Rect cb = l->solve_cancel;
    sk_fill_round_rect(c, cb.x, cb.y, cb.w, cb.h, sc(14, 1448, l->h), 0xFF);
    sk_round_rect_outline(c, cb.x, cb.y, cb.w, cb.h, sc(14, 1448, l->h), 3, 0x11);
    sk_text_draw_aligned(c, cb.x, cb.y, cb.w, cb.h, "CANCELAR",
                         sc(25, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
}

static void draw_solve_confirm(SK_Canvas *c, const SK_Layout *l) {
    sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);
    SK_Rect card = l->sc_card;
    int rad = sc(22, 1448, l->h);
    sk_fill_round_rect(c, card.x + 8, card.y + 8, card.w, card.h, rad, 0x33);
    sk_fill_round_rect(c, card.x, card.y, card.w, card.h, rad, 0xFF);
    sk_round_rect_outline(c, card.x, card.y, card.w, card.h, rad, 4, 0x00);

    sk_text_draw_aligned(c, card.x, card.y + sc(42, 1448, l->h), card.w, sc(48, 1448, l->h),
                         "¿RESOLVER ESTE PUZZLE?", sc(36, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, card.x + sc(28, 1072, l->w), card.y + sc(108, 1448, l->h),
                         card.w - sc(56, 1072, l->w), sc(36, 1448, l->h),
                         "Rellenará las casillas paso a paso mostrando su progreso.",
                         sc(24, 1448, l->h), false, 0x33, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, card.x + sc(28, 1072, l->w), card.y + sc(148, 1448, l->h),
                         card.w - sc(56, 1072, l->w), sc(34, 1448, l->h),
                         "Al terminar podrás revertirlo con DESH. o cancelar antes.",
                         sc(22, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);

    int brad = sc(14, 1448, l->h);
    sk_fill_round_rect(c, l->sc_cancel.x, l->sc_cancel.y, l->sc_cancel.w, l->sc_cancel.h, brad, 0xFF);
    sk_round_rect_outline(c, l->sc_cancel.x, l->sc_cancel.y, l->sc_cancel.w, l->sc_cancel.h, brad, 2, 0x22);
    sk_text_draw_aligned(c, l->sc_cancel.x, l->sc_cancel.y, l->sc_cancel.w, l->sc_cancel.h,
                         "CANCELAR", sc(26, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);

    sk_fill_round_rect(c, l->sc_confirm.x, l->sc_confirm.y, l->sc_confirm.w, l->sc_confirm.h, brad, 0x11);
    sk_text_draw_aligned(c, l->sc_confirm.x, l->sc_confirm.y, l->sc_confirm.w, l->sc_confirm.h,
                         "RESOLVER", sc(26, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);
}

static void draw_numpad(SK_Canvas *c, const SK_Layout *l, const SK_Game *g) {
    int rad = sc(14, 1448, l->h);
    int main_h = (l->numpad[0].h * 48) / 100;
    int note_h = (l->numpad[0].h * 38) / 100;
    int cnt_h = (l->numpad[0].h * 18) / 100;
    if (cnt_h < 10) cnt_h = 10;

    bool sel_empty = (g->selected >= 0 && g->board[g->selected] == 0 && g->given[g->selected] == 0);
    uint16_t sel_notes = sel_empty ? g->notes[g->selected] : 0;

    for (int d = 1; d <= 9; d++) {
        SK_Rect r = l->numpad[d - 1];
        int placed = sk_game_digit_count(g, d);
        int left = 9 - placed;
        bool complete = sk_game_digit_complete(g, d);
        bool noted_here = (g->notes_mode && sel_empty && (sel_notes & (1u << d)));

        if (complete && !g->notes_mode) {
            sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, 0xF2);
            sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 1, 0xBB);
            sk_digit_draw_center(c, r.x, r.y - sc(10, 1448, l->h), r.w, r.h, d, main_h, false, 0xAA);
            int csz = sc(20, 1448, l->h);
            sk_draw_icon(c, SK_ICON_CHECK, r.x + (r.w - csz) / 2,
                         r.y + r.h - csz - sc(10, 1448, l->h), csz, 0x88);
            continue;
        }

        if (g->notes_mode) {
            uint8_t bg = noted_here ? 0x18 : 0xFA;
            uint8_t fg = noted_here ? 0xFF : 0x22;
            sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
            if (noted_here) {
                sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 3, 0x00);
            } else {
                sk_round_rect_dashed(c, r.x, r.y, r.w, r.h, sc(10, 1448, l->h), 2, sc(7, 1072, l->w), 0x33);
            }
            sk_digit_draw_center(c, r.x, r.y - sc(10, 1448, l->h), r.w, r.h, d, note_h, noted_here, fg);
            sk_text_draw_aligned(c, r.x, r.y + r.h - cnt_h - sc(12, 1448, l->h),
                                 r.w, cnt_h + 2, noted_here ? "QUITA" : "NOTA",
                                 sc(13, 1448, l->h), false, noted_here ? 0xDD : 0x55, SK_ALIGN_CENTER);
        } else {
            sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, 0xFF);
            sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, 0x1A);
            sk_digit_draw_center(c, r.x, r.y - sc(12, 1448, l->h), r.w, r.h, d, main_h, true, 0x00);
            char cbuf[8];
            if (left > 0) snprintf(cbuf, sizeof(cbuf), "%d", left);
            else snprintf(cbuf, sizeof(cbuf), "!");
            sk_text_draw_aligned(c, r.x, r.y + r.h - cnt_h - sc(10, 1448, l->h),
                                 r.w - sc(10, 1072, l->w), cnt_h + 2,
                                 cbuf, cnt_h, false, left < 0 ? 0x00 : 0x66, SK_ALIGN_RIGHT);
        }
    }
}

static void draw_footer(SK_Canvas *c, const SK_Layout *l, const SK_UI *ui, const SK_Game *g) {
    const char *msg = ui->status_msg[0] ? ui->status_msg
                      : (g->notes_mode ? "MODO NOTAS: toca 1-9 para poner o quitar guías en las esquinas"
                                       : "Toca una casilla y elige un número  ·  NOTAS activa las guías pequeñas");
    int fh = sc(19, 1448, l->h);
    if (fh < 11) fh = 11;
    sk_text_draw_aligned(c, l->footer.x, l->footer.y, l->footer.w, l->footer.h,
                         msg, fh, false, 0x55, SK_ALIGN_LEFT);

    const char *wfm = (g->opts.refresh_mode == 0) ? "DU"
                    : (g->opts.refresh_mode == 1) ? "DU4" : "GL16";
    sk_text_draw_aligned(c, l->footer.x, l->footer.y, l->footer.w, l->footer.h,
                         wfm, fh, true, 0x66, SK_ALIGN_RIGHT);
}

/* ---------- Title Screen ---------- */

static void draw_mini_emblem(SK_Canvas *c, int cx, int cy, int size) {
    int cell = size / 3;
    int bp = cell * 3;
    int x = cx - bp / 2;
    int y = cy - bp / 2;
    sk_fill_round_rect(c, x - 6, y - 6, bp + 12, bp + 12, 10, 0xF0);
    sk_rect_outline(c, x, y, bp, bp, 4, 0x00);
    for (int i = 1; i < 3; i++) {
        sk_fill_rect(c, x + i * cell - 1, y, 2, bp, 0x33);
        sk_fill_rect(c, x, y + i * cell - 1, bp, 2, 0x33);
    }
    const int vals[9] = { 5, 0, 7, 0, 9, 0, 4, 0, 1 };
    for (int i = 0; i < 9; i++) {
        int rx = x + (i % 3) * cell;
        int ry = y + (i / 3) * cell;
        if (vals[i] > 0) {
            sk_digit_draw_center(c, rx, ry, cell, cell, vals[i], (cell * 62) / 100, true, 0x00);
        } else if (i == 1) {
            sk_digit_draw_center(c, rx + 4, ry + 4, cell / 2, cell / 2, 2, (cell * 30) / 100, false, 0x55);
            sk_digit_draw_center(c, rx + cell / 2 - 4, ry + cell / 2 - 4, cell / 2, cell / 2, 8, (cell * 30) / 100, false, 0x55);
        }
    }
}

static void draw_title(SK_Canvas *c, const SK_Layout *l, const SK_Game *g, const SK_PuzzleList *pl) {
    (void)pl;
    sk_clear(c, 0xFF);
    int m = sc(28, 1072, l->w);
    sk_round_rect_outline(c, m, m, l->w - m * 2, l->h - m * 2, sc(18, 1448, l->h), 3, 0x11);
    sk_round_rect_outline(c, m + 9, m + 9, l->w - (m + 9) * 2, l->h - (m + 9) * 2,
                          sc(14, 1448, l->h), 1, 0x99);

    draw_mini_emblem(c, l->w / 2, sc(160, 1448, l->h), sc(144, 1448, l->h));
    sk_text_draw_aligned(c, 0, sc(250, 1448, l->h), l->w, sc(84, 1448, l->h),
                         "SUDOKU", sc(78, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, 0, sc(328, 1448, l->h), l->w, sc(34, 1448, l->h),
                         "EDICIÓN E-INK  ·  MODO PORTRAIT", sc(22, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);

    int rad = sc(16, 1448, l->h);
    /* Continue button */
    if (g->active && !g->won && !g->auto_solved) {
        sk_fill_round_rect(c, l->t_continue.x, l->t_continue.y, l->t_continue.w, l->t_continue.h, rad, 0x11);
        char csub[64], tbuf[16];
        format_time(g->elapsed_sec, tbuf, sizeof(tbuf));
        snprintf(csub, sizeof(csub), "%s  ·  %d/81  ·  %s", g->title, sk_count_filled(g->board), tbuf);
        sk_text_draw_aligned(c, l->t_continue.x, l->t_continue.y + sc(16, 1448, l->h),
                             l->t_continue.w, sc(42, 1448, l->h),
                             "CONTINUAR PARTIDA", sc(32, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);
        sk_text_draw_aligned(c, l->t_continue.x, l->t_continue.y + sc(58, 1448, l->h),
                             l->t_continue.w, sc(30, 1448, l->h),
                             csub, sc(21, 1448, l->h), false, 0xDD, SK_ALIGN_CENTER);
    } else {
        sk_fill_round_rect(c, l->t_continue.x, l->t_continue.y, l->t_continue.w, l->t_continue.h, rad, 0xF2);
        sk_round_rect_outline(c, l->t_continue.x, l->t_continue.y, l->t_continue.w, l->t_continue.h, rad, 2, 0xBB);
        sk_text_draw_aligned(c, l->t_continue.x, l->t_continue.y, l->t_continue.w, l->t_continue.h,
                             "ELIGE UN NIVEL PARA COMENZAR", sc(24, 1448, l->h), false, 0x66, SK_ALIGN_CENTER);
    }

    /* Section label */
    sk_text_draw_aligned(c, l->t_diff[0].x, l->t_diff[0].y - sc(44, 1448, l->h),
                         l->t_continue.w, sc(28, 1448, l->h),
                         "NUEVO PUZZLE ALEATORIO (SOLUCIÓN ÚNICA)",
                         sc(20, 1448, l->h), true, 0x44, SK_ALIGN_LEFT);

    static const char *dnames[4] = { "FÁCIL", "MEDIO", "DIFÍCIL", "EXPERTO" };
    static const char *dsubs[4]  = {
        "Singles · ~40 pistas",
        "Lógica media · ~34 pistas",
        "Pares y bloqueos · ~29 pistas",
        "Avanzado · ~25 pistas"
    };
    for (int i = 0; i < 4; i++) {
        SK_Rect r = l->t_diff[i];
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, 0xFF);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2 + (i >= 2 ? 1 : 0), 0x11);
        /* Difficulty meter dots */
        int dot_r = sc(6, 1448, l->h);
        int dot_y = r.y + sc(22, 1448, l->h);
        for (int k = 0; k < 4; k++) {
            int dx = r.x + r.w - sc(24, 1072, l->w) - (3 - k) * sc(18, 1072, l->w);
            if (k <= i) sk_fill_circle(c, dx, dot_y, dot_r, 0x11);
            else sk_circle_outline(c, dx, dot_y, dot_r, 2, 0x88);
        }
        sk_text_draw(c, r.x + sc(24, 1072, l->w), r.y + sc(22, 1448, l->h),
                     dnames[i], sc(34, 1448, l->h), true, 0x00);
        sk_text_draw(c, r.x + sc(24, 1072, l->w), r.y + sc(68, 1448, l->h),
                     dsubs[i], sc(20, 1448, l->h), false, 0x55);
    }

    /* Custom puzzles & Create buttons */
    char pbtn[64];
    snprintf(pbtn, sizeof(pbtn), "MIS SUDOKUS");
    sk_fill_round_rect(c, l->t_puzzles.x, l->t_puzzles.y, l->t_puzzles.w, l->t_puzzles.h, rad, 0xF0);
    sk_round_rect_outline(c, l->t_puzzles.x, l->t_puzzles.y, l->t_puzzles.w, l->t_puzzles.h, rad, 2, 0x22);
    sk_text_draw_aligned(c, l->t_puzzles.x, l->t_puzzles.y, l->t_puzzles.w, l->t_puzzles.h,
                         pbtn, sc(26, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);

    sk_fill_round_rect(c, l->t_create.x, l->t_create.y, l->t_create.w, l->t_create.h, rad, 0xFF);
    sk_round_rect_outline(c, l->t_create.x, l->t_create.y, l->t_create.w, l->t_create.h, rad, 3, 0x11);
    sk_text_draw_aligned(c, l->t_create.x, l->t_create.y, l->t_create.w, l->t_create.h,
                         "+ CREAR SUDOKU", sc(26, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);

    /* Global settings & Quit */
    sk_fill_round_rect(c, l->t_options.x, l->t_options.y, l->t_options.w, l->t_options.h, rad, 0xFF);
    sk_round_rect_outline(c, l->t_options.x, l->t_options.y, l->t_options.w, l->t_options.h, rad, 2, 0x22);
    sk_text_draw_aligned(c, l->t_options.x, l->t_options.y, l->t_options.w, l->t_options.h,
                         "AJUSTES", sc(28, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);

    sk_fill_round_rect(c, l->t_quit.x, l->t_quit.y, l->t_quit.w, l->t_quit.h, rad, 0xFF);
    sk_round_rect_outline(c, l->t_quit.x, l->t_quit.y, l->t_quit.w, l->t_quit.h, rad, 2, 0x66);
    sk_text_draw_aligned(c, l->t_quit.x, l->t_quit.y, l->t_quit.w, l->t_quit.h,
                         "SALIR", sc(28, 1448, l->h), false, 0x33, SK_ALIGN_CENTER);

#ifndef APP_VERSION
#define APP_VERSION "1.2.0"
#endif
    sk_text_draw_aligned(c, 0, l->h - m - sc(64, 1448, l->h), l->w, sc(30, 1448, l->h),
                         "v" APP_VERSION "  ·  Puzzles (.txt / .sdm / .sdk) en /mnt/us/sudokus/",
                         sc(20, 1448, l->h), true, 0x44, SK_ALIGN_CENTER);
}

/* ---------- Custom Puzzles Browser ---------- */

static void draw_nav_button(SK_Canvas *c, SK_Rect r, SK_Icon icon, const char *label,
                            bool enabled, int h_ref) {
    int rad = sc(14, 1448, h_ref);
    sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, enabled ? 0xFF : 0xF5);
    sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, enabled ? 0x11 : 0xBB);
    uint8_t fg = enabled ? 0x11 : 0x99;
    int th = sc(24, 1448, h_ref);
    if (icon != SK_ICON_NONE) {
        int isz = sc(28, 1448, h_ref);
        int tw = sk_text_width(label, th, true);
        int sx = r.x + (r.w - isz - 10 - tw) / 2;
        sk_draw_icon(c, icon, sx, r.y + (r.h - isz) / 2, isz, fg);
        sk_text_draw_aligned(c, sx + isz + 10, r.y, tw, r.h, label, th, true, fg, SK_ALIGN_LEFT);
    } else {
        sk_text_draw_aligned(c, r.x, r.y, r.w, r.h, label, th, true, fg, SK_ALIGN_CENTER);
    }
}

static void clip_utf8_text(char *dst, size_t dst_sz, const char *src, int px_h, bool bold, int max_w) {
    snprintf(dst, dst_sz, "%s", src ? src : "");
    while (dst[0] && sk_text_width(dst, px_h, bold) > max_w) {
        size_t len = strlen(dst);
        if (len <= 2) break;
        len--;
        while (len > 0 && ((unsigned char)dst[len] & 0xC0) == 0x80) len--;
        dst[len] = '\0';
    }
}

static void format_size(uint64_t bytes, char *buf, size_t sz) {
    if (bytes < 1024) snprintf(buf, sz, "%llu B", (unsigned long long)bytes);
    else if (bytes < 1024 * 1024) snprintf(buf, sz, "%.1f KB", (double)bytes / 1024.0);
    else snprintf(buf, sz, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
}

static const char *const KB_ROWS_UPPER[4] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL-",
    "ZXCVBNM_.\b"
};
static const char *const KB_ROWS_LOWER[4] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl-",
    "zxcvbnm_.\b"
};

static void draw_modal_backdrop(SK_Canvas *c) {
    sk_fill_dots(c, 0, 0, c->w, c->h, 6, 2, 0x88);
}

static void draw_browser_modals(SK_Canvas *c, const SK_UI *ui, const SK_PuzzleList *pl) {
    const SK_Layout *l = &ui->lay;
    const SK_Browser *br = &ui->br;
    if (br->modal == SK_MOD_NONE) return;

    draw_modal_backdrop(c);
    int rad = sc(16, 1448, l->h);

    if (br->modal == SK_MOD_KEYBOARD) {
        SK_Rect card = l->kb_card;
        sk_fill_round_rect(c, card.x + 8, card.y + 8, card.w, card.h, rad, 0x33);
        sk_fill_round_rect(c, card.x, card.y, card.w, card.h, rad, 0xFF);
        sk_round_rect_outline(c, card.x, card.y, card.w, card.h, rad, 4, 0x00);

        sk_text_draw_aligned(c, card.x + 20, card.y + sc(18, 1448, l->h),
                             card.w - 40, sc(46, 1448, l->h),
                             br->kb.prompt, sc(30, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);

        sk_fill_round_rect(c, l->kb_input.x, l->kb_input.y, l->kb_input.w, l->kb_input.h, sc(12, 1448, l->h), 0xF5);
        sk_round_rect_outline(c, l->kb_input.x, l->kb_input.y, l->kb_input.w, l->kb_input.h, sc(12, 1448, l->h), 3, 0x11);
        char show[SK_KB_MAX_LEN + 4];
        snprintf(show, sizeof(show), "%s|", br->kb.text);
        sk_text_draw_aligned(c, l->kb_input.x + sc(20, 1072, l->w), l->kb_input.y,
                             l->kb_input.w - sc(40, 1072, l->w), l->kb_input.h,
                             show, sc(30, 1448, l->h), true, 0x00, SK_ALIGN_LEFT);

        const char *const *rows = br->kb.uppercase ? KB_ROWS_UPPER : KB_ROWS_LOWER;
        int krad = sc(10, 1448, l->h);
        int kh_txt = sc(30, 1448, l->h);
        for (int r = 0; r < 4; r++) {
            for (int col = 0; col < 10; col++) {
                SK_Rect kr = l->kb_keys[r][col];
                char ch = rows[r][col];
                bool is_bs = (ch == '\b');
                sk_fill_round_rect(c, kr.x, kr.y, kr.w, kr.h, krad, is_bs ? 0xEE : 0xFF);
                sk_round_rect_outline(c, kr.x, kr.y, kr.w, kr.h, krad, 2, 0x22);
                if (is_bs) {
                    int isz = sc(30, 1448, l->h);
                    sk_draw_icon(c, SK_ICON_BACK, kr.x + (kr.w - isz) / 2, kr.y + (kr.h - isz) / 2, isz, 0x00);
                } else {
                    char s[2] = { ch, '\0' };
                    sk_text_draw_aligned(c, kr.x, kr.y, kr.w, kr.h, s, kh_txt, true, 0x00, SK_ALIGN_CENTER);
                }
            }
        }
        int sm = sc(21, 1448, l->h);
        sk_fill_round_rect(c, l->kb_shift.x, l->kb_shift.y, l->kb_shift.w, l->kb_shift.h, krad,
                           br->kb.uppercase ? 0x11 : 0xEE);
        sk_round_rect_outline(c, l->kb_shift.x, l->kb_shift.y, l->kb_shift.w, l->kb_shift.h, krad, 2, 0x11);
        sk_text_draw_aligned(c, l->kb_shift.x, l->kb_shift.y, l->kb_shift.w, l->kb_shift.h,
                             br->kb.uppercase ? "ABC" : "abc", sm, true,
                             br->kb.uppercase ? 0xFF : 0x00, SK_ALIGN_CENTER);

        sk_fill_round_rect(c, l->kb_space.x, l->kb_space.y, l->kb_space.w, l->kb_space.h, krad, 0xFF);
        sk_round_rect_outline(c, l->kb_space.x, l->kb_space.y, l->kb_space.w, l->kb_space.h, krad, 2, 0x22);
        sk_text_draw_aligned(c, l->kb_space.x, l->kb_space.y, l->kb_space.w, l->kb_space.h,
                             "ESPACIO", sm, false, 0x22, SK_ALIGN_CENTER);

        sk_fill_round_rect(c, l->kb_clear.x, l->kb_clear.y, l->kb_clear.w, l->kb_clear.h, krad, 0xEE);
        sk_round_rect_outline(c, l->kb_clear.x, l->kb_clear.y, l->kb_clear.w, l->kb_clear.h, krad, 2, 0x44);
        sk_text_draw_aligned(c, l->kb_clear.x, l->kb_clear.y, l->kb_clear.w, l->kb_clear.h,
                             "VACIAR", sm, false, 0x22, SK_ALIGN_CENTER);

        sk_fill_round_rect(c, l->kb_cancel.x, l->kb_cancel.y, l->kb_cancel.w, l->kb_cancel.h, krad, 0xFF);
        sk_round_rect_outline(c, l->kb_cancel.x, l->kb_cancel.y, l->kb_cancel.w, l->kb_cancel.h, krad, 2, 0x44);
        sk_text_draw_aligned(c, l->kb_cancel.x, l->kb_cancel.y, l->kb_cancel.w, l->kb_cancel.h,
                             "CANCEL.", sm, false, 0x22, SK_ALIGN_CENTER);

        sk_fill_round_rect(c, l->kb_ok.x, l->kb_ok.y, l->kb_ok.w, l->kb_ok.h, krad, 0x11);
        sk_text_draw_aligned(c, l->kb_ok.x, l->kb_ok.y, l->kb_ok.w, l->kb_ok.h,
                             "ACEPTAR", sm, true, 0xFF, SK_ALIGN_CENTER);
        return;
    }

    SK_Rect card = l->m_card;
    sk_fill_round_rect(c, card.x + 8, card.y + 8, card.w, card.h, rad, 0x33);
    sk_fill_round_rect(c, card.x, card.y, card.w, card.h, rad, 0xFF);
    sk_round_rect_outline(c, card.x, card.y, card.w, card.h, rad, 4, 0x00);

    if (br->modal == SK_MOD_ENTRY_MENU || br->modal == SK_MOD_PUZZLE_MENU) {
        bool is_pz = (br->modal == SK_MOD_PUZZLE_MENU);
        char heading[96] = "", sub[96] = "";
        if (is_pz && pl && br->sel_puzzle_idx >= 0 && br->sel_puzzle_idx < pl->count) {
            const SK_CustomPuzzle *p = &pl->items[br->sel_puzzle_idx];
            clip_utf8_text(heading, sizeof(heading), p->title, sc(32, 1448, l->h), true, card.w - 60);
            snprintf(sub, sizeof(sub), "%s  ·  %d pistas", sk_diff_label(p->difficulty), p->clues);
        } else if (!is_pz && br->sel_entry_idx >= 0 && br->sel_entry_idx < br->entries.count) {
            const SK_FsEntry *e = &br->entries.items[br->sel_entry_idx];
            clip_utf8_text(heading, sizeof(heading), e->name, sc(32, 1448, l->h), true, card.w - 60);
            snprintf(sub, sizeof(sub), e->is_dir ? "Carpeta" : "Archivo de puzzles");
        }
        sk_text_draw_aligned(c, card.x + 24, card.y + sc(38, 1448, l->h), card.w - 48, sc(46, 1448, l->h),
                             heading, sc(32, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
        sk_text_draw_aligned(c, card.x + 24, card.y + sc(90, 1448, l->h), card.w - 48, sc(34, 1448, l->h),
                             sub, sc(22, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);

        static const char *ent_labels[5] = { "ABRIR", "RENOMBRAR", "MOVER A CARPETA...", "ELIMINAR", "CANCELAR" };
        static const char *pz_labels[6]  = { "JUGAR", "EDITAR EN TABLERO", "RENOMBRAR", "MOVER A ARCHIVO...", "ELIMINAR", "CANCELAR" };
        int count = is_pz ? 6 : 5;
        const char *const *lbls = is_pz ? pz_labels : ent_labels;
        for (int i = 0; i < count; i++) {
            SK_Rect r = l->m_btns[i];
            bool primary = (i == 0);
            bool danger = (i == (is_pz ? 4 : 3));
            sk_fill_round_rect(c, r.x, r.y, r.w, r.h, sc(14, 1448, l->h),
                               primary ? 0x11 : (danger ? 0xF0 : 0xFF));
            sk_round_rect_outline(c, r.x, r.y, r.w, r.h, sc(14, 1448, l->h), danger ? 3 : 2,
                                  primary ? 0x00 : (danger ? 0x00 : 0x44));
            sk_text_draw_aligned(c, r.x, r.y, r.w, r.h, lbls[i], sc(26, 1448, l->h),
                                 primary || danger, primary ? 0xFF : 0x11, SK_ALIGN_CENTER);
        }
    } else if (br->modal == SK_MOD_CONFIRM_DEL) {
        char line1[96] = "", line2[128] = "";
        if (br->del_is_puzzle && pl && br->sel_puzzle_idx >= 0 && br->sel_puzzle_idx < pl->count) {
            snprintf(line1, sizeof(line1), "¿Eliminar '%s'?", pl->items[br->sel_puzzle_idx].title);
            snprintf(line2, sizeof(line2), "Se quitará este puzzle de %s.", br->cur_file_name);
        } else if (!br->del_is_puzzle && br->sel_entry_idx >= 0 && br->sel_entry_idx < br->entries.count) {
            const SK_FsEntry *e = &br->entries.items[br->sel_entry_idx];
            snprintf(line1, sizeof(line1), "¿Eliminar '%s'?", e->name);
            if (e->is_dir) {
                if (br->del_tree_count > 0)
                    snprintf(line2, sizeof(line2), "Contiene %d elementos que también se borrarán.", br->del_tree_count);
                else
                    snprintf(line2, sizeof(line2), "La carpeta está vacía.");
            } else {
                snprintf(line2, sizeof(line2), "Se eliminará el archivo de forma permanente.");
            }
        }
        sk_text_draw_aligned(c, card.x + 28, card.y + sc(160, 1448, l->h), card.w - 56, sc(52, 1448, l->h),
                             line1, sc(32, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
        sk_text_draw_aligned(c, card.x + 28, card.y + sc(224, 1448, l->h), card.w - 56, sc(44, 1448, l->h),
                             line2, sc(23, 1448, l->h), false, 0x44, SK_ALIGN_CENTER);

        SK_Rect b_del = l->m_btns[3];
        SK_Rect b_can = l->m_btns[4];
        sk_fill_round_rect(c, b_del.x, b_del.y, b_del.w, b_del.h, sc(14, 1448, l->h), 0x11);
        sk_text_draw_aligned(c, b_del.x, b_del.y, b_del.w, b_del.h, "SÍ, ELIMINAR",
                             sc(28, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);
        sk_fill_round_rect(c, b_can.x, b_can.y, b_can.w, b_can.h, sc(14, 1448, l->h), 0xFF);
        sk_round_rect_outline(c, b_can.x, b_can.y, b_can.w, b_can.h, sc(14, 1448, l->h), 2, 0x22);
        sk_text_draw_aligned(c, b_can.x, b_can.y, b_can.w, b_can.h, "CANCELAR",
                             sc(28, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);
    } else if (br->modal == SK_MOD_MOVE_PICKER) {
        sk_text_draw_aligned(c, card.x + 24, card.y + sc(38, 1448, l->h), card.w - 48, sc(46, 1448, l->h),
                             br->move_is_puzzle ? "MOVER PUZZLE A ARCHIVO" : "MOVER A CARPETA",
                             sc(32, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
        int total = br->move_targets.count;
        int pages = (total + 5) / 6; if (pages < 1) pages = 1;
        int page = br->move_page;
        if (page >= pages) page = pages - 1;
        if (page < 0) page = 0;

        char psub[48];
        snprintf(psub, sizeof(psub), "Elige destino (página %d de %d)", page + 1, pages);
        sk_text_draw_aligned(c, card.x + 24, card.y + sc(86, 1448, l->h), card.w - 48, sc(32, 1448, l->h),
                             psub, sc(21, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);

        if (total == 0) {
            sk_text_draw_aligned(c, card.x + 30, card.y + sc(300, 1448, l->h), card.w - 60, sc(60, 1448, l->h),
                                 "No hay otros archivos destino. Crea uno primero.",
                                 sc(24, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);
        } else {
            for (int i = 0; i < 6; i++) {
                int idx = page * 6 + i;
                if (idx >= total) break;
                SK_Rect r = l->mp_rows[i];
                sk_fill_round_rect(c, r.x, r.y, r.w, r.h, sc(12, 1448, l->h), 0xFF);
                sk_round_rect_outline(c, r.x, r.y, r.w, r.h, sc(12, 1448, l->h), 2, 0x22);
                int isz = sc(30, 1448, l->h);
                sk_draw_icon(c, br->move_is_puzzle ? SK_ICON_FILE : SK_ICON_FOLDER,
                             r.x + sc(20, 1072, l->w), r.y + (r.h - isz) / 2, isz, 0x11);
                char lbl[SK_FS_NAME_MAX + 32];
                clip_utf8_text(lbl, sizeof(lbl), br->move_targets.items[idx].rel_label,
                               sc(24, 1448, l->h), true, r.w - isz - sc(56, 1072, l->w));
                sk_text_draw_aligned(c, r.x + isz + sc(36, 1072, l->w), r.y,
                                     r.w - isz - sc(52, 1072, l->w), r.h,
                                     lbl, sc(24, 1448, l->h), true, 0x00, SK_ALIGN_LEFT);
            }
        }
        draw_nav_button(c, l->mp_prev, SK_ICON_NONE, "ANT.", page > 0, l->h);
        draw_nav_button(c, l->mp_cancel, SK_ICON_NONE, "CANCEL.", true, l->h);
        draw_nav_button(c, l->mp_next, SK_ICON_NONE, "SIG.", page + 1 < pages, l->h);
    }
}

static void draw_puzzles(SK_Canvas *c, const SK_UI *ui, const SK_Game *g, const SK_PuzzleList *pl) {
    const SK_Layout *l = &ui->lay;
    const SK_Browser *br = &ui->br;
    sk_clear(c, 0xFF);

    bool at_root = sk_fs_is_same_path(br->root_dir, br->cur_dir);
    draw_nav_button(c, l->p_back, SK_ICON_BACK, br->in_file ? "CARP." : (at_root ? "INICIO" : "SUBIR"), true, l->h);
    draw_nav_button(c, l->p_right_top, SK_ICON_CLEAR, "RECARGAR", true, l->h);

    char header_title[SK_FS_NAME_MAX + 32];
    if (br->in_file) {
        snprintf(header_title, sizeof(header_title), "%s", br->cur_file_name);
    } else {
        sk_fs_rel_display(br->root_dir, br->cur_dir, header_title, sizeof(header_title));
    }
    char clipped_hdr[64];
    clip_utf8_text(clipped_hdr, sizeof(clipped_hdr), header_title,
                   sc(30, 1448, l->h), true, l->p_right_top.x - (l->p_back.x + l->p_back.w) - 24);
    sk_text_draw_aligned(c, l->p_back.x + l->p_back.w + 12, l->p_back.y,
                         l->p_right_top.x - (l->p_back.x + l->p_back.w) - 24, l->p_back.h,
                         clipped_hdr, sc(30, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);

    /* Action strip (3 big crisp creation buttons) */
    const char *bar_lbls[3] = { "+ CARPETA", "+ ARCHIVO", br->in_file ? "+ AÑADIR SUDOKU" : "+ CREAR SUDOKU" };
    int brad = sc(12, 1448, l->h);
    for (int i = 0; i < 3; i++) {
        SK_Rect r = l->p_bar[i];
        bool primary = (i == 2);
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, brad, primary ? 0x11 : 0xF4);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, brad, 2, primary ? 0x00 : 0x33);
        sk_text_draw_aligned(c, r.x, r.y, r.w, r.h, bar_lbls[i],
                             sc(22, 1448, l->h), true, primary ? 0xFF : 0x11, SK_ALIGN_CENTER);
    }

    int total = br->in_file ? (pl ? pl->count : 0) : br->entries.count;
    int pages = (total + l->p_per_page - 1) / l->p_per_page;
    if (pages < 1) pages = 1;
    int page = br->page;
    if (page >= pages) page = pages - 1;
    if (page < 0) page = 0;

    if (total == 0) {
        int my = l->h / 2 - sc(40, 1448, l->h);
        sk_text_draw_aligned(c, l->pad_x, my, l->w - l->pad_x * 2, sc(46, 1448, l->h),
                             br->in_file ? "Este archivo aún no tiene puzzles" : "Esta carpeta está vacía",
                             sc(29, 1448, l->h), true, 0x22, SK_ALIGN_CENTER);
        sk_text_draw_aligned(c, l->pad_x, my + sc(56, 1448, l->h), l->w - l->pad_x * 2, sc(36, 1448, l->h),
                             br->in_file ? "Toca '+ AÑADIR SUDOKU' para crear uno aquí"
                                         : "Usa '+ CARPETA', '+ ARCHIVO' o '+ CREAR SUDOKU'",
                             sc(23, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);
    } else {
        int start = page * l->p_per_page;
        int rrad = sc(14, 1448, l->h);
        for (int i = 0; i < l->p_per_page; i++) {
            int idx = start + i;
            if (idx >= total) break;
            SK_Rect r = l->p_rows[i];
            SK_Rect mr = l->p_row_more[i];
            int text_x = r.x + sc(22, 1072, l->w);
            int max_tw = mr.x - text_x - sc(18, 1072, l->w);

            if (!br->in_file) {
                const SK_FsEntry *e = &br->entries.items[idx];
                sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rrad, e->is_dir ? 0xF5 : 0xFF);
                sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rrad, 2, e->is_dir ? 0x22 : 0x55);

                int isz = sc(44, 1448, l->h);
                sk_draw_icon(c, e->is_dir ? SK_ICON_FOLDER : SK_ICON_FILE,
                             r.x + sc(20, 1072, l->w), r.y + (r.h - isz) / 2, isz, 0x11);

                int tx = r.x + sc(20, 1072, l->w) + isz + sc(18, 1072, l->w);
                char nm[SK_FS_NAME_MAX];
                clip_utf8_text(nm, sizeof(nm), e->name, sc(29, 1448, l->h), true, mr.x - tx - 14);
                sk_text_draw(c, tx, r.y + sc(22, 1448, l->h), nm, sc(29, 1448, l->h), true, 0x00);

                char meta[64];
                if (e->is_dir) {
                    snprintf(meta, sizeof(meta), "Carpeta  ·  toca para abrir");
                } else {
                    char szbuf[24];
                    format_size(e->size_bytes, szbuf, sizeof(szbuf));
                    snprintf(meta, sizeof(meta), "Archivo  ·  %s  ·  carga bajo demanda", szbuf);
                }
                sk_text_draw(c, tx, r.y + sc(70, 1448, l->h), meta, sc(20, 1448, l->h), false, 0x55);
            } else {
                const SK_CustomPuzzle *p = &pl->items[idx];
                bool solved = sk_game_is_solved_hash(g, p->hash);
                bool active = (g->active && g->puzzle_hash == p->hash);
                sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rrad, active ? 0xEC : 0xFF);
                sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rrad, active ? 3 : 2, active ? 0x00 : 0x44);

                char nm[64];
                int badge_pad = (solved || active) ? sc(54, 1072, l->w) : 0;
                clip_utf8_text(nm, sizeof(nm), p->title, sc(29, 1448, l->h), true, max_tw - badge_pad);
                sk_text_draw(c, text_x, r.y + sc(22, 1448, l->h), nm, sc(29, 1448, l->h), true, 0x00);

                char meta[96];
                snprintf(meta, sizeof(meta), "%s  ·  %d pistas%s",
                         sk_diff_label(p->difficulty), p->clues,
                         p->unique_solution ? "" : "  ·  múlt. sol.");
                sk_text_draw(c, text_x, r.y + sc(70, 1448, l->h), meta, sc(20, 1448, l->h), false, 0x55);

                if (solved) {
                    int csz = sc(34, 1448, l->h);
                    int cbx = mr.x - csz - sc(16, 1072, l->w);
                    int cby = r.y + (r.h - csz) / 2;
                    sk_fill_circle(c, cbx + csz / 2, cby + csz / 2, csz / 2, 0x11);
                    sk_draw_icon(c, SK_ICON_CHECK, cbx + 4, cby + 4, csz - 8, 0xFF);
                } else if (active) {
                    sk_text_draw_aligned(c, mr.x - sc(136, 1072, l->w), r.y, sc(122, 1072, l->w), r.h,
                                         "EN CURSO", sc(19, 1448, l->h), true, 0x11, SK_ALIGN_RIGHT);
                }
            }

            /* Right-side "..." action button (move, rename, edit, delete) */
            sk_fill_rect(c, mr.x, mr.y + 12, 1, mr.h - 24, 0xCC);
            int misz = sc(38, 1448, l->h);
            sk_draw_icon(c, SK_ICON_MORE, mr.x + (mr.w - misz) / 2, mr.y + (mr.h - misz) / 2, misz, 0x11);
        }
    }

    draw_nav_button(c, l->p_prev, SK_ICON_NONE, "ANTERIOR", page > 0, l->h);
    draw_nav_button(c, l->p_next, SK_ICON_NONE, "SIGUIENTE", page + 1 < pages, l->h);
    char pinfo[64];
    snprintf(pinfo, sizeof(pinfo), "Pág. %d/%d  ·  %d %s",
             page + 1, pages, total, br->in_file ? "puzzles" : "elem.");
    sk_text_draw_aligned(c, l->pad_x, l->p_prev.y, l->w - l->pad_x * 2, l->p_prev.h,
                         pinfo, sc(22, 1448, l->h), false, 0x44, SK_ALIGN_CENTER);

    const char *foot = br->toast[0] ? br->toast
                     : "Toca ••• para mover, renombrar, editar o eliminar  ·  Carga solo la carpeta/archivo actual";
    sk_text_draw_aligned(c, l->pad_x, l->h - l->pad_y - sc(56, 1448, l->h),
                         l->w - l->pad_x * 2, sc(44, 1448, l->h),
                         foot, sc(19, 1448, l->h), false, br->toast[0] ? 0x11 : 0x66, SK_ALIGN_CENTER);

    draw_browser_modals(c, ui, pl);
}

/* ---------- In-App Sudoku Creator / Editor ---------- */

static bool editor_cell_conflict(const uint8_t grid[SK_CELLS], int cell) {
    uint8_t v = grid[cell];
    if (v == 0) return false;
    int r = cell / 9, col = cell % 9, b = (r / 3) * 3 + (col / 3);
    for (int i = 0; i < SK_CELLS; i++) {
        if (i == cell || grid[i] != v) continue;
        int ir = i / 9, ic = i % 9, ib = (ir / 3) * 3 + (ic / 3);
        if (ir == r || ic == col || ib == b) return true;
    }
    return false;
}

static void draw_editor(SK_Canvas *c, const SK_Layout *l, const SK_Editor *ed, const SK_Game *g) {
    sk_clear(c, 0xFF);
    int clues = sk_count_clues(ed->grid);
    bool has_conf = sk_has_immediate_conflict(ed->grid);
    bool du_mode = (g->opts.refresh_mode == 0);

    /* Header */
    char ed_hdr[64];
    if (ed->edit_index >= 0) snprintf(ed_hdr, sizeof(ed_hdr), "EDITAR SUDOKU");
    else snprintf(ed_hdr, sizeof(ed_hdr), "CREAR SUDOKU");
    sk_text_draw(c, l->header.x, l->header.y + sc(10, 1448, l->h),
                 ed_hdr, sc(34, 1448, l->h), true, 0x00);
    char sub[96];
    if (has_conf) {
        snprintf(sub, sizeof(sub), "Pistas: %d/81  ·  Hay números duplicados", clues);
    } else if (ed->edit_title[0]) {
        snprintf(sub, sizeof(sub), "Pistas: %d/81  ·  %s", clues, ed->edit_title);
    } else if (clues < 17) {
        snprintf(sub, sizeof(sub), "Pistas: %d/81  ·  Faltan %d para el mínimo (17)", clues, 17 - clues);
    } else {
        snprintf(sub, sizeof(sub), "Pistas: %d/81  ·  Listo para validar o guardar", clues);
    }
    char clipped_sub[96];
    clip_utf8_text(clipped_sub, sizeof(clipped_sub), sub,
                   sc(21, 1448, l->h), false, l->ed_title_btn.x - l->header.x - 14);
    sk_text_draw(c, l->header.x, l->header.y + sc(54, 1448, l->h),
                 clipped_sub, sc(21, 1448, l->h), false, has_conf ? 0x00 : 0x55);
    draw_nav_button(c, l->ed_title_btn, SK_ICON_PENCIL, "TÍTULO", true, l->h);
    draw_nav_button(c, l->ed_back, SK_ICON_BACK, "VOLVER", true, l->h);
    sk_fill_rect(c, l->header.x, l->header.y + l->header.h - 1, l->header.w, 1, 0xCC);

    /* Board */
    int bx = l->board.x, by = l->board.y, cs = l->cell_sz, bp = l->board.w;
    int sel = ed->selected;
    int sel_r = sel / 9, sel_c = sel % 9, sel_b = (sel_r / 3) * 3 + (sel_c / 3);
    int sel_val = ed->grid[sel];
    int dig_h = (cs * 63) / 100;

    for (int i = 0; i < SK_CELLS; i++) {
        int r = i / 9, col = i % 9, b = (r / 3) * 3 + (col / 3);
        int cx = bx + col * cs, cy = by + r * cs;
        bool is_sel = (i == sel);
        bool is_peer = (!is_sel && (r == sel_r || col == sel_c || b == sel_b));
        bool is_same = (sel_val > 0 && ed->grid[i] == sel_val && !is_sel);
        bool is_err = editor_cell_conflict(ed->grid, i);

        uint8_t bg = 0xFF;
        if (!du_mode) {
            if (is_sel) bg = 0xC6;
            else if (is_same) bg = 0xD6;
            else if (is_peer) bg = 0xEE;
        }
        sk_fill_rect(c, cx, cy, cs, cs, bg);
        if (du_mode && is_peer && !is_same) {
            sk_fill_dots(c, cx + 2, cy + 2, cs - 4, cs - 4, (cs > 80 ? 12 : 9), 1, 0x00);
        }

        if (is_err) {
            int tri = cs / 4; if (tri < 14) tri = 14;
            int ins_e = is_sel ? (cs / 24 + 1) : 0; if (ins_e > 6) ins_e = 6;
            sk_fill_hatch(c, cx + 2, cy + 2, cs - 4, cs - 4, 11, du_mode ? 0x00 : 0x88);
            int pad_c = cs / 6;
            sk_fill_round_rect(c, cx + pad_c, cy + pad_c, cs - pad_c * 2, cs - pad_c * 2,
                               cs / 8, is_sel ? 0xD8 : 0xF5);
            int tx = cx + cs - ins_e, ty = cy + ins_e;
            sk_fill_triangle(c, tx - tri, ty, tx, ty, tx, ty + tri, 0x00);
            if (tri >= 18) {
                int bar_h = tri / 3;
                sk_fill_rect(c, tx - tri / 3, ty + tri / 10 + 1, 2, bar_h, 0xFF);
                sk_fill_rect(c, tx - tri / 3, ty + tri / 10 + 1 + bar_h + 2, 2, 2, 0xFF);
            }
        }

        if (ed->grid[i] != 0) {
            sk_digit_draw_center(c, cx, cy, cs, cs, ed->grid[i], dig_h, true, 0x00);
        }
    }

    for (int i = 1; i < 9; i++) {
        if (i % 3 == 0) continue;
        sk_fill_rect(c, bx + i * cs, by, 1, bp, du_mode ? 0x00 : 0x7A);
        sk_fill_rect(c, bx, by + i * cs, bp, 1, du_mode ? 0x00 : 0x7A);
    }
    int box_t = cs / 30; if (box_t < 2) box_t = 2; if (box_t > 5) box_t = 5;
    for (int i = 3; i < 9; i += 3) {
        sk_fill_rect(c, bx + i * cs - box_t / 2, by, box_t, bp, 0x00);
        sk_fill_rect(c, bx, by + i * cs - box_t / 2, bp, box_t, 0x00);
    }
    int out_t = cs / 22; if (out_t < 3) out_t = 3; if (out_t > 7) out_t = 7;
    sk_rect_outline(c, bx - out_t / 2, by - out_t / 2, bp + out_t, bp + out_t, out_t, 0x00);
    int ft = cs / 24; if (ft < 3) ft = 3; if (ft > 6) ft = 6;
    sk_rect_outline(c, bx + sel_c * cs, by + sel_r * cs, cs + 1, cs + 1, ft, 0x00);

    /* 5-button Editor Toolbar */
    static const SK_Icon ed_icons[5] = {
        SK_ICON_UNDO, SK_ICON_ERASE, SK_ICON_CLEAR, SK_ICON_CHECK, SK_ICON_PENCIL
    };
    static const char *ed_labels[5] = {
        "DESH.", "BORRAR", "LIMPIAR", "VALIDAR", "GUARDAR"
    };
    int rad = sc(14, 1448, l->h);
    int icon_sz = sc(28, 1448, l->h);
    int txt_h = sc(18, 1448, l->h);
    if (txt_h < 11) txt_h = 11;
    bool can_save = (clues >= 17 && !has_conf);

    for (int i = 0; i < 5; i++) {
        SK_Rect r = l->ed_toolbar[i];
        bool is_save = (i == 4);
        bool disabled = (i == 0 && ed->undo_len <= 0) || (is_save && !can_save);
        uint8_t bg = (is_save && can_save) ? 0x11 : (disabled ? 0xF5 : 0xFF);
        uint8_t bd = (is_save && can_save) ? 0x00 : (disabled ? 0xBB : 0x33);
        uint8_t fg = (is_save && can_save) ? 0xFF : (disabled ? 0x99 : 0x11);

        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, (is_save && can_save) ? 3 : 2, bd);
        int ix = r.x + (r.w - icon_sz) / 2;
        int iy = r.y + (r.h - icon_sz - txt_h - sc(6, 1448, l->h)) / 2;
        sk_draw_icon(c, ed_icons[i], ix, iy, icon_sz, fg);
        sk_text_draw_aligned(c, r.x, iy + icon_sz + sc(4, 1448, l->h), r.w, txt_h + 2,
                             ed_labels[i], txt_h, is_save, fg, SK_ALIGN_CENTER);
    }

    /* Numpad 1..9 (shows clue count used per digit) */
    int main_h = (l->numpad[0].h * 48) / 100;
    int cnt_h = (l->numpad[0].h * 18) / 100; if (cnt_h < 10) cnt_h = 10;
    for (int d = 1; d <= 9; d++) {
        SK_Rect r = l->numpad[d - 1];
        int used = 0;
        for (int k = 0; k < SK_CELLS; k++) if (ed->grid[k] == d) used++;
        bool is_cur = (ed->grid[sel] == d);
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, is_cur ? 0x18 : 0xFF);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, is_cur ? 3 : 2, 0x1A);
        sk_digit_draw_center(c, r.x, r.y - sc(12, 1448, l->h), r.w, r.h, d, main_h, true,
                             is_cur ? 0xFF : 0x00);
        char cbuf[8];
        snprintf(cbuf, sizeof(cbuf), "%d", used);
        sk_text_draw_aligned(c, r.x, r.y + r.h - cnt_h - sc(10, 1448, l->h),
                             r.w - sc(10, 1072, l->w), cnt_h + 2,
                             cbuf, cnt_h, false, is_cur ? 0xDD : 0x66, SK_ALIGN_RIGHT);
    }

    /* Footer */
    sk_text_draw_aligned(c, l->footer.x, l->footer.y, l->footer.w, l->footer.h,
                         ed->status, sc(19, 1448, l->h), false, 0x44, SK_ALIGN_LEFT);

    /* Saved confirmation modal */
    if (ed->saved_modal) {
        sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);
        SK_Rect card = l->ed_card;
        int crad = sc(22, 1448, l->h);
        sk_fill_round_rect(c, card.x + 8, card.y + 8, card.w, card.h, crad, 0x33);
        sk_fill_round_rect(c, card.x, card.y, card.w, card.h, crad, 0xFF);
        sk_round_rect_outline(c, card.x, card.y, card.w, card.h, crad, 4, 0x00);

        int badge_r = sc(40, 1448, l->h);
        int bcx = l->w / 2, bcy = card.y + sc(78, 1448, l->h);
        sk_fill_circle(c, bcx, bcy, badge_r, 0x11);
        sk_draw_icon(c, SK_ICON_CHECK, bcx - badge_r / 2, bcy - badge_r / 2, badge_r, 0xFF);

        sk_text_draw_aligned(c, card.x, card.y + sc(136, 1448, l->h), card.w, sc(48, 1448, l->h),
                             "¡SUDOKU GUARDADO!", sc(38, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
        char meta[96];
        snprintf(meta, sizeof(meta), "%s  ·  %s  ·  %s",
                 ed->last_title, sk_diff_label(ed->last_diff),
                 ed->last_unique ? "solución única" : "múltiples sol.");
        sk_text_draw_aligned(c, card.x + sc(24, 1072, l->w), card.y + sc(196, 1448, l->h),
                             card.w - sc(48, 1072, l->w), sc(36, 1448, l->h),
                             meta, sc(24, 1448, l->h), false, 0x33, SK_ALIGN_CENTER);
        sk_text_draw_aligned(c, card.x + sc(24, 1072, l->w), card.y + sc(238, 1448, l->h),
                             card.w - sc(48, 1072, l->w), sc(30, 1448, l->h),
                             ed->last_path, sc(19, 1448, l->h), false, 0x66, SK_ALIGN_CENTER);

        sk_fill_round_rect(c, l->ed_play_now.x, l->ed_play_now.y, l->ed_play_now.w, l->ed_play_now.h, rad, 0x11);
        sk_text_draw_aligned(c, l->ed_play_now.x, l->ed_play_now.y, l->ed_play_now.w, l->ed_play_now.h,
                             "JUGAR AHORA", sc(28, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);

        sk_fill_round_rect(c, l->ed_keep_edit.x, l->ed_keep_edit.y, l->ed_keep_edit.w, l->ed_keep_edit.h, rad, 0xFF);
        sk_round_rect_outline(c, l->ed_keep_edit.x, l->ed_keep_edit.y, l->ed_keep_edit.w, l->ed_keep_edit.h, rad, 2, 0x22);
        sk_text_draw_aligned(c, l->ed_keep_edit.x, l->ed_keep_edit.y, l->ed_keep_edit.w, l->ed_keep_edit.h,
                             "CREAR OTRO", sc(24, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);

        sk_fill_round_rect(c, l->ed_go_list.x, l->ed_go_list.y, l->ed_go_list.w, l->ed_go_list.h, rad, 0xFF);
        sk_round_rect_outline(c, l->ed_go_list.x, l->ed_go_list.y, l->ed_go_list.w, l->ed_go_list.h, rad, 2, 0x22);
        sk_text_draw_aligned(c, l->ed_go_list.x, l->ed_go_list.y, l->ed_go_list.w, l->ed_go_list.h,
                             "MIS SUDOKUS", sc(24, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);
    }
}

/* ---------- Options Screen ---------- */

static void draw_options(SK_Canvas *c, const SK_Layout *l, const SK_Game *g) {
    sk_clear(c, 0xFF);
    draw_nav_button(c, l->o_back, SK_ICON_BACK, "VOLVER", true, l->h);
    sk_text_draw_aligned(c, l->pad_x, l->o_back.y, l->w - l->pad_x * 2, l->o_back.h,
                         "AJUSTES", sc(36, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
    sk_fill_rect(c, l->pad_x, l->o_back.y + l->o_back.h + sc(16, 1448, l->h),
                 l->w - l->pad_x * 2, 2, 0x22);

    const char *names[7] = {
        "MARCAR ERRORES",
        "RESALTAR NÚMEROS IGUALES",
        "AUTO-LIMPIAR NOTAS AL PONER",
        "LLENAR GUÍAS AL INICIAR",
        "MOSTRAR CRONÓMETRO",
        "MODO DE REFRESCO E-INK",
        "ORIENTACIÓN (PORTRAIT)"
    };
    const char *err_v = (g->opts.error_mode == SK_ERR_CONFLICTS) ? "DUPLICADOS"
                      : (g->opts.error_mode == SK_ERR_SOLUTION)  ? "SOLUCIÓN" : "DESACT.";
    const char *wfm_v = (g->opts.refresh_mode == 0) ? "DU (RÁPIDO)"
                      : (g->opts.refresh_mode == 1) ? "DU4 (4 GRIS)" : "GL16 (PAPEL)";
    const char *vals[7] = {
        err_v,
        g->opts.highlight_same ? "SÍ" : "NO",
        g->opts.auto_clean_notes ? "SÍ" : "NO",
        g->opts.auto_notes_start ? "SÍ" : "NO",
        g->opts.show_timer ? "SÍ" : "NO",
        wfm_v,
        g->opts.flip_180 ? "180° INV." : "NORMAL"
    };

    int rad = sc(14, 1448, l->h);
    for (int i = 0; i < 7; i++) {
        SK_Rect r = l->o_rows[i];
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, 0xFF);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, 0x33);
        int pill_w = sc(216, 1072, l->w);
        int pill_h = (r.h * 64) / 100;
        int px = r.x + r.w - pill_w - sc(22, 1072, l->w);
        int py = r.y + (r.h - pill_h) / 2;
        int lbl_max = px - (r.x + sc(26, 1072, l->w)) - sc(12, 1072, l->w);
        sk_text_draw_aligned(c, r.x + sc(26, 1072, l->w), r.y, lbl_max, r.h,
                             names[i], sc(25, 1448, l->h), false, 0x11, SK_ALIGN_LEFT);
        sk_fill_round_rect(c, px, py, pill_w, pill_h, sc(12, 1448, l->h), 0x18);
        sk_text_draw_aligned(c, px, py, pill_w, pill_h, vals[i],
                             sc(22, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);
    }

    int qrad = sc(14, 1448, l->h);
    sk_fill_round_rect(c, l->o_quick_btn.x, l->o_quick_btn.y, l->o_quick_btn.w, l->o_quick_btn.h, qrad, 0x18);
    sk_text_draw_aligned(c, l->o_quick_btn.x, l->o_quick_btn.y, l->o_quick_btn.w, l->o_quick_btn.h,
                         "LUZ FRONTAL, ÁMBAR, MODO OSCURO Y AVIÓN",
                         sc(22, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);
    draw_nav_button(c, l->o_clean_screen, SK_ICON_CLEAR, "LIMPIAR PANTALLA (GC16)", true, l->h);
    sk_text_draw_aligned(c, l->pad_x, l->o_clean_screen.y + l->o_clean_screen.h + sc(22, 1448, l->h),
                         l->w - l->pad_x * 2, sc(32, 1448, l->h),
                         "Consejo: desliza hacia abajo desde el borde superior en cualquier pantalla",
                         sc(19, 1448, l->h), false, 0x66, SK_ALIGN_CENTER);
}

static void count_user_progress(const SK_Game *g, int *out_digits, int *out_note_cells);

/* ---------- In-Game Pause / Current-Puzzle Menu ---------- */

static void draw_game_menu(SK_Canvas *c, const SK_Layout *l, const SK_Game *g) {
    sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);
    SK_Rect card = l->gm_card;
    int rad = sc(22, 1448, l->h);
    sk_fill_round_rect(c, card.x + 8, card.y + 8, card.w, card.h, rad, 0x33);
    sk_fill_round_rect(c, card.x, card.y, card.w, card.h, rad, 0xFF);
    sk_round_rect_outline(c, card.x, card.y, card.w, card.h, rad, 4, 0x00);

    sk_text_draw_aligned(c, card.x + 24, card.y + sc(36, 1448, l->h),
                         card.w - 48, sc(46, 1448, l->h),
                         "MENÚ DE PARTIDA", sc(36, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);

    char tbuf[16], sub[112];
    format_time(g->elapsed_sec, tbuf, sizeof(tbuf));
    snprintf(sub, sizeof(sub), "%s  ·  %d/81  ·  %s",
             g->title, sk_count_filled(g->board), tbuf);
    char csub[112];
    clip_utf8_text(csub, sizeof(csub), sub, sc(22, 1448, l->h), false, card.w - 60);
    sk_text_draw_aligned(c, card.x + 24, card.y + sc(86, 1448, l->h),
                         card.w - 48, sc(34, 1448, l->h),
                         csub, sc(22, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);

    sk_text_draw_aligned(c, l->gm_resume.x, card.y + sc(142, 1448, l->h),
                         l->gm_resume.w, sc(26, 1448, l->h),
                         "ESTE SUDOKU", sc(18, 1448, l->h), true, 0x66, SK_ALIGN_LEFT);

    int brad = sc(14, 1448, l->h);
    /* Primary: Resume */
    sk_fill_round_rect(c, l->gm_resume.x, l->gm_resume.y, l->gm_resume.w, l->gm_resume.h, brad, 0x11);
    sk_text_draw_aligned(c, l->gm_resume.x, l->gm_resume.y, l->gm_resume.w, l->gm_resume.h,
                         "REANUDAR PARTIDA", sc(28, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);

    /* Current-puzzle actions */
    draw_nav_button(c, l->gm_restart, SK_ICON_UNDO, "REINICIAR SUDOKU", true, l->h);
    int ud = 0, nc = 0;
    count_user_progress(g, &ud, &nc);
    draw_nav_button(c, l->gm_clear_notes, SK_ICON_ERASE, "BORRAR TODAS LAS NOTAS", nc > 0, l->h);
    draw_nav_button(c, l->gm_solve, SK_ICON_SOLVE, "SOLUCIONAR PUZZLE", !g->won, l->h);

    /* Divider between this Sudoku and global app navigation */
    int div_y = l->gm_solve.y + l->gm_solve.h + sc(21, 1448, l->h);
    sk_fill_rect(c, l->gm_resume.x, div_y, l->gm_resume.w, 2, 0xCC);

    draw_nav_button(c, l->gm_settings, SK_ICON_MENU, "AJUSTES", true, l->h);
    draw_nav_button(c, l->gm_home, SK_ICON_BACK, "IR AL INICIO", true, l->h);
}

/* ---------- Victory Modal ---------- */

static void draw_victory(SK_Canvas *c, const SK_Layout *l, const SK_Game *g) {
    /* First draw finished board behind it softly dimmed via subtle dots */
    sk_clear(c, 0xFF);
    draw_header(c, l, g);
    draw_board(c, l, g);
    draw_toolbar(c, l, g, false);
    draw_numpad(c, l, g);
    sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);

    int vw = (l->w * 82) / 100;
    int vh = sc(640, 1448, l->h);
    int vx = (l->w - vw) / 2;
    int vy = (l->h - vh) / 2;
    int rad = sc(24, 1448, l->h);

    /* Crisp shadow frame */
    sk_fill_round_rect(c, vx + 10, vy + 10, vw, vh, rad, 0x33);
    sk_fill_round_rect(c, vx, vy, vw, vh, rad, 0xFF);
    sk_round_rect_outline(c, vx, vy, vw, vh, rad, 4, 0x00);

    int badge_r = sc(48, 1448, l->h);
    int bcx = l->w / 2;
    int bcy = vy + sc(96, 1448, l->h);
    sk_fill_circle(c, bcx, bcy, badge_r, 0x11);
    sk_draw_icon(c, SK_ICON_CHECK, bcx - badge_r / 2, bcy - badge_r / 2, badge_r, 0xFF);

    sk_text_draw_aligned(c, vx, vy + sc(166, 1448, l->h), vw, sc(56, 1448, l->h),
                         "¡COMPLETADO!", sc(46, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, vx, vy + sc(224, 1448, l->h), vw, sc(36, 1448, l->h),
                         g->title, sc(26, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);

    char tbuf[16], s_hints[16], s_err[16];
    format_time(g->elapsed_sec, tbuf, sizeof(tbuf));
    snprintf(s_hints, sizeof(s_hints), "%d", g->hints_used);
    snprintf(s_err, sizeof(s_err), "%d", g->mistakes_count);

    int sy = vy + sc(290, 1448, l->h);
    int sw = vw / 3;
    const char *slbls[3] = { "TIEMPO", "PISTAS", "ERRORES" };
    const char *svals[3] = { tbuf, s_hints, s_err };
    for (int i = 0; i < 3; i++) {
        sk_text_draw_aligned(c, vx + i * sw, sy, sw, sc(26, 1448, l->h),
                             slbls[i], sc(19, 1448, l->h), false, 0x66, SK_ALIGN_CENTER);
        sk_text_draw_aligned(c, vx + i * sw, sy + sc(28, 1448, l->h), sw, sc(46, 1448, l->h),
                             svals[i], sc(36, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);
    }

    int brad = sc(14, 1448, l->h);
    sk_fill_round_rect(c, l->v_new.x, l->v_new.y, l->v_new.w, l->v_new.h, brad, 0x11);
    sk_text_draw_aligned(c, l->v_new.x, l->v_new.y, l->v_new.w, l->v_new.h,
                         "NUEVO PUZZLE", sc(30, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);

    sk_fill_round_rect(c, l->v_view.x, l->v_view.y, l->v_view.w, l->v_view.h, brad, 0xFF);
    sk_round_rect_outline(c, l->v_view.x, l->v_view.y, l->v_view.w, l->v_view.h, brad, 2, 0x22);
    sk_text_draw_aligned(c, l->v_view.x, l->v_view.y, l->v_view.w, l->v_view.h,
                         "VER TABLERO", sc(24, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);

    sk_fill_round_rect(c, l->v_menu.x, l->v_menu.y, l->v_menu.w, l->v_menu.h, brad, 0xFF);
    sk_round_rect_outline(c, l->v_menu.x, l->v_menu.y, l->v_menu.w, l->v_menu.h, brad, 2, 0x22);
    sk_text_draw_aligned(c, l->v_menu.x, l->v_menu.y, l->v_menu.w, l->v_menu.h,
                         "INICIO", sc(24, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);
}

static void count_user_progress(const SK_Game *g, int *out_digits, int *out_note_cells) {
    int dig = 0, nc = 0;
    for (int i = 0; i < SK_CELLS; i++) {
        if (g->given[i] == 0 && g->board[i] != 0) dig++;
        if (g->notes[i] != 0) nc++;
    }
    if (out_digits) *out_digits = dig;
    if (out_note_cells) *out_note_cells = nc;
}

static void draw_restart_confirm(SK_Canvas *c, const SK_Layout *l, const SK_Game *g) {
    int user_digits = 0, note_cells = 0;
    count_user_progress(g, &user_digits, &note_cells);

    sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);
    SK_Rect card = l->sc_card;
    int rad = sc(22, 1448, l->h);
    sk_fill_round_rect(c, card.x + 8, card.y + 8, card.w, card.h, rad, 0x33);
    sk_fill_round_rect(c, card.x, card.y, card.w, card.h, rad, 0xFF);
    sk_round_rect_outline(c, card.x, card.y, card.w, card.h, rad, 4, 0x00);

    sk_text_draw_aligned(c, card.x, card.y + sc(42, 1448, l->h), card.w, sc(48, 1448, l->h),
                         "¿REINICIAR ESTE SUDOKU?", sc(36, 1448, l->h), true, 0x00, SK_ALIGN_CENTER);

    char msg[96];
    if (user_digits > 0 && note_cells > 0) {
        snprintf(msg, sizeof(msg), "Tienes %d números y %d casillas con notas.", user_digits, note_cells);
    } else if (user_digits > 0) {
        snprintf(msg, sizeof(msg), "Ya tienes %d %s en el tablero.",
                 user_digits, user_digits == 1 ? "número anotado" : "números anotados");
    } else {
        snprintf(msg, sizeof(msg), "Tienes %d %s con notas.",
                 note_cells, note_cells == 1 ? "casilla" : "casillas");
    }
    sk_text_draw_aligned(c, card.x + sc(28, 1072, l->w), card.y + sc(108, 1448, l->h),
                         card.w - sc(56, 1072, l->w), sc(36, 1448, l->h),
                         msg, sc(24, 1448, l->h), false, 0x22, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, card.x + sc(28, 1072, l->w), card.y + sc(148, 1448, l->h),
                         card.w - sc(56, 1072, l->w), sc(34, 1448, l->h),
                         "Se borrará tu progreso actual y el cronómetro volverá a 00:00.",
                         sc(21, 1448, l->h), false, 0x55, SK_ALIGN_CENTER);

    int brad = sc(14, 1448, l->h);
    sk_fill_round_rect(c, l->sc_cancel.x, l->sc_cancel.y, l->sc_cancel.w, l->sc_cancel.h, brad, 0xFF);
    sk_round_rect_outline(c, l->sc_cancel.x, l->sc_cancel.y, l->sc_cancel.w, l->sc_cancel.h, brad, 2, 0x22);
    sk_text_draw_aligned(c, l->sc_cancel.x, l->sc_cancel.y, l->sc_cancel.w, l->sc_cancel.h,
                         "CANCELAR", sc(26, 1448, l->h), true, 0x11, SK_ALIGN_CENTER);

    sk_fill_round_rect(c, l->sc_confirm.x, l->sc_confirm.y, l->sc_confirm.w, l->sc_confirm.h, brad, 0x11);
    sk_text_draw_aligned(c, l->sc_confirm.x, l->sc_confirm.y, l->sc_confirm.w, l->sc_confirm.h,
                         "REINICIAR", sc(26, 1448, l->h), true, 0xFF, SK_ALIGN_CENTER);
}

/* ---------- Main render entry ---------- */

void sk_ui_render(SK_Canvas *c, const SK_UI *ui, const SK_Game *g, const SK_PuzzleList *pl) {
    switch (ui->screen) {
        case SK_SCREEN_TITLE:
            draw_title(c, &ui->lay, g, pl);
            break;
        case SK_SCREEN_PUZZLES:
            draw_puzzles(c, ui, g, pl);
            break;
        case SK_SCREEN_OPTIONS:
            draw_options(c, &ui->lay, g);
            break;
        case SK_SCREEN_VICTORY:
            draw_victory(c, &ui->lay, g);
            break;
        case SK_SCREEN_EDITOR:
            draw_editor(c, &ui->lay, &ui->ed, g);
            if (ui->br.modal == SK_MOD_KEYBOARD) draw_browser_modals(c, ui, pl);
            break;
        case SK_SCREEN_GAME:
        default:
            sk_clear(c, 0xFF);
            draw_header(c, &ui->lay, g);
            draw_board(c, &ui->lay, g);
            draw_toolbar(c, &ui->lay, g, ui->solving);
            if (ui->solving) draw_solve_panel(c, &ui->lay, ui, g);
            else             draw_numpad(c, &ui->lay, g);
            draw_footer(c, &ui->lay, ui, g);
            if (ui->game_menu)            draw_game_menu(c, &ui->lay, g);
            else if (ui->confirm_restart) draw_restart_confirm(c, &ui->lay, g);
            else if (ui->confirm_solve)   draw_solve_confirm(c, &ui->lay);
            break;
    }

    sk_fill_round_rect(c, (c->w - sc(76, 1072, c->w)) / 2, sc(4, 1448, c->h),
                       sc(76, 1072, c->w), sc(5, 1448, c->h) < 3 ? 3 : sc(5, 1448, c->h),
                       2, 0xB8);

    if (ui->busy_generating) {
        int bw = sc(440, 1072, c->w);
        int bh = sc(120, 1448, c->h);
        int bx = (c->w - bw) / 2;
        int by = (c->h - bh) / 2;
        sk_fill_round_rect(c, bx + 6, by + 6, bw, bh, 18, 0x44);
        sk_fill_round_rect(c, bx, by, bw, bh, 18, 0xFF);
        sk_round_rect_outline(c, bx, by, bw, bh, 18, 4, 0x00);
        sk_text_draw_aligned(c, bx, by, bw, bh, "GENERANDO PUZZLE...",
                             sc(30, 1448, c->h), true, 0x00, SK_ALIGN_CENTER);
    }
}

/* ---------- Input Handling ---------- */

static SK_Action handle_tap(SK_UI *ui, SK_Game *g, const SK_PuzzleList *pl, int x, int y) {
    const SK_Layout *l = &ui->lay;

    if (ui->screen == SK_SCREEN_TITLE) {
        if (g->active && !g->won && !g->auto_solved && hit(l->t_continue, x, y)) {
            ui->screen = SK_SCREEN_GAME;
            sk_ui_set_status(ui, "");
            return SK_ACT_FORCE_CLEAR;
        }
        for (int i = 0; i < 4; i++) {
            if (hit(l->t_diff[i], x, y)) {
                ui->pending_diff = (SK_Difficulty)i;
                return SK_ACT_NEW_RANDOM;
            }
        }
        if (hit(l->t_puzzles, x, y)) {
            ui->screen = SK_SCREEN_PUZZLES;
            ui->br.modal = SK_MOD_NONE;
            return SK_ACT_OPEN_BROWSER;
        }
        if (hit(l->t_create, x, y)) {
            sk_editor_reset(&ui->ed);
            ui->ed.target_file[0] = '\0';
            ui->screen = SK_SCREEN_EDITOR;
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->t_options, x, y)) {
            ui->options_return_to = SK_SCREEN_TITLE;
            ui->screen = SK_SCREEN_OPTIONS;
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->t_quit, x, y)) {
            return SK_ACT_QUIT;
        }
        return SK_ACT_NONE;
    }

    if (ui->screen == SK_SCREEN_PUZZLES) {
        SK_Browser *br = &ui->br;

        /* Active modal inside browser */
        if (br->modal == SK_MOD_KEYBOARD) {
            const char *const *rows = br->kb.uppercase ? KB_ROWS_UPPER : KB_ROWS_LOWER;
            for (int r = 0; r < 4; r++) {
                for (int col = 0; col < 10; col++) {
                    if (!hit(l->kb_keys[r][col], x, y)) continue;
                    char ch = rows[r][col];
                    size_t len = strlen(br->kb.text);
                    if (ch == '\b') {
                        if (len > 0) br->kb.text[len - 1] = '\0';
                    } else if (len < SK_KB_MAX_LEN) {
                        br->kb.text[len] = ch;
                        br->kb.text[len + 1] = '\0';
                    }
                    return SK_ACT_REDRAW;
                }
            }
            if (hit(l->kb_shift, x, y)) { br->kb.uppercase = !br->kb.uppercase; return SK_ACT_REDRAW; }
            if (hit(l->kb_space, x, y)) {
                size_t len = strlen(br->kb.text);
                if (len < SK_KB_MAX_LEN) { br->kb.text[len] = ' '; br->kb.text[len + 1] = '\0'; }
                return SK_ACT_REDRAW;
            }
            if (hit(l->kb_clear, x, y)) { br->kb.text[0] = '\0'; return SK_ACT_REDRAW; }
            if (hit(l->kb_cancel, x, y)) { br->modal = SK_MOD_NONE; return SK_ACT_FORCE_CLEAR; }
            if (hit(l->kb_ok, x, y)) {
                SK_KbPurpose purp = br->kb.purpose;
                br->modal = SK_MOD_NONE;
                if (purp == SK_KB_NEW_DIR) return SK_ACT_FS_CREATE_DIR;
                if (purp == SK_KB_NEW_FILE) return SK_ACT_FS_CREATE_FILE;
                if (purp == SK_KB_RENAME_ENTRY) return SK_ACT_FS_RENAME;
                if (purp == SK_KB_RENAME_PUZZLE) return SK_ACT_PZ_RENAME;
                return SK_ACT_FORCE_CLEAR;
            }
            return SK_ACT_NONE;
        }

        if (br->modal == SK_MOD_ENTRY_MENU) {
            if (br->sel_entry_idx < 0 || br->sel_entry_idx >= br->entries.count) {
                br->modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            const SK_FsEntry *e = &br->entries.items[br->sel_entry_idx];
            if (hit(l->m_btns[0], x, y)) { /* ABRIR */
                br->modal = SK_MOD_NONE;
                return e->is_dir ? SK_ACT_FS_ENTER_DIR : SK_ACT_FS_OPEN_FILE;
            }
            if (hit(l->m_btns[1], x, y)) { /* RENOMBRAR */
                snprintf(br->pending_name, sizeof(br->pending_name), "%s", e->name);
                sk_kb_open(br, SK_KB_RENAME_ENTRY,
                           e->is_dir ? "Renombrar carpeta" : "Renombrar archivo", e->name);
                return SK_ACT_FORCE_CLEAR;
            }
            if (hit(l->m_btns[2], x, y)) { /* MOVER A... */
                sk_fs_join(br->cur_dir, e->name, br->pending_path, sizeof(br->pending_path));
                br->move_is_puzzle = false;
                br->move_page = 0;
                sk_fs_list_move_dirs(br->root_dir, e->is_dir ? br->pending_path : NULL, &br->move_targets);
                br->modal = SK_MOD_MOVE_PICKER;
                return SK_ACT_FORCE_CLEAR;
            }
            if (hit(l->m_btns[3], x, y)) { /* ELIMINAR */
                sk_fs_join(br->cur_dir, e->name, br->pending_path, sizeof(br->pending_path));
                br->del_is_puzzle = false;
                br->del_tree_count = e->is_dir ? sk_fs_count_tree(br->pending_path) : 0;
                br->modal = SK_MOD_CONFIRM_DEL;
                return SK_ACT_FORCE_CLEAR;
            }
            if (hit(l->m_btns[4], x, y) || !hit(l->m_card, x, y)) {
                br->modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            return SK_ACT_NONE;
        }

        if (br->modal == SK_MOD_PUZZLE_MENU) {
            if (!pl || br->sel_puzzle_idx < 0 || br->sel_puzzle_idx >= pl->count) {
                br->modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            const SK_CustomPuzzle *p = &pl->items[br->sel_puzzle_idx];
            if (hit(l->m_btns[0], x, y)) { /* JUGAR */
                br->modal = SK_MOD_NONE;
                ui->pending_custom_idx = br->sel_puzzle_idx;
                return SK_ACT_OPEN_CUSTOM;
            }
            if (hit(l->m_btns[1], x, y)) { /* EDITAR */
                br->modal = SK_MOD_NONE;
                return SK_ACT_PZ_EDIT;
            }
            if (hit(l->m_btns[2], x, y)) { /* RENOMBRAR */
                sk_kb_open(br, SK_KB_RENAME_PUZZLE, "Nuevo título del puzzle", p->title);
                return SK_ACT_FORCE_CLEAR;
            }
            if (hit(l->m_btns[3], x, y)) { /* MOVER */
                br->move_is_puzzle = true;
                br->move_page = 0;
                sk_fs_list_move_files(br->root_dir, br->cur_file, &br->move_targets);
                br->modal = SK_MOD_MOVE_PICKER;
                return SK_ACT_FORCE_CLEAR;
            }
            if (hit(l->m_btns[4], x, y)) { /* ELIMINAR */
                br->del_is_puzzle = true;
                br->modal = SK_MOD_CONFIRM_DEL;
                return SK_ACT_FORCE_CLEAR;
            }
            if (hit(l->m_btns[5], x, y) || !hit(l->m_card, x, y)) {
                br->modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            return SK_ACT_NONE;
        }

        if (br->modal == SK_MOD_CONFIRM_DEL) {
            if (hit(l->m_btns[3], x, y)) {
                br->modal = SK_MOD_NONE;
                return br->del_is_puzzle ? SK_ACT_PZ_DELETE : SK_ACT_FS_DELETE;
            }
            if (hit(l->m_btns[4], x, y) || !hit(l->m_card, x, y)) {
                br->modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            return SK_ACT_NONE;
        }

        if (br->modal == SK_MOD_MOVE_PICKER) {
            int total = br->move_targets.count;
            int pages = (total + 5) / 6; if (pages < 1) pages = 1;
            if (br->move_page > 0 && hit(l->mp_prev, x, y)) {
                br->move_page--;
                return SK_ACT_REDRAW;
            }
            if (br->move_page + 1 < pages && hit(l->mp_next, x, y)) {
                br->move_page++;
                return SK_ACT_REDRAW;
            }
            if (hit(l->mp_cancel, x, y) || !hit(l->m_card, x, y)) {
                br->modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            for (int i = 0; i < 6; i++) {
                int idx = br->move_page * 6 + i;
                if (idx >= total) break;
                if (hit(l->mp_rows[i], x, y)) {
                    br->move_pick_idx = idx;
                    br->modal = SK_MOD_NONE;
                    return br->move_is_puzzle ? SK_ACT_PZ_MOVE : SK_ACT_FS_MOVE;
                }
            }
            return SK_ACT_NONE;
        }

        /* Normal Browser View */
        if (hit(l->p_back, x, y)) {
            if (br->in_file) return SK_ACT_FS_EXIT_FILE;
            if (!sk_fs_is_same_path(br->root_dir, br->cur_dir)) return SK_ACT_FS_UP_DIR;
            ui->screen = SK_SCREEN_TITLE;
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->p_right_top, x, y)) {
            return SK_ACT_RELOAD_CUSTOM;
        }
        if (hit(l->p_bar[0], x, y)) {
            sk_kb_open(br, SK_KB_NEW_DIR, "Nombre de nueva carpeta", "");
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->p_bar[1], x, y)) {
            sk_kb_open(br, SK_KB_NEW_FILE, "Nombre de archivo (.txt)", "");
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->p_bar[2], x, y)) {
            sk_editor_reset(&ui->ed);
            if (br->in_file) {
                snprintf(ui->ed.target_file, sizeof(ui->ed.target_file), "%s", br->cur_file);
            } else {
                sk_fs_join(br->cur_dir, "mis_sudokus.txt", ui->ed.target_file, sizeof(ui->ed.target_file));
            }
            ui->screen = SK_SCREEN_EDITOR;
            return SK_ACT_FORCE_CLEAR;
        }

        int total = br->in_file ? (pl ? pl->count : 0) : br->entries.count;
        int pages = (total + l->p_per_page - 1) / l->p_per_page;
        if (pages < 1) pages = 1;
        if (br->page > 0 && hit(l->p_prev, x, y)) {
            br->page--;
            return SK_ACT_FORCE_CLEAR;
        }
        if (br->page + 1 < pages && hit(l->p_next, x, y)) {
            br->page++;
            return SK_ACT_FORCE_CLEAR;
        }
        int start = br->page * l->p_per_page;
        for (int i = 0; i < l->p_per_page; i++) {
            int idx = start + i;
            if (idx >= total) break;
            if (hit(l->p_row_more[i], x, y)) {
                if (br->in_file) {
                    br->sel_puzzle_idx = idx;
                    br->modal = SK_MOD_PUZZLE_MENU;
                } else {
                    br->sel_entry_idx = idx;
                    br->modal = SK_MOD_ENTRY_MENU;
                }
                return SK_ACT_FORCE_CLEAR;
            }
            if (hit(l->p_rows[i], x, y)) {
                if (br->in_file) {
                    ui->pending_custom_idx = idx;
                    return SK_ACT_OPEN_CUSTOM;
                } else {
                    br->sel_entry_idx = idx;
                    return br->entries.items[idx].is_dir ? SK_ACT_FS_ENTER_DIR : SK_ACT_FS_OPEN_FILE;
                }
            }
        }
        return SK_ACT_NONE;
    }

    if (ui->screen == SK_SCREEN_OPTIONS) {
        if (hit(l->o_back, x, y)) {
            ui->screen = (ui->options_return_to == SK_SCREEN_GAME && g->active)
                         ? SK_SCREEN_GAME : SK_SCREEN_TITLE;
            return SK_ACT_SAVE;
        }
        if (hit(l->o_rows[0], x, y)) {
            g->opts.error_mode = (uint8_t)((g->opts.error_mode + 1) % 3);
            return SK_ACT_REDRAW;
        }
        if (hit(l->o_rows[1], x, y)) {
            g->opts.highlight_same = !g->opts.highlight_same;
            return SK_ACT_REDRAW;
        }
        if (hit(l->o_rows[2], x, y)) {
            g->opts.auto_clean_notes = !g->opts.auto_clean_notes;
            return SK_ACT_REDRAW;
        }
        if (hit(l->o_rows[3], x, y)) {
            g->opts.auto_notes_start = !g->opts.auto_notes_start;
            return SK_ACT_REDRAW;
        }
        if (hit(l->o_rows[4], x, y)) {
            g->opts.show_timer = !g->opts.show_timer;
            return SK_ACT_REDRAW;
        }
        if (hit(l->o_rows[5], x, y)) {
            g->opts.refresh_mode = (uint8_t)((g->opts.refresh_mode + 1) % 3);
            return SK_ACT_REDRAW;
        }
        if (hit(l->o_rows[6], x, y)) {
            g->opts.flip_180 = !g->opts.flip_180;
            return SK_ACT_FLIP_180;
        }
        if (hit(l->o_quick_btn, x, y)) {
            return SK_ACT_OPEN_QUICK;
        }
        if (hit(l->o_clean_screen, x, y)) {
            return SK_ACT_FORCE_CLEAR;
        }
        return SK_ACT_NONE;
    }

    if (ui->screen == SK_SCREEN_EDITOR) {
        SK_Editor *ed = &ui->ed;
        SK_Browser *br = &ui->br;
        if (br->modal == SK_MOD_KEYBOARD) {
            const char *const *rows = br->kb.uppercase ? KB_ROWS_UPPER : KB_ROWS_LOWER;
            for (int r = 0; r < 4; r++) {
                for (int col = 0; col < 10; col++) {
                    if (!hit(l->kb_keys[r][col], x, y)) continue;
                    char ch = rows[r][col];
                    size_t len = strlen(br->kb.text);
                    if (ch == '\b') {
                        if (len > 0) br->kb.text[len - 1] = '\0';
                    } else if (len < SK_KB_MAX_LEN) {
                        br->kb.text[len] = ch;
                        br->kb.text[len + 1] = '\0';
                    }
                    return SK_ACT_REDRAW;
                }
            }
            if (hit(l->kb_shift, x, y)) { br->kb.uppercase = !br->kb.uppercase; return SK_ACT_REDRAW; }
            if (hit(l->kb_space, x, y)) {
                size_t len = strlen(br->kb.text);
                if (len < SK_KB_MAX_LEN) { br->kb.text[len] = ' '; br->kb.text[len + 1] = '\0'; }
                return SK_ACT_REDRAW;
            }
            if (hit(l->kb_clear, x, y)) { br->kb.text[0] = '\0'; return SK_ACT_REDRAW; }
            if (hit(l->kb_cancel, x, y)) { br->modal = SK_MOD_NONE; return SK_ACT_FORCE_CLEAR; }
            if (hit(l->kb_ok, x, y)) {
                snprintf(ed->edit_title, sizeof(ed->edit_title), "%s", br->kb.text);
                br->modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            return SK_ACT_NONE;
        }
        if (ed->saved_modal) {
            if (hit(l->ed_play_now, x, y)) {
                ed->saved_modal = false;
                return SK_ACT_PLAY_SAVED;
            }
            if (hit(l->ed_keep_edit, x, y)) {
                char keep_file[SK_FS_PATH_MAX];
                snprintf(keep_file, sizeof(keep_file), "%s", ed->target_file);
                sk_editor_reset(ed);
                snprintf(ed->target_file, sizeof(ed->target_file), "%s", keep_file);
                return SK_ACT_FORCE_CLEAR;
            }
            if (hit(l->ed_go_list, x, y)) {
                ed->saved_modal = false;
                ui->screen = SK_SCREEN_PUZZLES;
                ui->br.modal = SK_MOD_NONE;
                return SK_ACT_RELOAD_CUSTOM;
            }
            return SK_ACT_NONE;
        }
        if (hit(l->ed_title_btn, x, y)) {
            sk_kb_open(br, SK_KB_EDITOR_TITLE, "Título del Sudoku", ed->edit_title);
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->ed_back, x, y)) {
            ui->screen = (ed->edit_index >= 0) ? SK_SCREEN_PUZZLES : SK_SCREEN_TITLE;
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->board, x, y)) {
            int col = (x - l->board.x) / l->cell_sz;
            int row = (y - l->board.y) / l->cell_sz;
            if (col >= 0 && col < 9 && row >= 0 && row < 9) {
                ed->selected = row * 9 + col;
                return SK_ACT_REDRAW;
            }
        }
        for (int i = 0; i < 5; i++) {
            if (!hit(l->ed_toolbar[i], x, y)) continue;
            if (i == 0) { /* DESH. */
                if (ed->undo_len > 0) {
                    ed->undo_len--;
                    ed->grid[ed->undo_cell[ed->undo_len]] = ed->undo_old[ed->undo_len];
                    snprintf(ed->status, sizeof(ed->status), "Último cambio deshecho");
                    return SK_ACT_REDRAW;
                }
                return SK_ACT_NONE;
            } else if (i == 1) { /* BORRAR */
                if (ed->grid[ed->selected] != 0) {
                    if (ed->undo_len < SK_EDITOR_UNDO_MAX) {
                        ed->undo_cell[ed->undo_len] = (uint8_t)ed->selected;
                        ed->undo_old[ed->undo_len] = ed->grid[ed->selected];
                        ed->undo_len++;
                    }
                    ed->grid[ed->selected] = 0;
                    snprintf(ed->status, sizeof(ed->status), "Casilla borrada");
                    return SK_ACT_REDRAW;
                }
                return SK_ACT_NONE;
            } else if (i == 2) { /* LIMPIAR */
                sk_editor_reset(ed);
                snprintf(ed->status, sizeof(ed->status), "Tablero limpiado");
                return SK_ACT_REDRAW;
            } else if (i == 3) { /* VALIDAR */
                int clues = sk_count_clues(ed->grid);
                if (clues < 17) {
                    snprintf(ed->status, sizeof(ed->status),
                             "Faltan pistas (%d/17 mínimo para solución única)", clues);
                } else if (sk_has_immediate_conflict(ed->grid)) {
                    snprintf(ed->status, sizeof(ed->status),
                             "Hay números duplicados en fila, columna o caja");
                } else {
                    int sols = sk_solve_count(ed->grid, 2, NULL, NULL);
                    if (sols == 0) {
                        snprintf(ed->status, sizeof(ed->status), "Este puzzle no tiene solución");
                    } else {
                        SK_Grade gr = sk_grade_puzzle(ed->grid);
                        snprintf(ed->status, sizeof(ed->status),
                                 "¡Válido! %s · %s (%d pistas)",
                                 sk_diff_label(gr.difficulty),
                                 (sols == 1) ? "solución única" : "múltiples soluciones",
                                 clues);
                    }
                }
                return SK_ACT_REDRAW;
            } else if (i == 4) { /* GUARDAR */
                return SK_ACT_SAVE_EDITOR;
            }
        }
        for (int d = 1; d <= 9; d++) {
            if (!hit(l->numpad[d - 1], x, y)) continue;
            uint8_t old_v = ed->grid[ed->selected];
            uint8_t new_v = (old_v == (uint8_t)d) ? 0 : (uint8_t)d;
            if (ed->undo_len < SK_EDITOR_UNDO_MAX) {
                ed->undo_cell[ed->undo_len] = (uint8_t)ed->selected;
                ed->undo_old[ed->undo_len] = old_v;
                ed->undo_len++;
            }
            ed->grid[ed->selected] = new_v;
            snprintf(ed->status, sizeof(ed->status),
                     "Pistas: %d/81 · Toca VALIDAR o GUARDAR", sk_count_clues(ed->grid));
            return SK_ACT_REDRAW;
        }
        return SK_ACT_NONE;
    }

    if (ui->screen == SK_SCREEN_VICTORY) {
        if (hit(l->v_new, x, y)) {
            ui->pending_diff = g->difficulty;
            return SK_ACT_NEW_RANDOM;
        }
        if (hit(l->v_view, x, y)) {
            ui->screen = SK_SCREEN_GAME;
            sk_ui_set_status(ui, "¡Completado! Toca MENÚ para otro puzzle");
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->v_menu, x, y)) {
            ui->screen = SK_SCREEN_TITLE;
            return SK_ACT_FORCE_CLEAR;
        }
        return SK_ACT_NONE;
    }

    /* ---- SK_SCREEN_GAME ---- */
    if (ui->solving) {
        if (hit(l->solve_cancel, x, y) || hit(l->toolbar[5], x, y)) {
            return SK_ACT_CANCEL_SOLVE;
        }
        return SK_ACT_NONE;
    }

    if (ui->game_menu) {
        if (hit(l->gm_resume, x, y) || !hit(l->gm_card, x, y)) {
            ui->game_menu = false;
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->gm_restart, x, y)) {
            ui->game_menu = false;
            int ud = 0, nc = 0;
            count_user_progress(g, &ud, &nc);
            if (ud > 0 || nc > 0) {
                ui->confirm_restart = true;
                return SK_ACT_FORCE_CLEAR;
            }
            sk_game_restart(g);
            sk_ui_set_status(ui, "Puzzle reiniciado");
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->gm_clear_notes, x, y)) {
            int ud = 0, nc = 0;
            count_user_progress(g, &ud, &nc);
            if (nc > 0) {
                ui->game_menu = false;
                sk_game_clear_all_notes(g);
                sk_ui_set_status(ui, "Todas las notas eliminadas");
                return SK_ACT_FORCE_CLEAR;
            }
            return SK_ACT_NONE;
        }
        if (!g->won && hit(l->gm_solve, x, y)) {
            ui->game_menu = false;
            ui->confirm_solve = true;
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->gm_settings, x, y)) {
            ui->game_menu = false;
            ui->options_return_to = SK_SCREEN_GAME;
            ui->screen = SK_SCREEN_OPTIONS;
            return SK_ACT_SAVE;
        }
        if (hit(l->gm_home, x, y)) {
            ui->game_menu = false;
            ui->screen = SK_SCREEN_TITLE;
            return SK_ACT_SAVE;
        }
        return SK_ACT_NONE;
    }

    if (ui->confirm_restart) {
        if (hit(l->sc_confirm, x, y)) {
            ui->confirm_restart = false;
            sk_game_restart(g);
            sk_ui_set_status(ui, "Puzzle reiniciado");
            return SK_ACT_FORCE_CLEAR;
        }
        if (hit(l->sc_cancel, x, y) || !hit(l->sc_card, x, y)) {
            ui->confirm_restart = false;
            return SK_ACT_FORCE_CLEAR;
        }
        return SK_ACT_NONE;
    }

    if (ui->confirm_solve) {
        if (hit(l->sc_confirm, x, y)) {
            ui->confirm_solve = false;
            return SK_ACT_START_SOLVE;
        }
        if (hit(l->sc_cancel, x, y) || !hit(l->sc_card, x, y)) {
            ui->confirm_solve = false;
            return SK_ACT_FORCE_CLEAR;
        }
        return SK_ACT_NONE;
    }

    if (hit(l->btn_quick, x, y)) {
        return SK_ACT_OPEN_QUICK;
    }

    if (hit(l->btn_menu, x, y)) {
        ui->game_menu = true;
        return SK_ACT_SAVE;
    }

    if (hit(l->board, x, y)) {
        int col = (x - l->board.x) / l->cell_sz;
        int row = (y - l->board.y) / l->cell_sz;
        if (col >= 0 && col < 9 && row >= 0 && row < 9) {
            sk_game_select(g, row * 9 + col);
            sk_ui_set_status(ui, "");
            return SK_ACT_REDRAW;
        }
    }

    for (int i = 0; i < 7; i++) {
        if (!hit(l->toolbar[i], x, y)) continue;
        switch (i) {
            case 0:
                if (sk_game_undo(g)) {
                    sk_ui_set_status(ui, "Última acción deshecha");
                    return SK_ACT_REDRAW;
                }
                return SK_ACT_NONE;
            case 1:
                if (sk_game_erase(g)) {
                    sk_ui_set_status(ui, "Casilla borrada");
                    return SK_ACT_REDRAW;
                }
                return SK_ACT_NONE;
            case 2:
                g->notes_mode = !g->notes_mode;
                sk_ui_set_status(ui, g->notes_mode ? "Modo NOTAS activo (guías en esquina)"
                                                   : "Modo número normal");
                return SK_ACT_REDRAW;
            case 3:
                if (sk_game_fill_auto_notes(g)) {
                    sk_ui_set_status(ui, "Guías legales actualizadas en casillas vacías");
                    return SK_ACT_REDRAW;
                }
                sk_ui_set_status(ui, "Las guías ya están actualizadas");
                return SK_ACT_REDRAW;
            case 4: {
                int hc = -1, hd = 0;
                if (sk_game_hint(g, &hc, &hd)) {
                    char hmsg[64];
                    snprintf(hmsg, sizeof(hmsg), "Pista: %d en fila %d, col %d",
                             hd, hc / 9 + 1, hc % 9 + 1);
                    sk_ui_set_status(ui, hmsg);
                    if (g->won) {
                        ui->screen = SK_SCREEN_VICTORY;
                        return SK_ACT_FORCE_CLEAR;
                    }
                    return SK_ACT_REDRAW;
                }
                return SK_ACT_NONE;
            }
            case 5:
                if (g->won) return SK_ACT_NONE;
                ui->confirm_solve = true;
                return SK_ACT_REDRAW;
            case 6:
                sk_ui_set_status(ui, "Pantalla limpiada");
                return SK_ACT_FORCE_CLEAR;
        }
    }

    for (int d = 1; d <= 9; d++) {
        if (hit(l->numpad[d - 1], x, y)) {
            if (g->given[g->selected] != 0) {
                sk_ui_set_status(ui, "Esa casilla es una pista fija");
                return SK_ACT_REDRAW;
            }
            if (sk_game_input_digit(g, d)) {
                sk_ui_set_status(ui, "");
                if (g->won) {
                    ui->screen = SK_SCREEN_VICTORY;
                    return SK_ACT_FORCE_CLEAR;
                }
                return SK_ACT_REDRAW;
            }
            return SK_ACT_NONE;
        }
    }

    return SK_ACT_NONE;
}

SK_Action sk_ui_handle_input(SK_UI *ui, SK_Game *g, const SK_PuzzleList *pl,
                             const SK_InputState *in) {
    if (in->quit_requested || (in->keys_pressed & SK_KEY_QUIT)) {
        return SK_ACT_QUIT;
    }
    if (in->keys_pressed & SK_KEY_BACK) {
        if (ui->solving) return SK_ACT_CANCEL_SOLVE;
        if (ui->game_menu) {
            ui->game_menu = false;
            return SK_ACT_FORCE_CLEAR;
        }
        if (ui->confirm_solve) {
            ui->confirm_solve = false;
            return SK_ACT_FORCE_CLEAR;
        }
        if (ui->confirm_restart) {
            ui->confirm_restart = false;
            return SK_ACT_FORCE_CLEAR;
        }
        if (ui->screen == SK_SCREEN_OPTIONS) {
            ui->screen = (ui->options_return_to == SK_SCREEN_GAME && g->active)
                         ? SK_SCREEN_GAME : SK_SCREEN_TITLE;
            return SK_ACT_SAVE;
        }
        if (ui->screen == SK_SCREEN_GAME) {
            ui->game_menu = true;
            return SK_ACT_SAVE;
        }
        if (ui->screen == SK_SCREEN_PUZZLES) {
            if (ui->br.modal != SK_MOD_NONE) {
                ui->br.modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            if (ui->br.in_file) return SK_ACT_FS_EXIT_FILE;
            if (!sk_fs_is_same_path(ui->br.root_dir, ui->br.cur_dir)) return SK_ACT_FS_UP_DIR;
        }
        if (ui->screen == SK_SCREEN_EDITOR) {
            if (ui->br.modal == SK_MOD_KEYBOARD) {
                ui->br.modal = SK_MOD_NONE;
                return SK_ACT_FORCE_CLEAR;
            }
            if (ui->ed.saved_modal) {
                ui->ed.saved_modal = false;
                return SK_ACT_FORCE_CLEAR;
            }
        }
        if (ui->screen == SK_SCREEN_TITLE) return SK_ACT_QUIT;
        ui->screen = SK_SCREEN_TITLE;
        return SK_ACT_FORCE_CLEAR;
    }
    if (ui->screen == SK_SCREEN_GAME && !ui->solving && !ui->game_menu && !ui->confirm_solve && !ui->confirm_restart && in->keys_pressed) {
        int r = g->selected / 9, c = g->selected % 9;
        bool moved = false;
        if (in->keys_pressed & SK_KEY_UP)    { r = (r + 8) % 9; moved = true; }
        if (in->keys_pressed & SK_KEY_DOWN)  { r = (r + 1) % 9; moved = true; }
        if (in->keys_pressed & SK_KEY_LEFT)  { c = (c + 8) % 9; moved = true; }
        if (in->keys_pressed & SK_KEY_RIGHT) { c = (c + 1) % 9; moved = true; }
        if (moved) {
            sk_game_select(g, r * 9 + c);
            return SK_ACT_REDRAW;
        }
    }

    for (int i = 0; i < SK_MAX_TOUCHES; i++) {
        if (in->touches[i].just_pressed) {
            SK_Action act = handle_tap(ui, g, pl, in->touches[i].x, in->touches[i].y);
            if (act != SK_ACT_NONE) return act;
        }
    }
    return SK_ACT_NONE;
}
