#include "sk_sudoku.h"

#include <stdio.h>
#include <string.h>

#define ALL_DIGITS 0x3FEu /* bits 1..9 */

static inline int row_of(int c) { return c / 9; }
static inline int col_of(int c) { return c % 9; }
static inline int box_of(int c) { return (row_of(c) / 3) * 3 + (col_of(c) / 3); }

static inline int popcount16(uint16_t x) {
    int n = 0;
    while (x) { x &= (uint16_t)(x - 1u); n++; }
    return n;
}

static inline int first_bit(uint16_t x) {
    for (int d = 1; d <= 9; d++) {
        if (x & (1u << d)) return d;
    }
    return 0;
}

/* ---------- xorshift64* PRNG ---------- */

void sk_rng_seed(SK_Rng *rng, uint64_t seed) {
    rng->state = seed ? seed : 0x9E3779B97F4A7C15ULL;
    (void)sk_rng_next(rng);
    (void)sk_rng_next(rng);
}

uint32_t sk_rng_next(SK_Rng *rng) {
    uint64_t x = rng->state;
    if (x == 0) x = 0x9E3779B97F4A7C15ULL;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng->state = x;
    return (uint32_t)((x * 2685821657736338717ULL) >> 32);
}

static void shuffle_ints(int *arr, int n, SK_Rng *rng) {
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(sk_rng_next(rng) % (uint32_t)(i + 1));
        int tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
    }
}

/* ---------- Helpers ---------- */

const char *sk_diff_label(SK_Difficulty diff) {
    switch (diff) {
        case SK_DIFF_EASY:   return "FÁCIL";
        case SK_DIFF_MEDIUM: return "MEDIO";
        case SK_DIFF_HARD:   return "DIFÍCIL";
        case SK_DIFF_EXPERT: return "EXPERTO";
        default:             return "MEDIO";
    }
}

uint64_t sk_puzzle_hash(const uint8_t given[SK_CELLS]) {
    uint64_t h = 14695981039346656037ULL;
    for (int i = 0; i < SK_CELLS; i++) {
        h ^= (uint64_t)(given[i] + '0');
        h *= 1099511628211ULL;
    }
    return h;
}

int sk_count_clues(const uint8_t grid[SK_CELLS]) {
    int n = 0;
    for (int i = 0; i < SK_CELLS; i++) {
        if (grid[i] >= 1 && grid[i] <= 9) n++;
    }
    return n;
}

int sk_count_filled(const uint8_t grid[SK_CELLS]) {
    return sk_count_clues(grid);
}

bool sk_has_immediate_conflict(const uint8_t grid[SK_CELLS]) {
    uint16_t rm[9] = {0}, cm[9] = {0}, bm[9] = {0};
    for (int i = 0; i < SK_CELLS; i++) {
        uint8_t d = grid[i];
        if (d == 0) continue;
        if (d > 9) return true;
        uint16_t bit = (uint16_t)(1u << d);
        int r = row_of(i), c = col_of(i), b = box_of(i);
        if ((rm[r] & bit) || (cm[c] & bit) || (bm[b] & bit)) return true;
        rm[r] |= bit; cm[c] |= bit; bm[b] |= bit;
    }
    return false;
}

uint16_t sk_cell_candidates(const uint8_t grid[SK_CELLS], int cell) {
    if (cell < 0 || cell >= SK_CELLS || grid[cell] != 0) return 0;
    int r = row_of(cell), c = col_of(cell), b = box_of(cell);
    uint16_t used = 0;
    for (int i = 0; i < 9; i++) {
        uint8_t rv = grid[r * 9 + i];
        uint8_t cv = grid[i * 9 + c];
        int br = (b / 3) * 3 + (i / 3);
        int bc = (b % 3) * 3 + (i % 3);
        uint8_t bv = grid[br * 9 + bc];
        if (rv >= 1 && rv <= 9) used |= (uint16_t)(1u << rv);
        if (cv >= 1 && cv <= 9) used |= (uint16_t)(1u << cv);
        if (bv >= 1 && bv <= 9) used |= (uint16_t)(1u << bv);
    }
    return (uint16_t)(ALL_DIGITS & ~used);
}

/* ---------- Bitmask MRV backtracking solver ---------- */

typedef struct {
    uint8_t grid[SK_CELLS];
    uint16_t rm[9], cm[9], bm[9];
    int max_sol;
    int found;
    uint64_t nodes;
    uint64_t max_nodes;
    uint8_t first_sol[SK_CELLS];
    SK_Rng *rng;
} SolverCtx;

static void solve_rec(SolverCtx *ctx) {
    if (ctx->found >= ctx->max_sol) return;
    if (ctx->max_nodes > 0 && ctx->nodes >= ctx->max_nodes) return;
    ctx->nodes++;

    int best = -1;
    uint16_t best_mask = 0;
    int best_cnt = 10;

    for (int i = 0; i < SK_CELLS; i++) {
        if (ctx->grid[i] != 0) continue;
        int r = row_of(i), c = col_of(i), b = box_of(i);
        uint16_t mask = (uint16_t)(ALL_DIGITS & ~(ctx->rm[r] | ctx->cm[c] | ctx->bm[b]));
        int cnt = popcount16(mask);
        if (cnt == 0) return;
        if (cnt < best_cnt) {
            best_cnt = cnt;
            best = i;
            best_mask = mask;
            if (cnt == 1) break;
        }
    }

    if (best < 0) {
        if (ctx->found == 0) memcpy(ctx->first_sol, ctx->grid, SK_CELLS);
        ctx->found++;
        return;
    }

    int digits[9];
    int n_dig = 0;
    for (int d = 1; d <= 9; d++) {
        if (best_mask & (1u << d)) digits[n_dig++] = d;
    }
    if (ctx->rng && n_dig > 1) {
        shuffle_ints(digits, n_dig, ctx->rng);
    }

    int r = row_of(best), c = col_of(best), b = box_of(best);
    for (int k = 0; k < n_dig; k++) {
        int d = digits[k];
        uint16_t bit = (uint16_t)(1u << d);
        ctx->grid[best] = (uint8_t)d;
        ctx->rm[r] |= bit; ctx->cm[c] |= bit; ctx->bm[b] |= bit;

        solve_rec(ctx);

        ctx->grid[best] = 0;
        ctx->rm[r] &= (uint16_t)~bit;
        ctx->cm[c] &= (uint16_t)~bit;
        ctx->bm[b] &= (uint16_t)~bit;
        if (ctx->found >= ctx->max_sol) return;
    }
}

int sk_solve_count(const uint8_t grid[SK_CELLS], int max_solutions,
                   uint8_t out_solution[SK_CELLS], SK_Rng *rng) {
    if (max_solutions <= 0 || sk_has_immediate_conflict(grid)) return 0;
    SolverCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    memcpy(ctx.grid, grid, SK_CELLS);
    ctx.max_sol = max_solutions;
    /* Safety node cap so pathological 17-clue unsolvable custom puzzles never freeze the Kindle */
    ctx.max_nodes = 400000ULL;
    ctx.rng = rng;

    for (int i = 0; i < SK_CELLS; i++) {
        uint8_t d = grid[i];
        if (d >= 1 && d <= 9) {
            uint16_t bit = (uint16_t)(1u << d);
            ctx.rm[row_of(i)] |= bit;
            ctx.cm[col_of(i)] |= bit;
            ctx.bm[box_of(i)] |= bit;
        }
    }

    solve_rec(&ctx);
    if (ctx.found > 0 && out_solution) {
        memcpy(out_solution, ctx.first_sol, SK_CELLS);
    }
    return ctx.found;
}

/* ---------- Human-technique difficulty grader ---------- */

static void eliminate_peers(uint16_t cand[SK_CELLS], int cell, int d) {
    uint16_t clr = (uint16_t)~(1u << d);
    int r = row_of(cell), c = col_of(cell), b = box_of(cell);
    for (int i = 0; i < 9; i++) {
        cand[r * 9 + i] &= clr;
        cand[i * 9 + c] &= clr;
        int br = (b / 3) * 3 + (i / 3);
        int bc = (b % 3) * 3 + (i % 3);
        cand[br * 9 + bc] &= clr;
    }
}

static void unit_cells(int kind, int idx, int out[9]) {
    if (kind == 0) {
        for (int i = 0; i < 9; i++) out[i] = idx * 9 + i;
    } else if (kind == 1) {
        for (int i = 0; i < 9; i++) out[i] = i * 9 + idx;
    } else {
        int br = (idx / 3) * 3, bc = (idx % 3) * 3;
        for (int i = 0; i < 9; i++) out[i] = (br + i / 3) * 9 + (bc + i % 3);
    }
}

static bool step_locked_candidates(uint16_t cand[SK_CELLS]) {
    bool changed = false;
    /* Pointing: digit in box restricted to single row or col */
    for (int b = 0; b < 9; b++) {
        int cells[9]; unit_cells(2, b, cells);
        for (int d = 1; d <= 9; d++) {
            uint16_t bit = (uint16_t)(1u << d);
            int r_seen = -1, c_seen = -1, cnt = 0;
            bool same_r = true, same_c = true;
            for (int k = 0; k < 9; k++) {
                if (!(cand[cells[k]] & bit)) continue;
                int r = row_of(cells[k]), c = col_of(cells[k]);
                if (cnt == 0) { r_seen = r; c_seen = c; }
                else {
                    if (r != r_seen) same_r = false;
                    if (c != c_seen) same_c = false;
                }
                cnt++;
            }
            if (cnt >= 2 && same_r) {
                for (int c = 0; c < 9; c++) {
                    int idx = r_seen * 9 + c;
                    if (box_of(idx) != b && (cand[idx] & bit)) {
                        cand[idx] &= (uint16_t)~bit;
                        changed = true;
                    }
                }
            }
            if (cnt >= 2 && same_c) {
                for (int r = 0; r < 9; r++) {
                    int idx = r * 9 + c_seen;
                    if (box_of(idx) != b && (cand[idx] & bit)) {
                        cand[idx] &= (uint16_t)~bit;
                        changed = true;
                    }
                }
            }
        }
    }
    /* Claiming: digit in row/col restricted to single box */
    for (int kind = 0; kind < 2; kind++) {
        for (int u = 0; u < 9; u++) {
            int cells[9]; unit_cells(kind, u, cells);
            for (int d = 1; d <= 9; d++) {
                uint16_t bit = (uint16_t)(1u << d);
                int b_seen = -1, cnt = 0;
                bool same_b = true;
                for (int k = 0; k < 9; k++) {
                    if (!(cand[cells[k]] & bit)) continue;
                    int b = box_of(cells[k]);
                    if (cnt == 0) b_seen = b;
                    else if (b != b_seen) same_b = false;
                    cnt++;
                }
                if (cnt >= 2 && same_b) {
                    int bcells[9]; unit_cells(2, b_seen, bcells);
                    for (int k = 0; k < 9; k++) {
                        int idx = bcells[k];
                        bool in_u = (kind == 0) ? (row_of(idx) == u) : (col_of(idx) == u);
                        if (!in_u && (cand[idx] & bit)) {
                            cand[idx] &= (uint16_t)~bit;
                            changed = true;
                        }
                    }
                }
            }
        }
    }
    return changed;
}

static bool step_naked_pairs(uint16_t cand[SK_CELLS]) {
    bool changed = false;
    for (int kind = 0; kind < 3; kind++) {
        for (int u = 0; u < 9; u++) {
            int cells[9]; unit_cells(kind, u, cells);
            for (int i = 0; i < 9; i++) {
                uint16_t mi = cand[cells[i]];
                if (popcount16(mi) != 2) continue;
                for (int j = i + 1; j < 9; j++) {
                    if (cand[cells[j]] != mi) continue;
                    for (int k = 0; k < 9; k++) {
                        if (k == i || k == j) continue;
                        uint16_t prev = cand[cells[k]];
                        cand[cells[k]] &= (uint16_t)~mi;
                        if (cand[cells[k]] != prev) changed = true;
                    }
                }
            }
        }
    }
    return changed;
}

static bool step_hidden_pairs(uint16_t cand[SK_CELLS]) {
    bool changed = false;
    for (int kind = 0; kind < 3; kind++) {
        for (int u = 0; u < 9; u++) {
            int cells[9]; unit_cells(kind, u, cells);
            uint16_t pos[10] = {0};
            for (int d = 1; d <= 9; d++) {
                uint16_t bit = (uint16_t)(1u << d);
                for (int k = 0; k < 9; k++) {
                    if (cand[cells[k]] & bit) pos[d] |= (uint16_t)(1u << k);
                }
            }
            for (int d1 = 1; d1 <= 9; d1++) {
                if (popcount16(pos[d1]) != 2) continue;
                for (int d2 = d1 + 1; d2 <= 9; d2++) {
                    if (pos[d1] != pos[d2]) continue;
                    uint16_t pair_mask = (uint16_t)((1u << d1) | (1u << d2));
                    for (int k = 0; k < 9; k++) {
                        if (!(pos[d1] & (1u << k))) continue;
                        if (cand[cells[k]] != pair_mask) {
                            cand[cells[k]] = pair_mask;
                            changed = true;
                        }
                    }
                }
            }
        }
    }
    return changed;
}

SK_Grade sk_grade_puzzle(const uint8_t grid[SK_CELLS]) {
    SK_Grade gr;
    memset(&gr, 0, sizeof(gr));
    gr.clues = sk_count_clues(grid);

    uint8_t work[SK_CELLS];
    uint16_t cand[SK_CELLS];
    memcpy(work, grid, SK_CELLS);
    for (int i = 0; i < SK_CELLS; i++) {
        cand[i] = (work[i] == 0) ? sk_cell_candidates(work, i) : 0;
    }

    int filled = gr.clues;
    int max_tech = 0;
    int score = 0;

    while (filled < SK_CELLS) {
        bool progress = false;

        /* 0. Naked single */
        for (int i = 0; i < SK_CELLS; i++) {
            if (work[i] == 0 && popcount16(cand[i]) == 1) {
                int d = first_bit(cand[i]);
                work[i] = (uint8_t)d;
                cand[i] = 0;
                eliminate_peers(cand, i, d);
                filled++;
                score += 1;
                progress = true;
                break;
            }
        }
        if (progress) continue;

        /* 1. Hidden single */
        for (int kind = 0; kind < 3 && !progress; kind++) {
            for (int u = 0; u < 9 && !progress; u++) {
                int cells[9]; unit_cells(kind, u, cells);
                for (int d = 1; d <= 9; d++) {
                    uint16_t bit = (uint16_t)(1u << d);
                    int where = -1, cnt = 0;
                    for (int k = 0; k < 9; k++) {
                        if (cand[cells[k]] & bit) { where = cells[k]; cnt++; }
                    }
                    if (cnt == 1) {
                        work[where] = (uint8_t)d;
                        cand[where] = 0;
                        eliminate_peers(cand, where, d);
                        filled++;
                        score += 2;
                        if (max_tech < 1) max_tech = 1;
                        progress = true;
                        break;
                    }
                }
            }
        }
        if (progress) continue;

        /* 2. Locked candidates */
        if (step_locked_candidates(cand)) {
            score += 8;
            if (max_tech < 2) max_tech = 2;
            continue;
        }

        /* 3. Naked & hidden pairs */
        if (step_naked_pairs(cand)) {
            score += 12;
            if (max_tech < 3) max_tech = 3;
            continue;
        }
        if (step_hidden_pairs(cand)) {
            score += 16;
            if (max_tech < 3) max_tech = 3;
            continue;
        }

        /* 4. Needs deeper logic / backtracking */
        max_tech = 4;
        score += 45;
        break;
    }

    gr.solved_by_logic = (filled == SK_CELLS);
    gr.max_technique = max_tech;
    gr.score = score;

    if (gr.solved_by_logic && max_tech <= 1 && gr.clues >= 36) {
        gr.difficulty = SK_DIFF_EASY;
    } else if (gr.solved_by_logic && max_tech <= 1 && gr.clues >= 32) {
        gr.difficulty = SK_DIFF_MEDIUM;
    } else if (gr.solved_by_logic && max_tech <= 2 && gr.clues >= 31 && score <= 75) {
        gr.difficulty = SK_DIFF_MEDIUM;
    } else if (gr.clues >= 27 && (max_tech <= 3 || (gr.clues >= 29 && score <= 115))) {
        gr.difficulty = SK_DIFF_HARD;
    } else {
        gr.difficulty = SK_DIFF_EXPERT;
    }
    return gr;
}

/* ---------- Random unique-solution generator ---------- */

static int diff_distance(SK_Difficulty target, const SK_Grade *gr) {
    int dist = 0;
    int tmin = 38, tmax = 43;
    switch (target) {
        case SK_DIFF_EASY:   tmin = 38; tmax = 43; break;
        case SK_DIFF_MEDIUM: tmin = 32; tmax = 37; break;
        case SK_DIFF_HARD:   tmin = 27; tmax = 31; break;
        case SK_DIFF_EXPERT: tmin = 22; tmax = 27; break;
    }
    if (gr->difficulty != target) {
        int d = (int)gr->difficulty - (int)target;
        dist += (d < 0 ? -d : d) * 40;
    }
    if (gr->clues < tmin) dist += (tmin - gr->clues) * 4;
    if (gr->clues > tmax) dist += (gr->clues - tmax) * 4;
    return dist;
}

static void generate_candidate(SK_Difficulty target, SK_Rng *rng,
                               uint8_t out_given[SK_CELLS], uint8_t out_sol[SK_CELLS],
                               SK_Grade *out_grade) {
    uint8_t empty[SK_CELLS] = {0};
    sk_solve_count(empty, 1, out_sol, rng);
    memcpy(out_given, out_sol, SK_CELLS);

    int min_clues = 38;
    int max_clues = 42;
    switch (target) {
        case SK_DIFF_EASY:   min_clues = 38; max_clues = 42; break;
        case SK_DIFF_MEDIUM: min_clues = 32; max_clues = 36; break;
        case SK_DIFF_HARD:   min_clues = 27; max_clues = 31; break;
        case SK_DIFF_EXPERT: min_clues = 23; max_clues = 27; break;
    }
    int goal = min_clues + (int)(sk_rng_next(rng) % (uint32_t)(max_clues - min_clues + 1));

    /* 180-degree symmetric pair order (41 indices: 0..40, center is 40) */
    int pairs[41];
    for (int i = 0; i < 41; i++) pairs[i] = i;
    shuffle_ints(pairs, 41, rng);

    int clues = SK_CELLS;
    for (int k = 0; k < 41 && clues > goal; k++) {
        int a = pairs[k];
        int b = 80 - a;
        if (out_given[a] == 0) continue;
        if (a != b && clues - 2 < min_clues - 1) continue;

        uint8_t va = out_given[a], vb = out_given[b];
        out_given[a] = 0;
        out_given[b] = 0;

        if (sk_solve_count(out_given, 2, NULL, NULL) != 1) {
            out_given[a] = va;
            out_given[b] = vb;
        } else {
            clues -= (a == b) ? 1 : 2;
        }
    }

    /* If Hard/Expert still has too many clues, do an asymmetric polish pass */
    if (target >= SK_DIFF_HARD && clues > max_clues) {
        int cells[SK_CELLS];
        for (int i = 0; i < SK_CELLS; i++) cells[i] = i;
        shuffle_ints(cells, SK_CELLS, rng);
        for (int k = 0; k < SK_CELLS && clues > goal; k++) {
            int idx = cells[k];
            if (out_given[idx] == 0) continue;
            uint8_t v = out_given[idx];
            out_given[idx] = 0;
            if (sk_solve_count(out_given, 2, NULL, NULL) != 1) {
                out_given[idx] = v;
            } else {
                clues--;
            }
        }
    }

    *out_grade = sk_grade_puzzle(out_given);
}

bool sk_generate_puzzle(SK_Difficulty diff, SK_Rng *rng,
                        uint8_t out_given[SK_CELLS], uint8_t out_solution[SK_CELLS],
                        SK_Grade *out_grade) {
    uint8_t best_g[SK_CELLS], best_s[SK_CELLS];
    SK_Grade best_gr;
    int best_dist = 1 << 30;
    int attempts = (diff == SK_DIFF_EXPERT) ? 16 : (diff == SK_DIFF_HARD ? 16 : 8);

    for (int a = 0; a < attempts; a++) {
        uint8_t cand_g[SK_CELLS], cand_s[SK_CELLS];
        SK_Grade cand_gr;
        generate_candidate(diff, rng, cand_g, cand_s, &cand_gr);
        int dist = diff_distance(diff, &cand_gr);
        if (dist < best_dist) {
            best_dist = dist;
            memcpy(best_g, cand_g, SK_CELLS);
            memcpy(best_s, cand_s, SK_CELLS);
            best_gr = cand_gr;
            if (cand_gr.difficulty == diff && dist == 0) break;
        }
    }

    if (best_dist == (1 << 30)) return false;
    memcpy(out_given, best_g, SK_CELLS);
    memcpy(out_solution, best_s, SK_CELLS);
    if (out_grade) *out_grade = best_gr;
    return true;
}

/* ---------- Gameplay logic ---------- */

static void push_undo(SK_Game *g, int cell, uint8_t old_v, uint8_t new_v,
                      uint16_t old_n, uint16_t new_n, uint16_t group_id) {
    if (g->undo_len >= SK_UNDO_MAX) {
        /* Drop oldest group cleanly */
        uint16_t drop = g->undo[0].group_id;
        int start = 0;
        while (start < g->undo_len && g->undo[start].group_id == drop) start++;
        if (start == 0) start = 1;
        memmove(g->undo, g->undo + start, (size_t)(g->undo_len - start) * sizeof(SK_UndoEntry));
        g->undo_len -= start;
    }
    SK_UndoEntry *e = &g->undo[g->undo_len++];
    e->cell = (uint8_t)cell;
    e->old_val = old_v;
    e->new_val = new_v;
    e->old_notes = old_n;
    e->new_notes = new_n;
    e->group_id = group_id;
}

static uint16_t alloc_group(SK_Game *g) {
    g->next_group_id++;
    if (g->next_group_id == 0) g->next_group_id = 1;
    return g->next_group_id;
}

void sk_game_defaults(SK_Game *g) {
    memset(g, 0, sizeof(*g));
    g->selected = 40; /* Center cell */
    g->next_group_id = 1;
    g->opts.highlight_same = 1;
    g->opts.auto_clean_notes = 1;
    g->opts.auto_notes_start = 0;
    g->opts.show_timer = 1;
    g->opts.error_mode = SK_ERR_CONFLICTS;
    g->opts.refresh_mode = 2; /* GL16 paper quality default */
    g->opts.flip_180 = 0;
}

static bool check_victory(const SK_Game *g) {
    for (int i = 0; i < SK_CELLS; i++) {
        if (g->board[i] < 1 || g->board[i] > 9) return false;
    }
    return !sk_has_immediate_conflict(g->board);
}

bool sk_game_start_puzzle(SK_Game *g, const uint8_t given[SK_CELLS],
                          SK_Difficulty diff, const char *title, bool is_custom) {
    uint8_t sol[SK_CELLS] = {0};
    int count = sk_solve_count(given, 1, sol, NULL);
    if (count == 0) return false;

    memcpy(g->given, given, SK_CELLS);
    memcpy(g->board, given, SK_CELLS);
    memcpy(g->solution, sol, SK_CELLS);
    memset(g->notes, 0, sizeof(g->notes));

    g->active = true;
    g->won = false;
    g->auto_solved = false;
    g->is_custom = is_custom;
    g->difficulty = diff;
    g->puzzle_hash = sk_puzzle_hash(given);
    snprintf(g->title, sizeof(g->title), "%s", title ? title : sk_diff_label(diff));

    g->elapsed_sec = 0;
    g->hints_used = 0;
    g->mistakes_count = 0;
    g->moves_since_clean = 0;
    g->undo_len = 0;
    g->notes_mode = false;

    /* Select first empty cell cleanly */
    g->selected = 40;
    if (g->given[g->selected] != 0) {
        for (int i = 0; i < SK_CELLS; i++) {
            if (g->given[i] == 0) { g->selected = i; break; }
        }
    }

    if (g->opts.auto_notes_start) {
        for (int i = 0; i < SK_CELLS; i++) {
            if (g->board[i] == 0) g->notes[i] = sk_cell_candidates(g->board, i);
        }
    }
    return true;
}

bool sk_game_start_random(SK_Game *g, SK_Difficulty diff, SK_Rng *rng, uint32_t puzzle_num) {
    uint8_t given[SK_CELLS], sol[SK_CELLS];
    SK_Grade gr;
    if (!sk_generate_puzzle(diff, rng, given, sol, &gr)) return false;
    char title[48];
    snprintf(title, sizeof(title), "%s · #%03u", sk_diff_label(diff), puzzle_num % 1000u);
    return sk_game_start_puzzle(g, given, diff, title, false);
}

void sk_game_restart(SK_Game *g) {
    if (!g->active) return;
    memcpy(g->board, g->given, SK_CELLS);
    memset(g->notes, 0, sizeof(g->notes));
    g->won = false;
    g->auto_solved = false;
    g->elapsed_sec = 0;
    g->hints_used = 0;
    g->mistakes_count = 0;
    g->moves_since_clean = 0;
    g->undo_len = 0;
    g->notes_mode = false;
    if (g->opts.auto_notes_start) {
        for (int i = 0; i < SK_CELLS; i++) {
            if (g->board[i] == 0) g->notes[i] = sk_cell_candidates(g->board, i);
        }
    }
}

void sk_game_select(SK_Game *g, int cell) {
    if (cell >= 0 && cell < SK_CELLS) g->selected = cell;
}

static void clean_peer_notes_grouped(SK_Game *g, int cell, int digit, uint16_t gid) {
    uint16_t bit = (uint16_t)(1u << digit);
    int r = row_of(cell), c = col_of(cell), b = box_of(cell);
    for (int i = 0; i < SK_CELLS; i++) {
        if (i == cell) continue;
        if (row_of(i) == r || col_of(i) == c || box_of(i) == b) {
            if (g->notes[i] & bit) {
                uint16_t old_n = g->notes[i];
                uint16_t new_n = (uint16_t)(old_n & ~bit);
                g->notes[i] = new_n;
                push_undo(g, i, g->board[i], g->board[i], old_n, new_n, gid);
            }
        }
    }
}

bool sk_game_input_digit(SK_Game *g, int digit) {
    if (!g->active || g->won || g->selected < 0 || g->selected >= SK_CELLS) return false;
    if (digit < 1 || digit > 9) return false;
    int idx = g->selected;
    if (g->given[idx] != 0) return false;

    uint16_t gid = alloc_group(g);
    if (g->notes_mode) {
        if (g->board[idx] != 0) return false;
        uint16_t old_n = g->notes[idx];
        uint16_t new_n = (uint16_t)(old_n ^ (1u << digit));
        g->notes[idx] = new_n;
        push_undo(g, idx, 0, 0, old_n, new_n, gid);
        g->moves_since_clean++;
        return true;
    }

    uint8_t old_v = g->board[idx];
    uint16_t old_n = g->notes[idx];
    uint8_t new_v = (old_v == (uint8_t)digit) ? 0 : (uint8_t)digit;
    g->board[idx] = new_v;
    g->notes[idx] = 0;
    g->auto_solved = false;
    push_undo(g, idx, old_v, new_v, old_n, 0, gid);

    if (new_v != 0) {
        if (g->opts.auto_clean_notes) {
            clean_peer_notes_grouped(g, idx, new_v, gid);
        }
        if (g->solution[idx] != 0 && new_v != g->solution[idx]) {
            g->mistakes_count++;
        }
        if (check_victory(g)) {
            g->won = true;
            sk_game_mark_solved_hash(g, g->puzzle_hash);
        }
    }
    g->moves_since_clean++;
    return true;
}

bool sk_game_erase(SK_Game *g) {
    if (!g->active || g->won || g->selected < 0 || g->selected >= SK_CELLS) return false;
    int idx = g->selected;
    if (g->given[idx] != 0) return false;
    if (g->board[idx] == 0 && g->notes[idx] == 0) return false;

    uint16_t gid = alloc_group(g);
    push_undo(g, idx, g->board[idx], 0, g->notes[idx], 0, gid);
    g->board[idx] = 0;
    g->notes[idx] = 0;
    g->auto_solved = false;
    g->moves_since_clean++;
    return true;
}

bool sk_game_undo(SK_Game *g) {
    if (!g->active || g->undo_len <= 0) return false;
    uint16_t gid = g->undo[g->undo_len - 1].group_id;
    while (g->undo_len > 0 && g->undo[g->undo_len - 1].group_id == gid) {
        SK_UndoEntry e = g->undo[--g->undo_len];
        g->board[e.cell] = e.old_val;
        g->notes[e.cell] = e.old_notes;
    }
    g->won = false;
    g->auto_solved = false;
    g->moves_since_clean++;
    return true;
}

bool sk_game_fill_auto_notes(SK_Game *g) {
    if (!g->active || g->won) return false;
    uint16_t gid = alloc_group(g);
    bool changed = false;
    for (int i = 0; i < SK_CELLS; i++) {
        if (g->board[i] != 0) continue;
        uint16_t cands = sk_cell_candidates(g->board, i);
        if (cands != g->notes[i]) {
            push_undo(g, i, 0, 0, g->notes[i], cands, gid);
            g->notes[i] = cands;
            changed = true;
        }
    }
    if (changed) g->moves_since_clean++;
    return changed;
}

bool sk_game_clear_all_notes(SK_Game *g) {
    if (!g->active) return false;
    uint16_t gid = alloc_group(g);
    bool changed = false;
    for (int i = 0; i < SK_CELLS; i++) {
        if (g->notes[i] != 0) {
            push_undo(g, i, g->board[i], g->board[i], g->notes[i], 0, gid);
            g->notes[i] = 0;
            changed = true;
        }
    }
    if (changed) g->moves_since_clean++;
    return changed;
}

bool sk_game_hint(SK_Game *g, int *out_cell, int *out_digit) {
    if (!g->active || g->won) return false;

    int target = -1;
    /* Prefer selected cell if it is empty or wrong */
    if (g->selected >= 0 && g->selected < SK_CELLS && g->given[g->selected] == 0) {
        if (g->board[g->selected] == 0 || g->board[g->selected] != g->solution[g->selected]) {
            target = g->selected;
        }
    }
    /* Otherwise pick empty/wrong cell with fewest legal candidates */
    if (target < 0) {
        int best_cnt = 10;
        for (int i = 0; i < SK_CELLS; i++) {
            if (g->given[i] != 0) continue;
            if (g->board[i] != 0 && g->board[i] != g->solution[i]) {
                target = i;
                break;
            }
            if (g->board[i] == 0) {
                int cnt = popcount16(sk_cell_candidates(g->board, i));
                if (cnt < best_cnt) { best_cnt = cnt; target = i; }
            }
        }
    }
    if (target < 0 || g->solution[target] == 0) return false;

    int d = g->solution[target];
    uint16_t gid = alloc_group(g);
    push_undo(g, target, g->board[target], (uint8_t)d, g->notes[target], 0, gid);
    g->board[target] = (uint8_t)d;
    g->notes[target] = 0;
    g->selected = target;
    g->hints_used++;
    if (g->opts.auto_clean_notes) {
        clean_peer_notes_grouped(g, target, d, gid);
    }
    if (check_victory(g)) {
        g->won = true;
        sk_game_mark_solved_hash(g, g->puzzle_hash);
    }
    if (out_cell) *out_cell = target;
    if (out_digit) *out_digit = d;
    g->moves_since_clean++;
    return true;
}

bool sk_game_cell_error(const SK_Game *g, int cell) {
    if (cell < 0 || cell >= SK_CELLS) return false;
    uint8_t v = g->board[cell];
    if (v == 0) return false;
    if (g->opts.error_mode == SK_ERR_OFF) return false;
    if (g->opts.error_mode == SK_ERR_SOLUTION) {
        return (g->given[cell] == 0 && g->solution[cell] != 0 && v != g->solution[cell]);
    }
    /* Duplicate conflict in row/col/box */
    int r = row_of(cell), c = col_of(cell), b = box_of(cell);
    for (int i = 0; i < SK_CELLS; i++) {
        if (i == cell || g->board[i] != v) continue;
        if (row_of(i) == r || col_of(i) == c || box_of(i) == b) return true;
    }
    return false;
}

int sk_game_digit_count(const SK_Game *g, int digit) {
    int n = 0;
    for (int i = 0; i < SK_CELLS; i++) {
        if (g->board[i] == (uint8_t)digit) n++;
    }
    return n;
}

bool sk_game_digit_complete(const SK_Game *g, int digit) {
    int n = 0;
    for (int i = 0; i < SK_CELLS; i++) {
        if (g->board[i] == (uint8_t)digit) {
            if (g->opts.error_mode != SK_ERR_OFF && sk_game_cell_error(g, i)) return false;
            n++;
        }
    }
    return (n == 9);
}

bool sk_game_is_solved_hash(const SK_Game *g, uint64_t hash) {
    for (int i = 0; i < g->solved_count; i++) {
        if (g->solved_hashes[i] == hash) return true;
    }
    return false;
}

void sk_game_mark_solved_hash(SK_Game *g, uint64_t hash) {
    if (sk_game_is_solved_hash(g, hash)) return;
    if (g->solved_count < SK_MAX_SOLVED_HASHES) {
        g->solved_hashes[g->solved_count++] = hash;
    } else {
        memmove(g->solved_hashes, g->solved_hashes + 1,
                (SK_MAX_SOLVED_HASHES - 1) * sizeof(uint64_t));
        g->solved_hashes[SK_MAX_SOLVED_HASHES - 1] = hash;
    }
}

/* ---------- Incremental non-blocking solver job ---------- */

static void job_load_board(SK_SolverJob *job, const uint8_t src[SK_CELLS]) {
    memcpy(job->work, src, SK_CELLS);
    memset(job->rm, 0, sizeof(job->rm));
    memset(job->cm, 0, sizeof(job->cm));
    memset(job->bm, 0, sizeof(job->bm));
    job->depth = 0;
    job->max_depth_seen = 0;
    job->initial_empties = 0;
    job->fill_total = 0;
    job->fill_idx = 0;

    for (int i = 0; i < SK_CELLS; i++) {
        uint8_t d = src[i];
        if (d >= 1 && d <= 9) {
            uint16_t bit = (uint16_t)(1u << d);
            job->rm[row_of(i)] |= bit;
            job->cm[col_of(i)] |= bit;
            job->bm[box_of(i)] |= bit;
        } else {
            job->initial_empties++;
        }
    }
}

static void job_prepare_fill_order(SK_SolverJob *job, const SK_Game *g) {
    /* Order empty/wrong cells by human logic (naked/hidden singles first, then remaining) */
    uint8_t sim[SK_CELLS];
    memcpy(sim, job->used_fallback ? g->given : g->board, SK_CELLS);
    bool queued[SK_CELLS] = {false};
    int n = 0;

    /* First reveal any cells where player had a wrong digit (when falling back to given) */
    if (job->used_fallback) {
        for (int i = 0; i < SK_CELLS; i++) {
            if (g->given[i] == 0 && g->board[i] != 0 && g->board[i] != job->target_sol[i]) {
                job->fill_order[n++] = (uint8_t)i;
                queued[i] = true;
            }
        }
    }

    uint16_t cand[SK_CELLS];
    for (int i = 0; i < SK_CELLS; i++) {
        cand[i] = (sim[i] == 0) ? sk_cell_candidates(sim, i) : 0;
    }

    bool progress = true;
    while (progress) {
        progress = false;
        for (int i = 0; i < SK_CELLS; i++) {
            if (sim[i] == 0 && popcount16(cand[i]) == 1) {
                int d = job->target_sol[i];
                sim[i] = (uint8_t)d;
                cand[i] = 0;
                eliminate_peers(cand, i, d);
                if (!queued[i] && g->board[i] != job->target_sol[i]) {
                    job->fill_order[n++] = (uint8_t)i;
                    queued[i] = true;
                }
                progress = true;
            }
        }
        if (progress) continue;

        for (int kind = 0; kind < 3 && !progress; kind++) {
            for (int u = 0; u < 9 && !progress; u++) {
                int cells[9]; unit_cells(kind, u, cells);
                for (int d = 1; d <= 9; d++) {
                    uint16_t bit = (uint16_t)(1u << d);
                    int where = -1, cnt = 0;
                    for (int k = 0; k < 9; k++) {
                        if (cand[cells[k]] & bit) { where = cells[k]; cnt++; }
                    }
                    if (cnt == 1) {
                        int td = job->target_sol[where];
                        sim[where] = (uint8_t)td;
                        cand[where] = 0;
                        eliminate_peers(cand, where, td);
                        if (!queued[where] && g->board[where] != job->target_sol[where]) {
                            job->fill_order[n++] = (uint8_t)where;
                            queued[where] = true;
                        }
                        progress = true;
                        break;
                    }
                }
            }
        }
    }

    /* Remaining cells (solved via backtracking) in reading order */
    for (int i = 0; i < SK_CELLS; i++) {
        if (!queued[i] && g->board[i] != job->target_sol[i]) {
            job->fill_order[n++] = (uint8_t)i;
            queued[i] = true;
        }
    }

    job->fill_total = n;
    job->fill_idx = 0;
    /* Pace nicely across ~14-18 visual e-ink frames (smooth & responsive) */
    int batch = (n + 15) / 16;
    if (batch < 2) batch = 2;
    if (batch > 5) batch = 5;
    job->fill_batch = batch;
}

static bool job_pick_mrv(const SK_SolverJob *job, int *out_cell, uint16_t *out_mask) {
    int best = -1;
    uint16_t best_mask = 0;
    int best_cnt = 10;
    for (int i = 0; i < SK_CELLS; i++) {
        if (job->work[i] != 0) continue;
        int r = row_of(i), c = col_of(i), b = box_of(i);
        uint16_t mask = (uint16_t)(ALL_DIGITS & ~(job->rm[r] | job->cm[c] | job->bm[b]));
        int cnt = popcount16(mask);
        if (cnt == 0) {
            *out_cell = -2; /* Dead end */
            *out_mask = 0;
            return false;
        }
        if (cnt < best_cnt) {
            best_cnt = cnt;
            best = i;
            best_mask = mask;
            if (cnt == 1) break;
        }
    }
    if (best < 0) {
        *out_cell = -1; /* Solved! */
        *out_mask = 0;
        return true;
    }
    *out_cell = best;
    *out_mask = best_mask;
    return true;
}

static bool job_switch_to_fallback(SK_SolverJob *job, const SK_Game *g) {
    if (job->used_fallback) return false;
    job->used_fallback = true;
    job->needed_search = false;
    if (sk_has_immediate_conflict(g->given)) return false;
    job_load_board(job, g->given);
    job->phase = SK_SOLVE_LOGIC;
    job->progress_pct = 5;
    snprintf(job->status_text, sizeof(job->status_text),
             "Corrigiendo errores · resolviendo desde pistas...");
    return true;
}

void sk_solve_job_start(SK_SolverJob *job, const SK_Game *g) {
    memset(job, 0, sizeof(*job));
    if (!g || !g->active) {
        job->phase = SK_SOLVE_IDLE;
        return;
    }
    memcpy(job->backup_board, g->board, SK_CELLS);
    memcpy(job->backup_notes, g->notes, sizeof(job->backup_notes));
    job->backup_selected = g->selected;
    job->max_nodes = 2500000ULL;

    if (sk_has_immediate_conflict(g->board)) {
        job->used_fallback = true;
        if (sk_has_immediate_conflict(g->given)) {
            job->phase = SK_SOLVE_FAILED;
            snprintf(job->status_text, sizeof(job->status_text),
                     "El puzzle tiene conflictos en las pistas originales");
            return;
        }
        job_load_board(job, g->given);
        snprintf(job->status_text, sizeof(job->status_text),
                 "Conflictos detectados · resolviendo desde pistas...");
    } else {
        job_load_board(job, g->board);
        snprintf(job->status_text, sizeof(job->status_text),
                 "Analizando tablero con lógica...");
    }
    job->phase = SK_SOLVE_LOGIC;
    job->progress_pct = 2;
}

static bool job_step_logic(SK_SolverJob *job) {
    uint16_t cand[SK_CELLS];
    for (int i = 0; i < SK_CELLS; i++) {
        if (job->work[i] != 0) { cand[i] = 0; continue; }
        int r = row_of(i), c = col_of(i), b = box_of(i);
        cand[i] = (uint16_t)(ALL_DIGITS & ~(job->rm[r] | job->cm[c] | job->bm[b]));
        if (cand[i] == 0) return false; /* Contradiction */
    }

    /* Apply all naked & hidden singles until stuck or solved */
    for (int iter = 0; iter < 81; iter++) {
        bool progress = false;
        for (int i = 0; i < SK_CELLS; i++) {
            if (job->work[i] == 0 && popcount16(cand[i]) == 1) {
                int d = first_bit(cand[i]);
                uint16_t bit = (uint16_t)(1u << d);
                job->work[i] = (uint8_t)d;
                job->rm[row_of(i)] |= bit;
                job->cm[col_of(i)] |= bit;
                job->bm[box_of(i)] |= bit;
                cand[i] = 0;
                eliminate_peers(cand, i, d);
                progress = true;
                break;
            }
        }
        if (progress) continue;

        for (int kind = 0; kind < 3 && !progress; kind++) {
            for (int u = 0; u < 9 && !progress; u++) {
                int cells[9]; unit_cells(kind, u, cells);
                for (int d = 1; d <= 9; d++) {
                    uint16_t bit = (uint16_t)(1u << d);
                    int where = -1, cnt = 0;
                    for (int k = 0; k < 9; k++) {
                        if (cand[cells[k]] & bit) { where = cells[k]; cnt++; }
                    }
                    if (cnt == 1) {
                        job->work[where] = (uint8_t)d;
                        job->rm[row_of(where)] |= bit;
                        job->cm[col_of(where)] |= bit;
                        job->bm[box_of(where)] |= bit;
                        cand[where] = 0;
                        eliminate_peers(cand, where, d);
                        progress = true;
                        break;
                    }
                }
            }
        }
        if (!progress) break;
    }

    for (int i = 0; i < SK_CELLS; i++) {
        if (job->work[i] == 0) {
            int r = row_of(i), c = col_of(i), b = box_of(i);
            if ((ALL_DIGITS & ~(job->rm[r] | job->cm[c] | job->bm[b])) == 0) {
                return false;
            }
        }
    }
    return true;
}

static void job_commit_undo_group(const SK_SolverJob *job, SK_Game *g) {
    uint16_t gid = alloc_group(g);
    for (int i = 0; i < SK_CELLS; i++) {
        if (g->board[i] != job->backup_board[i] || g->notes[i] != job->backup_notes[i]) {
            push_undo(g, i, job->backup_board[i], g->board[i],
                      job->backup_notes[i], g->notes[i], gid);
        }
    }
}

bool sk_solve_job_step(SK_SolverJob *job, SK_Game *g, int node_budget) {
    if (!job || !g) return false;
    if (node_budget < 1) node_budget = 2500;

    if (job->phase == SK_SOLVE_LOGIC) {
        if (!job_step_logic(job)) {
            if (!job_switch_to_fallback(job, g)) {
                job->phase = SK_SOLVE_FAILED;
                snprintf(job->status_text, sizeof(job->status_text),
                         "No existe solución para este tablero");
            }
            return true;
        }

        int cell = -1;
        uint16_t mask = 0;
        if (job_pick_mrv(job, &cell, &mask) && cell == -1) {
            /* Logic alone solved it! */
            memcpy(job->target_sol, job->work, SK_CELLS);
            job->needed_search = false;
            job_prepare_fill_order(job, g);
            job->phase = SK_SOLVE_FILLING;
            job->progress_pct = 0;
            snprintf(job->status_text, sizeof(job->status_text),
                     job->used_fallback ? "Corrigiendo y rellenando (0/%d)..."
                                        : "Rellenando solución (0/%d)...",
                     job->fill_total);
            return true;
        }

        if (cell == -2) {
            if (!job_switch_to_fallback(job, g)) {
                job->phase = SK_SOLVE_FAILED;
                snprintf(job->status_text, sizeof(job->status_text),
                         "No existe solución para este tablero");
            }
            return true;
        }

        /* Seed iterative MRV backtracking stack */
        job->needed_search = true;
        job->depth = 1;
        job->stack[0].cell = (uint8_t)cell;
        job->stack[0].mask = mask;
        job->stack[0].tried = 0;
        job->progress_pct = 8;
        snprintf(job->status_text, sizeof(job->status_text),
                 "Buscando solución · 0 nodos...");
        job->phase = SK_SOLVE_SEARCH;
        return true;
    }

    if (job->phase == SK_SOLVE_SEARCH) {
        int budget = node_budget;
        while (budget-- > 0) {
            if (job->nodes_explored >= job->max_nodes) {
                if (!job_switch_to_fallback(job, g)) {
                    job->phase = SK_SOLVE_FAILED;
                    snprintf(job->status_text, sizeof(job->status_text),
                             "Límite de búsqueda alcanzado");
                }
                return true;
            }
            if (job->depth <= 0) {
                /* Exhausted search space: unsolvable */
                if (!job_switch_to_fallback(job, g)) {
                    job->phase = SK_SOLVE_FAILED;
                    snprintf(job->status_text, sizeof(job->status_text),
                             "No existe solución para este tablero");
                }
                return true;
            }

            SK_SolveFrame *f = &job->stack[job->depth - 1];
            int idx = f->cell;
            int r = row_of(idx), c = col_of(idx), b = box_of(idx);

            /* Undo previous digit tried at this frame */
            if (f->tried != 0) {
                uint16_t clr = (uint16_t)~(1u << f->tried);
                job->work[idx] = 0;
                job->rm[r] &= clr;
                job->cm[c] &= clr;
                job->bm[b] &= clr;
                f->tried = 0;
            }

            if (f->mask == 0) {
                job->depth--;
                continue;
            }

            int d = first_bit(f->mask);
            uint16_t bit = (uint16_t)(1u << d);
            f->mask &= (uint16_t)~bit;
            f->tried = (uint8_t)d;

            job->work[idx] = (uint8_t)d;
            job->rm[r] |= bit;
            job->cm[c] |= bit;
            job->bm[b] |= bit;
            job->nodes_explored++;
            if (job->depth > job->max_depth_seen) job->max_depth_seen = job->depth;

            int next_cell = -1;
            uint16_t next_mask = 0;
            if (!job_pick_mrv(job, &next_cell, &next_mask)) {
                /* Dead end: next loop iteration will undo and try next candidate */
                continue;
            }
            if (next_cell == -1) {
                /* Found complete solution! */
                memcpy(job->target_sol, job->work, SK_CELLS);
                job_prepare_fill_order(job, g);
                job->phase = SK_SOLVE_FILLING;
                job->progress_pct = 50;
                snprintf(job->status_text, sizeof(job->status_text),
                         job->used_fallback ? "Corrigiendo y rellenando (0/%d)..."
                                            : "Solución hallada · rellenando (0/%d)...",
                         job->fill_total);
                return true;
            }

            job->stack[job->depth].cell = (uint8_t)next_cell;
            job->stack[job->depth].mask = next_mask;
            job->stack[job->depth].tried = 0;
            job->depth++;
        }

        /* Update smooth search progress between 8% and 49% */
        int denom = job->initial_empties > 0 ? job->initial_empties : 1;
        int depth_pct = (job->max_depth_seen * 30) / denom;
        int node_pct = (int)(job->nodes_explored / 2500ULL);
        if (node_pct > 11) node_pct = 11;
        int pct = 8 + depth_pct + node_pct;
        if (pct > 49) pct = 49;
        job->progress_pct = pct;
        snprintf(job->status_text, sizeof(job->status_text),
                 "Buscando solución · %llu nodos", (unsigned long long)job->nodes_explored);
        return true;
    }

    if (job->phase == SK_SOLVE_FILLING) {
        if (job->fill_total == 0) {
            job->progress_pct = 100;
            g->auto_solved = true;
            g->notes_mode = false;
            job->phase = SK_SOLVE_DONE;
            snprintf(job->status_text, sizeof(job->status_text), "¡El tablero ya está resuelto!");
            return true;
        }

        int end = job->fill_idx + job->fill_batch;
        if (end > job->fill_total) end = job->fill_total;

        int last_cell = g->selected;
        while (job->fill_idx < end) {
            int idx = job->fill_order[job->fill_idx++];
            int d = job->target_sol[idx];
            g->board[idx] = (uint8_t)d;
            g->notes[idx] = 0;
            last_cell = idx;
            /* Clean peer notes live while filling */
            uint16_t bit = (uint16_t)(1u << d);
            int r = row_of(idx), c = col_of(idx), b = box_of(idx);
            for (int k = 0; k < SK_CELLS; k++) {
                if (row_of(k) == r || col_of(k) == c || box_of(k) == b) {
                    g->notes[k] &= (uint16_t)~bit;
                }
            }
        }
        g->selected = last_cell;
        memcpy(g->solution, job->target_sol, SK_CELLS);

        int pct = job->needed_search
                  ? (50 + (job->fill_idx * 50) / job->fill_total)
                  : ((job->fill_idx * 100) / job->fill_total);
        if (pct > 100) pct = 100;
        job->progress_pct = pct;

        if (job->fill_idx >= job->fill_total) {
            job_commit_undo_group(job, g);
            g->auto_solved = true;
            g->notes_mode = false;
            g->moves_since_clean = 0;
            job->phase = SK_SOLVE_DONE;
            snprintf(job->status_text, sizeof(job->status_text),
                     job->used_fallback
                         ? "¡Solucionado desde pistas originales! (DESH. para revertir)"
                         : "¡Puzzle solucionado! (100%%) · DESH. para revertir");
        } else {
            snprintf(job->status_text, sizeof(job->status_text),
                     job->used_fallback ? "Corrigiendo y rellenando (%d/%d)..."
                                        : "Rellenando solución (%d/%d)...",
                     job->fill_idx, job->fill_total);
        }
        return true;
    }

    return false;
}

void sk_solve_job_cancel(SK_SolverJob *job, SK_Game *g) {
    if (!job || !g) return;
    if (job->phase == SK_SOLVE_LOGIC || job->phase == SK_SOLVE_SEARCH || job->phase == SK_SOLVE_FILLING) {
        memcpy(g->board, job->backup_board, SK_CELLS);
        memcpy(g->notes, job->backup_notes, sizeof(g->notes));
        g->selected = job->backup_selected;
    }
    job->phase = SK_SOLVE_IDLE;
    job->progress_pct = 0;
}
