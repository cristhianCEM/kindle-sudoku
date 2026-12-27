#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "sk_gfx.h"
#include "sk_loader.h"
#include "sk_platform.h"
#include "sk_save.h"
#include "sk_sudoku.h"
#include "sk_ui.h"

extern const unsigned char sk_embedded_font[];
extern const size_t sk_embedded_font_size;

static SK_RefreshMode mode_from_opt(uint8_t m) {
    if (m == 0) return SK_REFRESH_DU;
    if (m == 1) return SK_REFRESH_DU4;
    return SK_REFRESH_GL16;
}

static bool parse_dims(const char *s, int *w, int *h) {
    int pw = 0, ph = 0;
    if (sscanf(s, "%dx%d", &pw, &ph) == 2 && pw >= 320 && ph >= 320) {
        if (pw > ph) { int tmp = pw; pw = ph; ph = tmp; } /* Always portrait */
        *w = pw; *h = ph;
        return true;
    }
    return false;
}

static void present_canvas(SK_Canvas *c, const SK_Game *g, bool force_clear) {
    if (force_clear) {
        sk_canvas_invalidate(c);
        SK_Rect full[1];
        sk_canvas_diff(c, full, 1);
        sk_fb_full_refresh(c->curr, c->w, c->h, c->w, SK_REFRESH_CLEAR);
        return;
    }
    SK_Rect rects[SK_MAX_DIRTY_RECTS];
    int n = sk_canvas_diff(c, rects, SK_MAX_DIRTY_RECTS);
    if (n <= 0) return;
    for (int i = 0; i < n; i++) {
        sk_fb_blit_gray(c->curr, c->w, c->h, c->w, rects[i].x, rects[i].y, rects[i].w, rects[i].h);
    }
    sk_fb_refresh(rects, n, mode_from_opt(g->opts.refresh_mode), false);
}

static void run_headless_scene(SK_Canvas *c, SK_UI *ui, SK_Game *g,
                               const SK_PuzzleList *pl, SK_Rng *rng, const char *scene) {
    if (!scene || !*scene) scene = "game_notes";

    /* Classic puzzle for crisp reproducible visual previews */
    if (pl->count > 0) {
        sk_game_start_puzzle(g, pl->items[0].given, pl->items[0].difficulty,
                             pl->items[0].title, true);
    } else {
        sk_game_start_random(g, SK_DIFF_MEDIUM, rng, 1);
    }
    g->elapsed_sec = 252;

    if (strcmp(scene, "title") == 0) {
        ui->screen = SK_SCREEN_TITLE;
    } else if (strcmp(scene, "puzzles") == 0) {
        ui->screen = SK_SCREEN_PUZZLES;
        if (pl->count > 0) sk_game_mark_solved_hash(g, pl->items[0].hash);
    } else if (strcmp(scene, "options") == 0) {
        ui->screen = SK_SCREEN_OPTIONS;
    } else if (strcmp(scene, "victory") == 0) {
        memcpy(g->board, g->solution, SK_CELLS);
        g->won = true;
        g->hints_used = 1;
        ui->screen = SK_SCREEN_VICTORY;
    } else if (strcmp(scene, "conflict") == 0) {
        ui->screen = SK_SCREEN_GAME;
        g->opts.error_mode = SK_ERR_CONFLICTS;
        sk_game_fill_auto_notes(g);
        sk_game_select(g, 2);
        sk_game_input_digit(g, 5); /* Conflicts with row 0 col 0 (5) */
        sk_ui_set_status(ui, "Conflicto detectado en fila 1 (dígito 5 duplicado)");
    } else if (strcmp(scene, "editor") == 0) {
        ui->screen = SK_SCREEN_EDITOR;
        sk_editor_reset(&ui->ed);
        if (pl->count > 0) memcpy(ui->ed.grid, pl->items[0].given, SK_CELLS);
        ui->ed.selected = 2;
        snprintf(ui->ed.status, sizeof(ui->ed.status),
                 "¡Válido! MEDIO · solución única (30 pistas)");
    } else if (strcmp(scene, "solve_confirm") == 0) {
        ui->screen = SK_SCREEN_GAME;
        sk_game_fill_auto_notes(g);
        ui->confirm_solve = true;
    } else if (strcmp(scene, "solving") == 0) {
        SK_SolverJob job;
        ui->screen = SK_SCREEN_GAME;
        sk_game_fill_auto_notes(g);
        sk_solve_job_start(&job, g);
        for (int s = 0; s < 10 && job.phase != SK_SOLVE_DONE && job.phase != SK_SOLVE_FAILED; s++) {
            sk_solve_job_step(&job, g, 3000);
        }
        ui->solving = true;
        ui->solve_pct = job.progress_pct;
        snprintf(ui->solve_text, sizeof(ui->solve_text), "%s", job.status_text);
        sk_ui_set_status(ui, "Resolviendo sin bloquear · toca CANCELAR para detener");
    } else if (strcmp(scene, "du_mode") == 0) {
        ui->screen = SK_SCREEN_GAME;
        g->opts.refresh_mode = 0; /* DU 1-bit preview */
        sk_game_fill_auto_notes(g);
        sk_game_select(g, 2);
        sk_game_input_digit(g, g->solution[2]);
        sk_game_select(g, 1);
        g->notes_mode = true;
    } else {
        /* Default: showcase gorgeous game screen with corner guide notes + matching highlights */
        ui->screen = SK_SCREEN_GAME;
        sk_game_fill_auto_notes(g);
        /* Place a couple of player digits to showcase Bold given vs Regular player weight */
        int p1 = 2;
        sk_game_select(g, p1);
        sk_game_input_digit(g, g->solution[p1]);
        int p2 = 10;
        sk_game_select(g, p2);
        sk_game_input_digit(g, g->solution[p2]);
        /* Select a cell holding the value '2' or '6' so matching notes pop! */
        int target = 10;
        for (int i = 0; i < SK_CELLS; i++) {
            if (g->board[i] == 2) { target = i; break; }
        }
        sk_game_select(g, target);
        g->notes_mode = true;
    }

    sk_ui_render(c, ui, g, pl);
    sk_platform_dump_frame("preview", c->curr, c->w, c->h, c->w);
}

int main(int argc, char **argv) {
    SK_PlatformConfig pcfg;
    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.headless_w = 1072;
    pcfg.headless_h = 1448;
    const char *puzzles_dir = NULL;
    uint64_t seed = 0;
    bool headless_mode = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--headless") == 0 && i + 1 < argc) {
            headless_mode = true;
            parse_dims(argv[++i], &pcfg.headless_w, &pcfg.headless_h);
        } else if (strcmp(argv[i], "--script") == 0 && i + 1 < argc) {
            pcfg.script_name = argv[++i];
        } else if (strcmp(argv[i], "--dump-dir") == 0 && i + 1 < argc) {
            pcfg.dump_dir = argv[++i];
        } else if (strcmp(argv[i], "--puzzles-dir") == 0 && i + 1 < argc) {
            puzzles_dir = argv[++i];
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--rotate") == 0) {
            pcfg.flip_180 = true;
        } else if (strcmp(argv[i], "--no-grab") == 0) {
            pcfg.no_grab = true;
        } else if (strcmp(argv[i], "--probe") == 0) {
            pcfg.probe_only = true;
        }
    }

    if (seed == 0) {
        seed = (uint64_t)time(NULL) ^ (sk_now_us() * 0x9E3779B9ULL);
    }
    SK_Rng rng;
    sk_rng_seed(&rng, seed);

    SK_DisplayInfo dinfo;
    if (!sk_platform_init(&pcfg, &dinfo)) {
        fprintf(stderr, "[SK] Platform init failed\n");
        return 1;
    }
    if (pcfg.probe_only) {
        sk_platform_shutdown();
        return 0;
    }

    if (!sk_font_init(sk_embedded_font, (int)sk_embedded_font_size)) {
        fprintf(stderr, "[SK] Failed to initialize embedded TrueType font\n");
        sk_platform_shutdown();
        return 1;
    }

    SK_Canvas canvas;
    if (!sk_canvas_init(&canvas, dinfo.screen_w, dinfo.screen_h)) {
        fprintf(stderr, "[SK] Failed to allocate %dx%d canvas\n", dinfo.screen_w, dinfo.screen_h);
        sk_font_shutdown();
        sk_platform_shutdown();
        return 1;
    }

    SK_PuzzleList puzzles;
    sk_loader_scan_default(puzzles_dir, &puzzles);

    SK_Game game;
    sk_game_defaults(&game);

    char save_path[256];
    sk_storage_file(".kindle_sudoku_save", save_path, sizeof(save_path));

    SK_UI ui;
    sk_ui_init(&ui, dinfo.screen_w, dinfo.screen_h);

    if (headless_mode || !sk_platform_is_kindle()) {
        run_headless_scene(&canvas, &ui, &game, &puzzles, &rng, pcfg.script_name);
        sk_canvas_free(&canvas);
        sk_font_shutdown();
        sk_platform_shutdown();
        return 0;
    }

    /* Native Kindle runtime */
    if (sk_load_game(&game, save_path)) {
        if (game.opts.flip_180 != (uint8_t)dinfo.flip_180) {
            sk_platform_toggle_flip_180(&dinfo);
        }
    }

    uint32_t puzzle_counter = (uint32_t)(sk_rng_next(&rng) % 900u) + 100u;
    ui.screen = SK_SCREEN_TITLE;
    sk_ui_render(&canvas, &ui, &game, &puzzles);
    present_canvas(&canvas, &game, true);

    SK_SolverJob solver;
    memset(&solver, 0, sizeof(solver));
    uint64_t last_sec_us = sk_now_us();
    uint64_t last_solve_ui_us = 0;
    bool running = true;

    while (running) {
        int wait_ms = 250;
        if (ui.solving) {
            wait_ms = (solver.phase == SK_SOLVE_FILLING) ? 140 : 0;
        }
        sk_input_wait(wait_ms);
        SK_InputState in;
        sk_input_poll(&in);

        SK_Action act = sk_ui_handle_input(&ui, &game, &puzzles, &in);
        uint64_t now = sk_now_us();

        bool timer_ticked = false;
        if (ui.screen == SK_SCREEN_GAME && game.active && !game.won && !game.auto_solved) {
            if (now - last_sec_us >= 1000000ULL) {
                int delta = (int)((now - last_sec_us) / 1000000ULL);
                if (delta > 10) delta = 1;
                game.elapsed_sec += delta;
                last_sec_us = now;
                if (game.opts.show_timer && !ui.solving) timer_ticked = true;
            }
        } else {
            last_sec_us = now;
        }

        switch (act) {
            case SK_ACT_QUIT:
                if (ui.solving) sk_solve_job_cancel(&solver, &game);
                sk_save_game(&game, save_path);
                running = false;
                break;

            case SK_ACT_START_SOLVE:
                sk_solve_job_start(&solver, &game);
                if (solver.phase == SK_SOLVE_FAILED) {
                    ui.solving = false;
                    sk_ui_set_status(&ui, solver.status_text);
                    sk_ui_render(&canvas, &ui, &game, &puzzles);
                    present_canvas(&canvas, &game, true);
                } else {
                    ui.solving = true;
                    ui.solve_pct = solver.progress_pct;
                    snprintf(ui.solve_text, sizeof(ui.solve_text), "%s", solver.status_text);
                    sk_ui_set_status(&ui, "Solucionando... toca CANCELAR para detener");
                    last_solve_ui_us = 0;
                    sk_ui_render(&canvas, &ui, &game, &puzzles);
                    present_canvas(&canvas, &game, true);
                }
                break;

            case SK_ACT_CANCEL_SOLVE:
                sk_solve_job_cancel(&solver, &game);
                ui.solving = false;
                sk_ui_set_status(&ui, "Solución cancelada · tablero restaurado");
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_SAVE:
                sk_save_game(&game, save_path);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_FLIP_180:
                sk_platform_toggle_flip_180(&dinfo);
                sk_save_game(&game, save_path);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_RELOAD_CUSTOM:
                sk_loader_scan_default(puzzles_dir, &puzzles);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_SAVE_EDITOR: {
                char save_dir[256], err[96] = "", stitle[48] = "", spath[128] = "";
                SK_Difficulty sdiff = SK_DIFF_MEDIUM;
                bool suniq = true;
                sk_loader_default_save_dir(puzzles_dir, save_dir, sizeof(save_dir));
                int rc = sk_loader_save_custom(save_dir, ui.ed.grid, &puzzles,
                                               &sdiff, &suniq,
                                               stitle, sizeof(stitle),
                                               spath, sizeof(spath),
                                               err, sizeof(err));
                if (rc == 1) {
                    sk_loader_scan_default(puzzles_dir, &puzzles);
                    ui.ed.saved_modal = true;
                    ui.ed.last_diff = sdiff;
                    ui.ed.last_unique = suniq;
                    snprintf(ui.ed.last_title, sizeof(ui.ed.last_title), "%s", stitle);
                    snprintf(ui.ed.last_path, sizeof(ui.ed.last_path), "%s", spath);
                    snprintf(ui.ed.status, sizeof(ui.ed.status), "Guardado: %s", stitle);
                } else {
                    snprintf(ui.ed.status, sizeof(ui.ed.status), "%s",
                             err[0] ? err : "No se pudo guardar el puzzle");
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, rc == 1);
                break;
            }

            case SK_ACT_PLAY_SAVED:
                if (sk_game_start_puzzle(&game, ui.ed.grid, ui.ed.last_diff,
                                         ui.ed.last_title, true)) {
                    ui.screen = SK_SCREEN_GAME;
                    sk_ui_set_status(&ui, "Jugando tu puzzle personalizado");
                    sk_save_game(&game, save_path);
                    last_sec_us = sk_now_us();
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_OPEN_CUSTOM:
                if (ui.pending_custom_idx >= 0 && ui.pending_custom_idx < puzzles.count) {
                    const SK_CustomPuzzle *cp = &puzzles.items[ui.pending_custom_idx];
                    if (sk_game_start_puzzle(&game, cp->given, cp->difficulty, cp->title, true)) {
                        ui.screen = SK_SCREEN_GAME;
                        sk_ui_set_status(&ui, "Puzzle cargado");
                        sk_save_game(&game, save_path);
                        last_sec_us = sk_now_us();
                    }
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_NEW_RANDOM:
                ui.busy_generating = true;
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, false);
                ui.busy_generating = false;

                if (sk_game_start_random(&game, ui.pending_diff, &rng, puzzle_counter++)) {
                    ui.screen = SK_SCREEN_GAME;
                    sk_ui_set_status(&ui, "Nuevo puzzle listo");
                    sk_save_game(&game, save_path);
                    last_sec_us = sk_now_us();
                } else {
                    sk_ui_set_status(&ui, "Error al generar puzzle");
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_FORCE_CLEAR:
                game.moves_since_clean = 0;
                sk_save_game(&game, save_path);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_REDRAW: {
                bool auto_clean = (game.opts.refresh_mode != 2 && game.moves_since_clean >= 40) ||
                                  (game.opts.refresh_mode == 2 && game.moves_since_clean >= 60);
                if (auto_clean) game.moves_since_clean = 0;
                if (game.moves_since_clean > 0 && (game.moves_since_clean % 15) == 0) {
                    sk_save_game(&game, save_path);
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, auto_clean);
                break;
            }

            case SK_ACT_NONE:
            default:
                if (ui.solving && act != SK_ACT_CANCEL_SOLVE && running) {
                    sk_solve_job_step(&solver, &game, 3500);
                    ui.solve_pct = solver.progress_pct;
                    snprintf(ui.solve_text, sizeof(ui.solve_text), "%s", solver.status_text);

                    if (solver.phase == SK_SOLVE_DONE || solver.phase == SK_SOLVE_FAILED) {
                        ui.solving = false;
                        sk_ui_set_status(&ui, solver.status_text);
                        sk_save_game(&game, save_path);
                        sk_ui_render(&canvas, &ui, &game, &puzzles);
                        present_canvas(&canvas, &game, true);
                    } else if (solver.phase == SK_SOLVE_FILLING ||
                               (now - last_solve_ui_us) >= 180000ULL) {
                        /* Refresh only changed cells + progress bar without full-screen flash */
                        last_solve_ui_us = now;
                        sk_ui_render(&canvas, &ui, &game, &puzzles);
                        SK_Rect rects[SK_MAX_DIRTY_RECTS];
                        int n = sk_canvas_diff(&canvas, rects, SK_MAX_DIRTY_RECTS);
                        if (n > 0) {
                            for (int i = 0; i < n; i++) {
                                sk_fb_blit_gray(canvas.curr, canvas.w, canvas.h, canvas.w,
                                                rects[i].x, rects[i].y, rects[i].w, rects[i].h);
                            }
                            SK_RefreshMode m = (game.opts.refresh_mode == 0) ? SK_REFRESH_DU : SK_REFRESH_DU4;
                            sk_fb_refresh(rects, n, m, false);
                        }
                    }
                } else if (timer_ticked) {
                    /* Dirty-only refresh updates solely the tiny timer pill in the header */
                    sk_ui_render(&canvas, &ui, &game, &puzzles);
                    SK_Rect rects[SK_MAX_DIRTY_RECTS];
                    int n = sk_canvas_diff(&canvas, rects, SK_MAX_DIRTY_RECTS);
                    if (n > 0) {
                        for (int i = 0; i < n; i++) {
                            sk_fb_blit_gray(canvas.curr, canvas.w, canvas.h, canvas.w,
                                            rects[i].x, rects[i].y, rects[i].w, rects[i].h);
                        }
                        sk_fb_refresh(rects, n, SK_REFRESH_DU, false);
                    }
                }
                break;
        }
    }

    sk_canvas_free(&canvas);
    sk_font_shutdown();
    sk_platform_shutdown();
    return 0;
}
