#ifndef SK_LOADER_H
#define SK_LOADER_H

#include <stdbool.h>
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

/* Convenience scanner: scans override_dir if given, else Kindle & local folders. */
void sk_loader_scan_default(const char *override_dir, SK_PuzzleList *out_list);

#ifdef __cplusplus
}
#endif

#endif /* SK_LOADER_H */
