#ifndef SK_LOADER_H
#define SK_LOADER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "sk_sudoku.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SK_MAX_CUSTOM_PUZZLES 256

typedef struct {
    char title[48];
    char source_file[40];
    uint8_t given[SK_CELLS];
    SK_Difficulty difficulty;
    int clues;
    bool unique_solution;
    uint64_t hash;
} SK_CustomPuzzle;

typedef struct {
    SK_CustomPuzzle items[SK_MAX_CUSTOM_PUZZLES];
    int count;
    int rejected;
} SK_PuzzleList;

/* Parses a single text buffer (.txt / .sdm / .sdk / 9-line grids) into out_list. */
int sk_loader_parse_text(const char *text, const char *source_name, SK_PuzzleList *out_list);

/* Loads a single file into out_list. */
int sk_loader_load_file(const char *path, const char *source_name, SK_PuzzleList *out_list);

/* Scans a directory for .txt, .sdm, .sdk files and loads all valid puzzles. */
int sk_loader_scan_dir(const char *dir_path, SK_PuzzleList *out_list);

/* Convenience scanner: scans override_dir if given, else /mnt/us/sudokus & fallbacks. */
void sk_loader_scan_default(const char *override_dir, SK_PuzzleList *out_list);

/* Returns default folder where newly created custom puzzles are saved. */
const char *sk_loader_default_save_dir(const char *override_dir, char *buf, size_t buf_sz);

/* Validates and appends a user-created Sudoku puzzle to `<dir_path>/mis_sudokus.txt`.
 * Returns 1 on success, 0 on invalid/duplicate (with message in out_err), -1 on I/O error. */
int sk_loader_save_custom(const char *dir_path, const uint8_t given[SK_CELLS],
                          const SK_PuzzleList *existing,
                          SK_Difficulty *out_diff, bool *out_unique,
                          char *out_title, size_t title_sz,
                          char *out_path, size_t path_sz,
                          char *out_err, size_t err_sz);

/* Atomically rewrites an entire puzzle list to a file in standard 81-char format. */
bool sk_loader_write_file(const char *path, const SK_PuzzleList *list);

/* Appends a single validated puzzle directly to a specific file. */
int sk_loader_append_to_file(const char *file_path, const uint8_t given[SK_CELLS],
                             const char *title,
                             SK_Difficulty *out_diff, bool *out_unique,
                             char *out_title, size_t title_sz,
                             char *out_err, size_t err_sz);

/* Replaces puzzle at `index` inside `file_path` (clues and/or title). */
int sk_loader_update_puzzle(const char *file_path, int index,
                            const uint8_t given[SK_CELLS], const char *new_title,
                            SK_Difficulty *out_diff, bool *out_unique,
                            char *out_err, size_t err_sz);

/* Deletes puzzle at `index` from `file_path`. */
int sk_loader_delete_puzzle(const char *file_path, int index, char *out_err, size_t err_sz);

/* Moves puzzle at `index` from `src_path` to `dst_path` (safely appends before deleting). */
int sk_loader_move_puzzle(const char *src_path, int index, const char *dst_path,
                          char *out_err, size_t err_sz);

#ifdef __cplusplus
}
#endif

#endif /* SK_LOADER_H */
