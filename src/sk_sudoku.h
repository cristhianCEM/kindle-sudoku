#ifndef SK_SUDOKU_H
#define SK_SUDOKU_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SK_CELLS     81
#define SK_UNDO_MAX  512
#define SK_MAX_SOLVED_HASHES 256

typedef enum {
    SK_DIFF_EASY = 0,
    SK_DIFF_MEDIUM = 1,
    SK_DIFF_HARD = 2,
    SK_DIFF_EXPERT = 3
} SK_Difficulty;

typedef enum {
    SK_ERR_CONFLICTS = 0, /* Highlight row/col/box duplicates only (purist default) */
    SK_ERR_SOLUTION = 1,  /* Highlight cells that differ from the unique solution */
    SK_ERR_OFF = 2        /* No error markers */
} SK_ErrorMode;

typedef struct {
    uint64_t state;
} SK_Rng;

typedef struct {
    SK_Difficulty difficulty;
    int clues;
    int score;
    bool solved_by_logic;
    int max_technique; /* 0=naked single, 1=hidden single, 2=locked, 3=pair, 4=backtrack */
} SK_Grade;

typedef struct {
    uint8_t cell;
    uint8_t old_val;
    uint8_t new_val;
    uint16_t old_notes;
    uint16_t new_notes;
    uint16_t group_id;
} SK_UndoEntry;

typedef struct {
    uint8_t highlight_same;
    uint8_t auto_clean_notes;
    uint8_t auto_notes_start;
    uint8_t show_timer;
    uint8_t error_mode;      /* SK_ErrorMode */
    uint8_t refresh_mode;    /* 0=DU, 1=DU4, 2=GL16 */
    uint8_t flip_180;
    uint8_t contrast_mode;   /* 0=Normal, 1=Alto, 2=Máximo (fits trailing pad byte) */
} SK_Options;

typedef struct {
    bool active;
    bool won;
    bool auto_solved;
    bool is_custom;
    SK_Difficulty difficulty;
    char title[48];
    uint64_t puzzle_hash;

    uint8_t given[SK_CELLS];
    uint8_t board[SK_CELLS];
    uint8_t solution[SK_CELLS];
    uint16_t notes[SK_CELLS]; /* bits 1..9 */

    int selected;
    bool notes_mode;
    int elapsed_sec;
    int hints_used;
    int mistakes_count;
    int moves_since_clean;

    SK_UndoEntry undo[SK_UNDO_MAX];
    int undo_len;
    uint16_t next_group_id;

    SK_Options opts;
    uint64_t solved_hashes[SK_MAX_SOLVED_HASHES];
    int solved_count;
} SK_Game;

void sk_rng_seed(SK_Rng *rng, uint64_t seed);
uint32_t sk_rng_next(SK_Rng *rng);

const char *sk_diff_label(SK_Difficulty diff);
uint64_t sk_puzzle_hash(const uint8_t given[SK_CELLS]);
int sk_count_clues(const uint8_t grid[SK_CELLS]);
int sk_count_filled(const uint8_t grid[SK_CELLS]);
bool sk_has_immediate_conflict(const uint8_t grid[SK_CELLS]);
uint16_t sk_cell_candidates(const uint8_t grid[SK_CELLS], int cell);

/* Solves grid and counts solutions up to max_solutions (pass 2 to test uniqueness). */
int sk_solve_count(const uint8_t grid[SK_CELLS], int max_solutions,
                   uint8_t out_solution[SK_CELLS], SK_Rng *rng);

/* Evaluates puzzle difficulty using human solving techniques. */
SK_Grade sk_grade_puzzle(const uint8_t grid[SK_CELLS]);

/* Generates a random unique-solution puzzle tuned for the requested difficulty. */
bool sk_generate_puzzle(SK_Difficulty diff, SK_Rng *rng,
                        uint8_t out_given[SK_CELLS], uint8_t out_solution[SK_CELLS],
                        SK_Grade *out_grade);

/* Gameplay lifecycle & actions */
void sk_game_defaults(SK_Game *g);
bool sk_game_start_puzzle(SK_Game *g, const uint8_t given[SK_CELLS],
                          SK_Difficulty diff, const char *title, bool is_custom);
bool sk_game_start_random(SK_Game *g, SK_Difficulty diff, SK_Rng *rng, uint32_t puzzle_num);
void sk_game_restart(SK_Game *g);
void sk_game_select(SK_Game *g, int cell);
bool sk_game_input_digit(SK_Game *g, int digit);
bool sk_game_erase(SK_Game *g);
bool sk_game_undo(SK_Game *g);
bool sk_game_fill_auto_notes(SK_Game *g);
bool sk_game_clear_all_notes(SK_Game *g);
bool sk_game_hint(SK_Game *g, int *out_cell, int *out_digit);
bool sk_game_cell_error(const SK_Game *g, int cell);
int  sk_game_digit_count(const SK_Game *g, int digit);
bool sk_game_digit_complete(const SK_Game *g, int digit);
bool sk_game_is_solved_hash(const SK_Game *g, uint64_t hash);
void sk_game_mark_solved_hash(SK_Game *g, uint64_t hash);

/* Non-blocking incremental solver job (never freezes UI, supports live % & cancel) */
typedef enum {
    SK_SOLVE_IDLE = 0,
    SK_SOLVE_LOGIC,
    SK_SOLVE_SEARCH,
    SK_SOLVE_FILLING,
    SK_SOLVE_DONE,
    SK_SOLVE_FAILED
} SK_SolvePhase;

typedef struct {
    uint8_t cell;
    uint8_t tried;
    uint16_t mask;
} SK_SolveFrame;

typedef struct {
    SK_SolvePhase phase;
    bool used_fallback;
    bool needed_search;

    uint8_t backup_board[SK_CELLS];
    uint16_t backup_notes[SK_CELLS];
    int backup_selected;

    uint8_t work[SK_CELLS];
    uint16_t rm[9], cm[9], bm[9];
    uint8_t target_sol[SK_CELLS];

    SK_SolveFrame stack[SK_CELLS];
    int depth;
    int max_depth_seen;
    int initial_empties;
    uint64_t nodes_explored;
    uint64_t max_nodes;

    uint8_t fill_order[SK_CELLS];
    int fill_total;
    int fill_idx;
    int fill_batch;

    int progress_pct;
    char status_text[72];
} SK_SolverJob;

void sk_solve_job_start(SK_SolverJob *job, const SK_Game *g);
/* Executes one bounded slice (~node_budget search nodes or one fill batch).
 * Returns true when state/UI changed and should be redrawn. */
bool sk_solve_job_step(SK_SolverJob *job, SK_Game *g, int node_budget);
void sk_solve_job_cancel(SK_SolverJob *job, SK_Game *g);

#ifdef __cplusplus
}
#endif

#endif /* SK_SUDOKU_H */
