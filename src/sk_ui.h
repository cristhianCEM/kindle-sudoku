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
    SK_SCREEN_VICTORY = 4
} SK_Screen;

typedef enum {
    SK_ACT_NONE = 0,
    SK_ACT_REDRAW,
    SK_ACT_REDRAW_TIMER,
    SK_ACT_FORCE_CLEAR,
    SK_ACT_NEW_RANDOM,
    SK_ACT_OPEN_CUSTOM,
    SK_ACT_RELOAD_CUSTOM,
    SK_ACT_SAVE,
    SK_ACT_FLIP_180,
    SK_ACT_QUIT
} SK_Action;

typedef struct {
    int w, h;
    int pad_x, pad_y;
    SK_Rect header;
    SK_Rect timer_pill;
    SK_Rect btn_menu;

    SK_Rect board;
    int cell_sz;

    SK_Rect toolbar[6];   /* DESH, BORRAR, NOTAS, AUTO, PISTA, LIMPIAR */
    SK_Rect numpad[9];    /* 1..9 */
    SK_Rect footer;

    /* Title screen hit rects */
    SK_Rect t_continue;
    SK_Rect t_diff[4];
    SK_Rect t_puzzles;
    SK_Rect t_options;
    SK_Rect t_quit;

    /* Puzzle browser hit rects */
    SK_Rect p_back;
    SK_Rect p_reload;
    SK_Rect p_rows[7];
    int p_per_page;
    SK_Rect p_prev;
    SK_Rect p_next;

    /* Options hit rects */
    SK_Rect o_back;
    SK_Rect o_rows[7];
    SK_Rect o_clear_notes;
    SK_Rect o_restart;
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
    char status_msg[64];
    bool status_dirty;
    bool busy_generating;
} SK_UI;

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
