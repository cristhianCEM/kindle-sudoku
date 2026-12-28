#include "sk_save.h"

#include <stdio.h>
#include <string.h>

#define SK_SAVE_MAGIC   0x4B534431u /* "KSD1" */
#define SK_SAVE_VERSION 1u

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint8_t active;
    uint8_t won;
    uint8_t is_custom;
    uint8_t difficulty;
    char title[48];
    uint64_t puzzle_hash;
    uint8_t given[SK_CELLS];
    uint8_t board[SK_CELLS];
    uint8_t solution[SK_CELLS];
    uint16_t notes[SK_CELLS];
    int32_t selected;
    int32_t elapsed_sec;
    int32_t hints_used;
    int32_t mistakes_count;
    SK_Options opts;
    int32_t solved_count;
    uint64_t solved_hashes[SK_MAX_SOLVED_HASHES];
} SK_SaveBlob;

bool sk_save_game(const SK_Game *g, const char *path) {
    if (!g || !path || !path[0]) return false;

    SK_SaveBlob blob;
    memset(&blob, 0, sizeof(blob));
    blob.magic = SK_SAVE_MAGIC;
    blob.version = SK_SAVE_VERSION;
    /* Backwards-compatible flag: bit 0 = active, bit 1 = auto_solved */
    blob.active = g->active ? (g->auto_solved ? 2u : 1u) : 0u;
    blob.won = g->won ? 1u : 0u;
    blob.is_custom = g->is_custom ? 1u : 0u;
    blob.difficulty = (uint8_t)g->difficulty;
    memcpy(blob.title, g->title, sizeof(blob.title));
    blob.puzzle_hash = g->puzzle_hash;
    memcpy(blob.given, g->given, SK_CELLS);
    memcpy(blob.board, g->board, SK_CELLS);
    memcpy(blob.solution, g->solution, SK_CELLS);
    memcpy(blob.notes, g->notes, sizeof(blob.notes));
    blob.selected = g->selected;
    blob.elapsed_sec = g->elapsed_sec;
    blob.hints_used = g->hints_used;
    blob.mistakes_count = g->mistakes_count;
    blob.opts = g->opts;
    blob.solved_count = (g->solved_count > SK_MAX_SOLVED_HASHES) ? SK_MAX_SOLVED_HASHES : g->solved_count;
    memcpy(blob.solved_hashes, g->solved_hashes, sizeof(blob.solved_hashes));

    char tmp[520];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = (fwrite(&blob, 1, sizeof(blob), f) == sizeof(blob));
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        remove(tmp);
        return false;
    }
#ifdef _WIN32
    remove(path);
#endif
    return (rename(tmp, path) == 0);
}

bool sk_load_game(SK_Game *g, const char *path) {
    if (!g || !path || !path[0]) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;

    SK_SaveBlob blob;
    size_t rd = fread(&blob, 1, sizeof(blob), f);
    fclose(f);
    if (rd != sizeof(blob)) return false;
    if (blob.magic != SK_SAVE_MAGIC || blob.version != SK_SAVE_VERSION) return false;

    g->active = (blob.active != 0);
    g->auto_solved = (blob.active == 2u);
    g->won = (blob.won != 0);
    g->is_custom = (blob.is_custom != 0);
    g->difficulty = (blob.difficulty <= SK_DIFF_EXPERT) ? (SK_Difficulty)blob.difficulty : SK_DIFF_MEDIUM;
    memcpy(g->title, blob.title, sizeof(g->title));
    g->title[sizeof(g->title) - 1] = '\0';
    g->puzzle_hash = blob.puzzle_hash;
    memcpy(g->given, blob.given, SK_CELLS);
    memcpy(g->board, blob.board, SK_CELLS);
    memcpy(g->solution, blob.solution, SK_CELLS);
    memcpy(g->notes, blob.notes, sizeof(g->notes));
    g->selected = (blob.selected >= 0 && blob.selected < SK_CELLS) ? blob.selected : 40;
    g->elapsed_sec = (blob.elapsed_sec >= 0) ? blob.elapsed_sec : 0;
    g->hints_used = (blob.hints_used >= 0) ? blob.hints_used : 0;
    g->mistakes_count = (blob.mistakes_count >= 0) ? blob.mistakes_count : 0;
    g->opts = blob.opts;
    if (g->opts.error_mode > SK_ERR_OFF) g->opts.error_mode = SK_ERR_CONFLICTS;
    if (g->opts.refresh_mode > 2) g->opts.refresh_mode = 2;
    if (g->opts.contrast_mode > 1) g->opts.contrast_mode = 0;
    g->solved_count = (blob.solved_count >= 0 && blob.solved_count <= SK_MAX_SOLVED_HASHES)
                      ? blob.solved_count : 0;
    memcpy(g->solved_hashes, blob.solved_hashes, sizeof(g->solved_hashes));
    g->undo_len = 0;
    g->notes_mode = false;
    g->moves_since_clean = 0;
    return true;
}
