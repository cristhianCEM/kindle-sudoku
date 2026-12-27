#ifndef SK_UI_H
#define SK_UI_H

#include <stdbool.h>
#include <stdint.h>
#include "sk_gfx.h"
#include "sk_loader.h"
#include "sk_platform.h"
#include "sk_sudoku.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SK_SCREEN_TITLE = 0,
    SK_SCREEN_GAME = 1,
    SK_SCREEN_PUZZLES = 2,
    SK_SCREEN_OPTIONS = 3,
    SK_SCREEN_VICTORY = 4,
    SK_SCREEN_EDITOR = 5
} SK_Screen;

typedef enum {
    SK_ACT_NONE = 0,
    SK_ACT_REDRAW,
    SK_ACT_REDRAW_TIMER,
    SK_ACT_FORCE_CLEAR,
    SK_ACT_NEW_RANDOM,
    SK_ACT_OPEN_CUSTOM,
    SK_ACT_RELOAD_CUSTOM,
    SK_ACT_SAVE_EDITOR,
    SK_ACT_PLAY_SAVED,
    SK_ACT_SAVE,
    SK_ACT_FLIP_180,
    SK_ACT_START_SOLVE,
    SK_ACT_CANCEL_SOLVE,
    SK_ACT_QUIT
} SK_Action;

#define SK_EDITOR_UNDO_MAX 256

typedef struct {
    uint8_t grid[SK_CELLS];
    int selected;
    uint8_t undo_cell[SK_EDITOR_UNDO_MAX];
    uint8_t undo_old[SK_EDITOR_UNDO_MAX];
    int undo_len;
    bool saved_modal;
    bool last_unique;
    SK_Difficulty last_diff;
    char last_title[48];
    char last_path[128];
    char status[96];
} SK_Editor;

typedef struct {
    int w, h;
    int pad_x, pad_y;
    SK_Rect header;
    SK_Rect timer_pill;
    SK_Rect btn_menu;

    SK_Rect board;
    int cell_sz;

    SK_Rect toolbar[7];   /* DESH, BORRAR, NOTAS, AUTO, PISTA, SOLUC., LIMPIAR */
    SK_Rect numpad[9];    /* 1..9 */
    SK_Rect footer;

    /* Solve progress panel (occupies numpad region during non-blocking solve) */
    SK_Rect solve_panel;
    SK_Rect solve_bar;
    SK_Rect solve_cancel;

    /* Solve confirmation modal */
    SK_Rect sc_card;
    SK_Rect sc_cancel;
    SK_Rect sc_confirm;

    /* Title screen hit rects */
    SK_Rect t_continue;
    SK_Rect t_diff[4];
    SK_Rect t_puzzles;
    SK_Rect t_create;
    SK_Rect t_options;
    SK_Rect t_quit;

    /* Puzzle browser hit rects */
    SK_Rect p_back;
    SK_Rect p_reload;
    SK_Rect p_rows[7];
    int p_per_page;
    SK_Rect p_create;
    SK_Rect p_prev;
    SK_Rect p_next;

    /* Editor hit rects */
    SK_Rect ed_back;
    SK_Rect ed_toolbar[5]; /* DESH, BORRAR, LIMPIAR, VALIDAR, GUARDAR */
    SK_Rect ed_card;
    SK_Rect ed_play_now;
    SK_Rect ed_keep_edit;
    SK_Rect ed_go_list;

    /* Options hit rects */
    SK_Rect o_back;
    SK_Rect o_rows[7];
    SK_Rect o_clear_notes;
    SK_Rect o_restart;
    SK_Rect o_solve;
    SK_Rect o_clean_screen;

    /* Victory hit rects */
    SK_Rect v_new;
    SK_Rect v_view;
    SK_Rect v_menu;
} SK_Layout;

typedef struct {
    SK_Screen screen;
    SK_Layout lay;
    int puzzle_page;
    SK_Difficulty pending_diff;
    int pending_custom_idx;
    char status_msg[96];
    bool status_dirty;
    bool busy_generating;
    bool confirm_solve;
    bool solving;
    int solve_pct;
    char solve_text[72];
    SK_Editor ed;
} SK_UI;

void sk_editor_reset(SK_Editor *ed);
void sk_ui_init(SK_UI *ui, int w, int h);
void sk_ui_layout(SK_Layout *lay, int w, int h);
void sk_ui_set_status(SK_UI *ui, const char *msg);
void sk_ui_render(SK_Canvas *c, const SK_UI *ui, const SK_Game *g, const SK_PuzzleList *pl);
SK_Action sk_ui_handle_input(SK_UI *ui, SK_Game *g, const SK_PuzzleList *pl,
                             const SK_InputState *in);

#ifdef __cplusplus
}
#endif

#endif /* SK_UI_H */
