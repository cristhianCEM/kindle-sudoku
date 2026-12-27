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

int main(void) {
    test_solver_and_uniqueness();
    test_generator_all_difficulties();
    test_notes_undo_hint_and_victory();
    test_custom_loader_formats();
    printf("ALL TESTS PASSED\n");
    return 0;
}
