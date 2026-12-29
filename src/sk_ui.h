#ifndef SK_UI_H
#define SK_UI_H

#include <stdbool.h>
#include <stdint.h>
#include "sk_fs.h"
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
    SK_ACT_OPEN_BROWSER,
    SK_ACT_RELOAD_CUSTOM,
    SK_ACT_FS_ENTER_DIR,
    SK_ACT_FS_UP_DIR,
    SK_ACT_FS_OPEN_FILE,
    SK_ACT_FS_EXIT_FILE,
    SK_ACT_FS_CREATE_DIR,
    SK_ACT_FS_CREATE_FILE,
    SK_ACT_FS_RENAME,
    SK_ACT_FS_MOVE,
    SK_ACT_FS_DELETE,
    SK_ACT_PZ_EDIT,
    SK_ACT_PZ_RENAME,
    SK_ACT_PZ_MOVE,
    SK_ACT_PZ_DELETE,
    SK_ACT_SAVE_EDITOR,
    SK_ACT_PLAY_SAVED,
    SK_ACT_SAVE,
    SK_ACT_OPEN_QUICK,
    SK_ACT_FLIP_180,
    SK_ACT_START_SOLVE,
    SK_ACT_CANCEL_SOLVE,
    SK_ACT_QUIT
} SK_Action;

typedef enum {
    SK_MOD_NONE = 0,
    SK_MOD_ENTRY_MENU,
    SK_MOD_PUZZLE_MENU,
    SK_MOD_CONFIRM_DEL,
    SK_MOD_MOVE_PICKER,
    SK_MOD_KEYBOARD
} SK_ModalKind;

typedef enum {
    SK_KB_NONE = 0,
    SK_KB_NEW_DIR,
    SK_KB_NEW_FILE,
    SK_KB_RENAME_ENTRY,
    SK_KB_RENAME_PUZZLE,
    SK_KB_EDITOR_TITLE
} SK_KbPurpose;

#define SK_EDITOR_UNDO_MAX 256
#define SK_KB_MAX_LEN      44

typedef struct {
    SK_KbPurpose purpose;
    char prompt[48];
    char text[SK_KB_MAX_LEN + 1];
    bool uppercase;
} SK_Keyboard;

typedef struct {
    bool in_file;
    char root_dir[SK_FS_PATH_MAX];
    char cur_dir[SK_FS_PATH_MAX];
    char cur_file[SK_FS_PATH_MAX];
    char cur_file_name[SK_FS_NAME_MAX];
    SK_FsList entries;
    int page;
    char toast[96];

    SK_ModalKind modal;
    int sel_entry_idx;   /* Selected folder/file index for action modal */
    int sel_puzzle_idx;  /* Selected puzzle index for action modal */
    bool del_is_puzzle;
    int del_tree_count;

    bool move_is_puzzle;
    SK_FsTargetList move_targets;
    int move_page;
    int move_pick_idx;

    SK_Keyboard kb;
    char pending_path[SK_FS_PATH_MAX];
    char pending_name[SK_FS_NAME_MAX];
} SK_Browser;

typedef struct {
    uint8_t grid[SK_CELLS];
    int selected;
    uint8_t undo_cell[SK_EDITOR_UNDO_MAX];
    uint8_t undo_old[SK_EDITOR_UNDO_MAX];
    int undo_len;
    bool saved_modal;
    bool last_unique;
    SK_Difficulty last_diff;
    char target_file[SK_FS_PATH_MAX];
    int edit_index; /* -1 = append new, >= 0 = edit existing puzzle in place */
    char edit_title[48];
    char last_title[48];
    char last_path[SK_FS_PATH_MAX];
    char status[96];
} SK_Editor;

typedef struct {
    int w, h;
    int pad_x, pad_y;
    SK_Rect header;
    SK_Rect timer_pill;
    SK_Rect btn_quick;
    SK_Rect btn_menu;

    SK_Rect board;
    int cell_sz;

    SK_Rect toolbar[7];
    SK_Rect numpad[9];
    SK_Rect footer;

    SK_Rect solve_panel;
    SK_Rect solve_bar;
    SK_Rect solve_cancel;

    SK_Rect sc_card;
    SK_Rect sc_cancel;
    SK_Rect sc_confirm;

    /* Title screen */
    SK_Rect t_continue;
    SK_Rect t_diff[4];
    SK_Rect t_puzzles;
    SK_Rect t_create;
    SK_Rect t_options;
    SK_Rect t_quit;

    /* Browser / File & Folder Manager */
    SK_Rect p_back;
    SK_Rect p_right_top;
    SK_Rect p_bar[3]; /* + CARPETA, + ARCHIVO, + SUDOKU */
    SK_Rect p_rows[6];
    SK_Rect p_row_more[6];
    int p_per_page;
    SK_Rect p_prev;
    SK_Rect p_next;

    /* Browser modals */
    SK_Rect m_card;
    SK_Rect m_btns[6];
    SK_Rect mp_rows[6];
    SK_Rect mp_prev;
    SK_Rect mp_next;
    SK_Rect mp_cancel;

    /* Keyboard modal */
    SK_Rect kb_card;
    SK_Rect kb_input;
    SK_Rect kb_keys[4][10];
    SK_Rect kb_shift;
    SK_Rect kb_space;
    SK_Rect kb_clear;
    SK_Rect kb_cancel;
    SK_Rect kb_ok;

    /* Editor */
    SK_Rect ed_back;
    SK_Rect ed_title_btn;
    SK_Rect ed_toolbar[5];
    SK_Rect ed_card;
    SK_Rect ed_play_now;
    SK_Rect ed_keep_edit;
    SK_Rect ed_go_list;

    /* Options (global settings only) */
    SK_Rect o_back;
    SK_Rect o_rows[7];
    SK_Rect o_quick_btn;
    SK_Rect o_clean_screen;

    /* In-game pause / current-puzzle menu */
    SK_Rect gm_card;
    SK_Rect gm_resume;
    SK_Rect gm_restart;
    SK_Rect gm_clear_notes;
    SK_Rect gm_solve;
    SK_Rect gm_settings;
    SK_Rect gm_home;

    /* Victory */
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
    bool confirm_restart;
    bool game_menu;
    SK_Screen options_return_to;
    bool solving;
    int solve_pct;
    char solve_text[72];
    SK_Editor ed;
    SK_Browser br;
} SK_UI;

void sk_editor_reset(SK_Editor *ed);
void sk_kb_open(SK_Browser *br, SK_KbPurpose purpose, const char *prompt, const char *initial);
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
