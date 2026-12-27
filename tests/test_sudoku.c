#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sk_loader.h"
#include "sk_sudoku.h"

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

static void test_solver_and_uniqueness(void) {
    const char *s =
        "530070000600195000098000060"
        "800060003400803001700020006"
        "060000280000419005000080079";
    uint8_t g[SK_CELLS], sol[SK_CELLS];
    for (int i = 0; i < SK_CELLS; i++) g[i] = (uint8_t)(s[i] - '0');

    int cnt = sk_solve_count(g, 2, sol, NULL);
    CHECK(cnt == 1);
    CHECK(!sk_has_immediate_conflict(sol));
    CHECK(sk_count_filled(sol) == 81);

    uint8_t bad[SK_CELLS];
    memcpy(bad, g, SK_CELLS);
    bad[2] = 5;
    CHECK(sk_has_immediate_conflict(bad));
    CHECK(sk_solve_count(bad, 2, NULL, NULL) == 0);

    printf("[PASS] test_solver_and_uniqueness\n");
}

static void test_generator_all_difficulties(void) {
    SK_Rng rng;
    sk_rng_seed(&rng, 0xC0FFEE123456789BULL);

    for (int d = 0; d < 4; d++) {
        SK_Difficulty diff = (SK_Difficulty)d;
        for (int trial = 0; trial < 3; trial++) {
            uint8_t given[SK_CELLS], sol[SK_CELLS], check_sol[SK_CELLS];
            SK_Grade gr;
            bool ok = sk_generate_puzzle(diff, &rng, given, sol, &gr);
            CHECK(ok);
            CHECK(!sk_has_immediate_conflict(given));
            int nsol = sk_solve_count(given, 2, check_sol, NULL);
            CHECK(nsol == 1);
            CHECK(memcmp(sol, check_sol, SK_CELLS) == 0);
            printf("  gen %-7s #%d: clues=%2d graded=%-7s logic=%d tech=%d score=%d\n",
                   sk_diff_label(diff), trial + 1, gr.clues, sk_diff_label(gr.difficulty),
                   gr.solved_by_logic ? 1 : 0, gr.max_technique, gr.score);
        }
    }
    printf("[PASS] test_generator_all_difficulties\n");
}

static void test_notes_undo_hint_and_victory(void) {
    const char *s =
        "530070000600195000098000060"
        "800060003400803001700020006"
        "060000280000419005000080079";
    uint8_t given[SK_CELLS];
    for (int i = 0; i < SK_CELLS; i++) given[i] = (uint8_t)(s[i] - '0');

    SK_Game g;
    sk_game_defaults(&g);
    CHECK(sk_game_start_puzzle(&g, given, SK_DIFF_EASY, "Test", false));

    CHECK(sk_game_fill_auto_notes(&g));
    uint16_t c2 = sk_cell_candidates(g.board, 2);
    CHECK(c2 == g.notes[2]);
    CHECK((c2 & (1u << g.solution[2])) != 0);

    int target_d = g.solution[2];
    sk_game_select(&g, 2);
    g.notes_mode = true;
    CHECK(sk_game_input_digit(&g, target_d));
    CHECK((g.notes[2] & (1u << target_d)) == 0);
    CHECK(sk_game_undo(&g));
    CHECK((g.notes[2] & (1u << target_d)) != 0);

    g.notes_mode = false;
    int peer = -1;
    for (int i = 0; i < SK_CELLS; i++) {
        if (i != 2 && (i / 9 == 0 || i % 9 == 2 || (i / 27 == 0 && (i % 9) / 3 == 0))) {
            if (g.notes[i] & (1u << target_d)) { peer = i; break; }
        }
    }
    CHECK(peer >= 0);
    uint16_t peer_notes_before = g.notes[peer];
    CHECK((peer_notes_before & (1u << target_d)) != 0);
    CHECK(sk_game_input_digit(&g, target_d));
    CHECK(g.board[2] == target_d);
    CHECK((g.notes[peer] & (1u << target_d)) == 0);
    CHECK(sk_game_undo(&g));
    CHECK(g.board[2] == 0);
    CHECK(g.notes[peer] == peer_notes_before);

    int guard = 0;
    while (!g.won && guard++ < 81) {
        CHECK(sk_game_hint(&g, NULL, NULL));
    }
    CHECK(g.won);
    CHECK(sk_game_is_solved_hash(&g, g.puzzle_hash));

    printf("[PASS] test_notes_undo_hint_and_victory\n");
}

static void test_custom_loader_formats(void) {
    const char *sample =
        "# Título 1\n"
        "530070000600195000098000060800060003400803001700020006060000280000419005000080079 | Clásico\n"
        "\n"
        "#D Formato SDK\n"
        "#A Autor\n"
        "003020600\n"
        "900305001\n"
        "001806400\n"
        "008102900\n"
        "700000008\n"
        "006708200\n"
        "002609500\n"
        "800203009\n"
        "005010300\n"
        "\n"
        "# Inválido (conflicto)\n"
        "550070000600195000098000060800060003400803001700020006060000280000419005000080079\n"
        "\n"
        "# Grid ASCII con bordes\n"
        "1 . . | . . 7 | . 9 .\n"
        ". 3 . | . 2 . | . . 8\n"
        ". . 9 | 6 . . | 5 . .\n"
        "------+-------+------\n"
        ". . 5 | 3 . . | 9 . .\n"
        ". 1 . | . 8 . | . . 2\n"
        "6 . . | . . 4 | . . .\n"
        "------+-------+------\n"
        "3 . . | . . . | . 1 .\n"
        ". 4 . | . . . | . . 7\n"
        ". . 7 | . . . | 3 . .\n";

    SK_PuzzleList list;
    memset(&list, 0, sizeof(list));
    int added = sk_loader_parse_text(sample, "test.txt", &list);
    CHECK(added == 3);
    CHECK(list.count == 3);
    CHECK(list.rejected == 1);
    CHECK(strcmp(list.items[0].title, "Clásico") == 0);
    CHECK(strcmp(list.items[1].title, "Formato SDK") == 0);
    CHECK(list.items[0].unique_solution);
    CHECK(list.items[1].unique_solution);

    printf("[PASS] test_custom_loader_formats (loaded=%d rejected=%d)\n", list.count, list.rejected);
}

static void test_incremental_solver_job(void) {
    /* 1. Classic puzzle: solve step-by-step, check monotonic progress & single undo group */
    const char *classic =
        "530070000600195000098000060"
        "800060003400803001700020006"
        "060000280000419005000080079";
    uint8_t given[SK_CELLS], orig_board[SK_CELLS];
    for (int i = 0; i < SK_CELLS; i++) given[i] = (uint8_t)(classic[i] - '0');

    SK_Game g;
    sk_game_defaults(&g);
    CHECK(sk_game_start_puzzle(&g, given, SK_DIFF_MEDIUM, "Classic", false));
    CHECK(sk_game_fill_auto_notes(&g));
    memcpy(orig_board, g.board, SK_CELLS);
    uint16_t orig_notes[SK_CELLS];
    memcpy(orig_notes, g.notes, sizeof(orig_notes));

    SK_SolverJob job;
    sk_solve_job_start(&job, &g);
    int steps = 0, last_pct = -1;
    while (job.phase != SK_SOLVE_DONE && job.phase != SK_SOLVE_FAILED && steps++ < 500) {
        sk_solve_job_step(&job, &g, 200);
        CHECK(job.progress_pct >= last_pct);
        last_pct = job.progress_pct;
    }
    CHECK(job.phase == SK_SOLVE_DONE);
    CHECK(job.progress_pct == 100);
    CHECK(!job.used_fallback);
    CHECK(g.auto_solved);
    CHECK(sk_count_filled(g.board) == 81);
    CHECK(!sk_has_immediate_conflict(g.board));

    /* One undo must restore entire board AND notes */
    CHECK(sk_game_undo(&g));
    CHECK(!g.auto_solved);
    CHECK(memcmp(g.board, orig_board, SK_CELLS) == 0);
    CHECK(memcmp(g.notes, orig_notes, sizeof(orig_notes)) == 0);

    /* 2. Mid-solve cancel restores exact board & notes */
    sk_solve_job_start(&job, &g);
    sk_solve_job_step(&job, &g, 200);
    sk_solve_job_step(&job, &g, 200);
    sk_solve_job_cancel(&job, &g);
    CHECK(job.phase == SK_SOLVE_IDLE);
    CHECK(memcmp(g.board, orig_board, SK_CELLS) == 0);
    CHECK(memcmp(g.notes, orig_notes, sizeof(orig_notes)) == 0);

    /* 3. Player wrong digit (no immediate duplicate) -> fallback from original clues */
    int wrong_cell = 2;
    int wrong_d = (g.solution[wrong_cell] == 1) ? 2 : 1;
    /* Pick a digit that isn't an immediate conflict in row/col/box */
    uint16_t legal = sk_cell_candidates(g.board, wrong_cell);
    for (int d = 1; d <= 9; d++) {
        if ((legal & (1u << d)) && d != g.solution[wrong_cell]) { wrong_d = d; break; }
    }
    sk_game_select(&g, wrong_cell);
    CHECK(sk_game_input_digit(&g, wrong_d));
    CHECK(!sk_has_immediate_conflict(g.board));
    sk_solve_job_start(&job, &g);
    steps = 0;
    while (job.phase != SK_SOLVE_DONE && job.phase != SK_SOLVE_FAILED && steps++ < 500) {
        sk_solve_job_step(&job, &g, 200);
    }
    CHECK(job.phase == SK_SOLVE_DONE);
    CHECK(job.used_fallback);
    CHECK(sk_count_filled(g.board) == 81);
    CHECK(!sk_has_immediate_conflict(g.board));

    /* 4. Brutal Escargot puzzle solved incrementally with tight node budget */
    const char *escargot =
        "100007090030020008009600500"
        "005300900010080002600004000"
        "300000010040000007007000300";
    for (int i = 0; i < SK_CELLS; i++) given[i] = (uint8_t)(escargot[i] - '0');
    CHECK(sk_game_start_puzzle(&g, given, SK_DIFF_EXPERT, "Escargot", true));
    sk_solve_job_start(&job, &g);
    steps = 0;
    while (job.phase != SK_SOLVE_DONE && job.phase != SK_SOLVE_FAILED && steps++ < 2000) {
        sk_solve_job_step(&job, &g, 100);
    }
    CHECK(job.phase == SK_SOLVE_DONE);
    CHECK(job.needed_search);
    CHECK(job.progress_pct == 100);
    CHECK(sk_count_filled(g.board) == 81);
    CHECK(!sk_has_immediate_conflict(g.board));

    printf("[PASS] test_incremental_solver_job (escargot_steps=%d nodes=%llu)\n",
           steps, (unsigned long long)job.nodes_explored);
}

static void test_save_custom_roundtrip(void) {
    const char *dir = "build/test_sudokus_tmp";
    const char *file = "build/test_sudokus_tmp/mis_sudokus.txt";
    remove(file);

    const char *s =
        "530070000600195000098000060"
        "800060003400803001700020006"
        "060000280000419005000080079";
    uint8_t given[SK_CELLS];
    for (int i = 0; i < SK_CELLS; i++) given[i] = (uint8_t)(s[i] - '0');

    SK_PuzzleList list;
    memset(&list, 0, sizeof(list));
    SK_Difficulty diff = SK_DIFF_EASY;
    bool uniq = false;
    char title[48] = "", path[128] = "", err[96] = "";

    int rc = sk_loader_save_custom(dir, given, &list, &diff, &uniq,
                                   title, sizeof(title), path, sizeof(path), err, sizeof(err));
    CHECK(rc == 1);
    CHECK(uniq);
    CHECK(strcmp(title, "Mi Sudoku #1") == 0);

    CHECK(sk_loader_scan_dir(dir, &list) == 1);
    CHECK(list.count == 1);
    CHECK(strcmp(list.items[0].title, "Mi Sudoku #1") == 0);
    CHECK(memcmp(list.items[0].given, given, SK_CELLS) == 0);

    /* Duplicate must be rejected cleanly */
    int rc_dup = sk_loader_save_custom(dir, given, &list, &diff, &uniq,
                                       title, sizeof(title), path, sizeof(path), err, sizeof(err));
    CHECK(rc_dup == 0);
    remove(file);
    printf("[PASS] test_save_custom_roundtrip\n");
}

int main(void) {
    test_solver_and_uniqueness();
    test_generator_all_difficulties();
    test_notes_undo_hint_and_victory();
    test_custom_loader_formats();
    test_incremental_solver_job();
    test_save_custom_roundtrip();
    printf("ALL TESTS PASSED\n");
    return 0;
}
