#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "sk_fs.h"
#include "sk_gfx.h"
#include "sk_loader.h"
#include "sk_platform.h"
#include "sk_quick.h"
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

static void browser_refresh_dir(SK_Browser *br) {
    sk_fs_list_dir(br->cur_dir, &br->entries);
    int pages = (br->entries.count + 5) / 6;
    if (pages < 1) pages = 1;
    if (br->page >= pages) br->page = pages - 1;
    if (br->page < 0) br->page = 0;
}

static void browser_load_open_file(SK_Browser *br, SK_PuzzleList *pl) {
    memset(pl, 0, sizeof(*pl));
    sk_loader_load_file(br->cur_file, br->cur_file_name, pl);
    int pages = (pl->count + 5) / 6;
    if (pages < 1) pages = 1;
    if (br->page >= pages) br->page = pages - 1;
    if (br->page < 0) br->page = 0;
}

static void run_headless_scene(SK_Canvas *c, SK_UI *ui, SK_Game *g,
                               SK_PuzzleList *pl, SK_Rng *rng, const char *scene) {
    if (!scene || !*scene) scene = "game_notes";

    /* Load one file lazily for previews that need a classic puzzle */
    SK_Browser *br = &ui->br;
    browser_refresh_dir(br);
    if (br->entries.count > 0) {
        for (int i = 0; i < br->entries.count; i++) {
            if (!br->entries.items[i].is_dir) {
                sk_fs_join(br->cur_dir, br->entries.items[i].name, br->cur_file, sizeof(br->cur_file));
                snprintf(br->cur_file_name, sizeof(br->cur_file_name), "%s", br->entries.items[i].name);
                sk_loader_load_file(br->cur_file, br->cur_file_name, pl);
                break;
            }
        }
    }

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
        br->in_file = true;
        if (pl->count > 0) sk_game_mark_solved_hash(g, pl->items[0].hash);
    } else if (strcmp(scene, "browser_files") == 0) {
        ui->screen = SK_SCREEN_PUZZLES;
        br->in_file = false;
        /* Show realistic folder + file mix in preview */
        br->entries.count = 3;
        snprintf(br->entries.items[0].name, SK_FS_NAME_MAX, "Faciles");
        br->entries.items[0].is_dir = true;
        snprintf(br->entries.items[1].name, SK_FS_NAME_MAX, "Retos_Diarios");
        br->entries.items[1].is_dir = true;
        snprintf(br->entries.items[2].name, SK_FS_NAME_MAX, "ejemplo.txt");
        br->entries.items[2].is_dir = false;
        br->entries.items[2].size_bytes = 1036;
    } else if (strcmp(scene, "action_menu") == 0) {
        ui->screen = SK_SCREEN_PUZZLES;
        br->in_file = false;
        br->entries.count = 2;
        snprintf(br->entries.items[0].name, SK_FS_NAME_MAX, "Retos_Diarios");
        br->entries.items[0].is_dir = true;
        snprintf(br->entries.items[1].name, SK_FS_NAME_MAX, "ejemplo.txt");
        br->entries.items[1].is_dir = false;
        br->entries.items[1].size_bytes = 1036;
        br->sel_entry_idx = 0;
        br->modal = SK_MOD_ENTRY_MENU;
    } else if (strcmp(scene, "keyboard") == 0) {
        ui->screen = SK_SCREEN_PUZZLES;
        br->in_file = false;
        sk_kb_open(br, SK_KB_NEW_DIR, "Nombre de nueva carpeta", "Mis_Retos");
    } else if (strcmp(scene, "options") == 0) {
        ui->screen = SK_SCREEN_OPTIONS;
    } else if (strcmp(scene, "restart_confirm") == 0) {
        ui->screen = SK_SCREEN_GAME;
        sk_game_fill_auto_notes(g);
        sk_game_select(g, 2);
        sk_game_input_digit(g, g->solution[2]);
        sk_game_select(g, 10);
        sk_game_input_digit(g, g->solution[10]);
        ui->confirm_restart = true;
    } else if (strcmp(scene, "game_menu") == 0) {
        ui->screen = SK_SCREEN_GAME;
        sk_game_fill_auto_notes(g);
        sk_game_select(g, 2);
        sk_game_input_digit(g, g->solution[2]);
        ui->game_menu = true;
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
        sk_game_input_digit(g, 5);
        sk_ui_set_status(ui, "Conflicto detectado en fila 1 (dígito 5 duplicado)");
    } else if (strcmp(scene, "editor") == 0) {
        ui->screen = SK_SCREEN_EDITOR;
        sk_editor_reset(&ui->ed);
        if (pl->count > 0) memcpy(ui->ed.grid, pl->items[0].given, SK_CELLS);
        ui->ed.selected = 2;
        snprintf(ui->ed.edit_title, sizeof(ui->ed.edit_title), "Reto Café");
        snprintf(ui->ed.status, sizeof(ui->ed.status),
                 "¡Válido! DIFÍCIL · solución única (30 pistas)");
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
        g->opts.refresh_mode = 0;
        sk_game_fill_auto_notes(g);
        sk_game_select(g, 2);
        sk_game_input_digit(g, g->solution[2]);
        sk_game_select(g, 1);
        g->notes_mode = true;
    } else if (strcmp(scene, "dark_mode") == 0) {
        sk_fb_set_contrast(1);
        ui->screen = SK_SCREEN_GAME;
        sk_game_fill_auto_notes(g);
        sk_game_select(g, 2);
        sk_game_input_digit(g, g->solution[2]);
        sk_game_select(g, 10);
        g->notes_mode = true;
    } else if (strcmp(scene, "quick_settings") == 0) {
        SK_QuickUI q;
        sk_quick_init(&q, 1);
        sk_quick_open(&q);
        ui->screen = SK_SCREEN_GAME;
        sk_game_fill_auto_notes(g);
        sk_ui_render(c, ui, g, pl);
        sk_quick_draw_handle(c, c->w, c->h);
        sk_quick_render(c, &q, c->w, c->h);
        sk_platform_dump_frame("preview", c->curr, c->w, c->h, c->w);
        return;
    } else {
        ui->screen = SK_SCREEN_GAME;
        sk_game_fill_auto_notes(g);
        int p1 = 2;
        sk_game_select(g, p1);
        sk_game_input_digit(g, g->solution[p1]);
        int p2 = 10;
        sk_game_select(g, p2);
        sk_game_input_digit(g, g->solution[p2]);
        int target = 10;
        for (int i = 0; i < SK_CELLS; i++) {
            if (g->board[i] == 2) { target = i; break; }
        }
        sk_game_select(g, target);
        g->notes_mode = true;
    }

    sk_ui_render(c, ui, g, pl);
    sk_quick_draw_handle(c, c->w, c->h);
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

    /* Lazy startup: do NOT recursively parse/solve all puzzle files! */
    SK_PuzzleList puzzles;
    memset(&puzzles, 0, sizeof(puzzles));

    SK_Game game;
    sk_game_defaults(&game);

    char save_path[256];
    sk_storage_file(".kindle_sudoku_save", save_path, sizeof(save_path));

    SK_UI ui;
    sk_ui_init(&ui, dinfo.screen_w, dinfo.screen_h);
    sk_fs_root_dir(puzzles_dir, ui.br.root_dir, sizeof(ui.br.root_dir));
    snprintf(ui.br.cur_dir, sizeof(ui.br.cur_dir), "%s", ui.br.root_dir);

    if (headless_mode || !sk_platform_is_kindle()) {
        run_headless_scene(&canvas, &ui, &game, &puzzles, &rng, pcfg.script_name);
        sk_canvas_free(&canvas);
        sk_font_shutdown();
        sk_platform_shutdown();
        return 0;
    }

    if (sk_load_game(&game, save_path)) {
        if (game.opts.flip_180 != (uint8_t)dinfo.flip_180) {
            sk_platform_toggle_flip_180(&dinfo);
        }
    }

    SK_QuickUI quick;
    sk_quick_init(&quick, game.opts.contrast_mode);

    SK_SolverJob solver;
    memset(&solver, 0, sizeof(solver));
    uint32_t puzzle_counter = (uint32_t)(sk_rng_next(&rng) % 900u) + 100u;
    ui.screen = SK_SCREEN_TITLE;
    sk_ui_render(&canvas, &ui, &game, &puzzles);
    sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
    present_canvas(&canvas, &game, true);

    uint64_t last_sec_us = sk_now_us();
    uint64_t last_solve_ui_us = 0;
    bool running = true;

    while (running) {
        int wait_ms = 250;
        if (ui.solving && !quick.open) {
            wait_ms = (solver.phase == SK_SOLVE_FILLING) ? 140 : 0;
        }
        sk_input_wait(wait_ms);
        SK_InputState in;
        sk_input_poll(&in);

        if (quick.open) {
            if (in.quit_requested || (in.keys_pressed & SK_KEY_QUIT)) {
                if (ui.solving) sk_solve_job_cancel(&solver, &game);
                sk_save_game(&game, save_path);
                break;
            }
            SK_QuickAction qa = sk_quick_handle_input(&quick, &in, canvas.w, canvas.h);
            if (qa == SK_QA_CONTRAST) {
                game.opts.contrast_mode = quick.contrast_mode;
                sk_save_game(&game, save_path);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                sk_quick_render(&canvas, &quick, canvas.w, canvas.h);
                present_canvas(&canvas, &game, true);
            } else if (qa == SK_QA_HW_CHANGED) {
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                sk_quick_render(&canvas, &quick, canvas.w, canvas.h);
                present_canvas(&canvas, &game, false);
            } else if (qa == SK_QA_CLOSE || qa == SK_QA_FORCE_CLEAR) {
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_canvas(&canvas, &game, true);
            }
            last_sec_us = sk_now_us();
            continue;
        }

        if (sk_quick_detect_swipe(&in, canvas.w, canvas.h)) {
            sk_quick_open(&quick);
            sk_ui_render(&canvas, &ui, &game, &puzzles);
            sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
            sk_quick_render(&canvas, &quick, canvas.w, canvas.h);
            present_canvas(&canvas, &game, false);
            last_sec_us = sk_now_us();
            continue;
        }

        SK_Action act = sk_ui_handle_input(&ui, &game, &puzzles, &in);
        uint64_t now = sk_now_us();

        bool timer_ticked = false;
        if (ui.screen == SK_SCREEN_GAME && game.active && !game.won && !game.auto_solved &&
            !ui.game_menu && !ui.confirm_restart && !ui.confirm_solve) {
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

        SK_Browser *br = &ui.br;
        switch (act) {
            case SK_ACT_OPEN_QUICK:
                sk_quick_open(&quick);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                sk_quick_render(&canvas, &quick, canvas.w, canvas.h);
                present_canvas(&canvas, &game, false);
                break;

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

            case SK_ACT_OPEN_BROWSER:
                br->in_file = false;
                br->page = 0;
                br->toast[0] = '\0';
                browser_refresh_dir(br);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_RELOAD_CUSTOM:
                if (br->in_file) browser_load_open_file(br, &puzzles);
                else browser_refresh_dir(br);
                snprintf(br->toast, sizeof(br->toast), "Lista actualizada");
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_FS_ENTER_DIR:
                if (br->sel_entry_idx >= 0 && br->sel_entry_idx < br->entries.count) {
                    char next_dir[SK_FS_PATH_MAX];
                    sk_fs_join(br->cur_dir, br->entries.items[br->sel_entry_idx].name,
                               next_dir, sizeof(next_dir));
                    snprintf(br->cur_dir, sizeof(br->cur_dir), "%s", next_dir);
                    br->in_file = false;
                    br->page = 0;
                    br->toast[0] = '\0';
                    browser_refresh_dir(br);
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_FS_UP_DIR: {
                char parent[SK_FS_PATH_MAX];
                sk_fs_parent_dir(br->root_dir, br->cur_dir, parent, sizeof(parent));
                snprintf(br->cur_dir, sizeof(br->cur_dir), "%s", parent);
                br->in_file = false;
                br->page = 0;
                br->toast[0] = '\0';
                browser_refresh_dir(br);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_FS_OPEN_FILE:
                if (br->sel_entry_idx >= 0 && br->sel_entry_idx < br->entries.count) {
                    const SK_FsEntry *e = &br->entries.items[br->sel_entry_idx];
                    sk_fs_join(br->cur_dir, e->name, br->cur_file, sizeof(br->cur_file));
                    snprintf(br->cur_file_name, sizeof(br->cur_file_name), "%s", e->name);
                    br->in_file = true;
                    br->page = 0;
                    br->toast[0] = '\0';
                    browser_load_open_file(br, &puzzles);
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_FS_EXIT_FILE:
                br->in_file = false;
                br->page = 0;
                br->toast[0] = '\0';
                browser_refresh_dir(br);
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_FS_CREATE_DIR: {
                char err[96] = "";
                int rc = sk_fs_create_dir(br->cur_dir, br->kb.text, err, sizeof(err));
                if (rc == 1) {
                    snprintf(br->toast, sizeof(br->toast), "Carpeta '%s' creada", br->kb.text);
                    browser_refresh_dir(br);
                } else {
                    snprintf(br->toast, sizeof(br->toast), "%s", err[0] ? err : "Error al crear carpeta");
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_FS_CREATE_FILE: {
                char err[96] = "", created[SK_FS_PATH_MAX] = "";
                int rc = sk_fs_create_file(br->cur_dir, br->kb.text, created, sizeof(created), err, sizeof(err));
                if (rc == 1) {
                    snprintf(br->toast, sizeof(br->toast), "Archivo creado");
                    browser_refresh_dir(br);
                } else {
                    snprintf(br->toast, sizeof(br->toast), "%s", err[0] ? err : "Error al crear archivo");
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_FS_RENAME: {
                char err[96] = "", new_nm[SK_FS_NAME_MAX] = "";
                bool is_dir = (br->sel_entry_idx >= 0 && br->sel_entry_idx < br->entries.count)
                              ? br->entries.items[br->sel_entry_idx].is_dir : false;
                int rc = sk_fs_rename(br->cur_dir, br->pending_name, br->kb.text, is_dir,
                                      new_nm, sizeof(new_nm), err, sizeof(err));
                if (rc == 1) {
                    snprintf(br->toast, sizeof(br->toast), "Renombrado a '%s'", new_nm);
                    browser_refresh_dir(br);
                } else {
                    snprintf(br->toast, sizeof(br->toast), "%s", err[0] ? err : "Error al renombrar");
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_FS_MOVE: {
                char err[96] = "";
                if (br->move_pick_idx >= 0 && br->move_pick_idx < br->move_targets.count) {
                    const SK_FsTarget *dst = &br->move_targets.items[br->move_pick_idx];
                    bool is_dir = (br->sel_entry_idx >= 0 && br->sel_entry_idx < br->entries.count)
                                  ? br->entries.items[br->sel_entry_idx].is_dir : false;
                    int rc = sk_fs_move(br->root_dir, br->pending_path, dst->abs_path, is_dir, err, sizeof(err));
                    if (rc == 1) {
                        snprintf(br->toast, sizeof(br->toast), "Movido a %s", dst->rel_label);
                        browser_refresh_dir(br);
                    } else {
                        snprintf(br->toast, sizeof(br->toast), "%s", err[0] ? err : "Error al mover");
                    }
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_FS_DELETE: {
                char err[96] = "";
                bool is_dir = (br->sel_entry_idx >= 0 && br->sel_entry_idx < br->entries.count)
                              ? br->entries.items[br->sel_entry_idx].is_dir : false;
                int rc = is_dir ? sk_fs_delete_dir_recursive(br->root_dir, br->pending_path, err, sizeof(err))
                                : sk_fs_delete_file(br->pending_path, err, sizeof(err));
                if (rc == 1) {
                    snprintf(br->toast, sizeof(br->toast), is_dir ? "Carpeta eliminada" : "Archivo eliminado");
                    browser_refresh_dir(br);
                } else {
                    snprintf(br->toast, sizeof(br->toast), "%s", err[0] ? err : "Error al eliminar");
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_PZ_EDIT:
                if (br->sel_puzzle_idx >= 0 && br->sel_puzzle_idx < puzzles.count) {
                    const SK_CustomPuzzle *cp = &puzzles.items[br->sel_puzzle_idx];
                    sk_editor_reset(&ui.ed);
                    memcpy(ui.ed.grid, cp->given, SK_CELLS);
                    snprintf(ui.ed.target_file, sizeof(ui.ed.target_file), "%s", br->cur_file);
                    ui.ed.edit_index = br->sel_puzzle_idx;
                    snprintf(ui.ed.edit_title, sizeof(ui.ed.edit_title), "%s", cp->title);
                    snprintf(ui.ed.status, sizeof(ui.ed.status),
                             "Editando puzzle #%d en %s", br->sel_puzzle_idx + 1, br->cur_file_name);
                    ui.screen = SK_SCREEN_EDITOR;
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_PZ_RENAME: {
                char err[96] = "";
                if (br->kb.text[0]) {
                    int rc = sk_loader_update_puzzle(br->cur_file, br->sel_puzzle_idx,
                                                     NULL, br->kb.text, NULL, NULL, err, sizeof(err));
                    if (rc == 1) {
                        snprintf(br->toast, sizeof(br->toast), "Título actualizado");
                        browser_load_open_file(br, &puzzles);
                    } else {
                        snprintf(br->toast, sizeof(br->toast), "%s", err[0] ? err : "Error al renombrar");
                    }
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_PZ_MOVE: {
                char err[96] = "";
                if (br->move_pick_idx >= 0 && br->move_pick_idx < br->move_targets.count) {
                    const SK_FsTarget *dst = &br->move_targets.items[br->move_pick_idx];
                    int rc = sk_loader_move_puzzle(br->cur_file, br->sel_puzzle_idx, dst->abs_path, err, sizeof(err));
                    if (rc == 1) {
                        snprintf(br->toast, sizeof(br->toast), "Puzzle movido a %s", dst->rel_label);
                        browser_load_open_file(br, &puzzles);
                    } else {
                        snprintf(br->toast, sizeof(br->toast), "%s", err[0] ? err : "Error al mover puzzle");
                    }
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_PZ_DELETE: {
                char err[96] = "";
                int rc = sk_loader_delete_puzzle(br->cur_file, br->sel_puzzle_idx, err, sizeof(err));
                if (rc == 1) {
                    snprintf(br->toast, sizeof(br->toast), "Puzzle eliminado del archivo");
                    browser_load_open_file(br, &puzzles);
                } else {
                    snprintf(br->toast, sizeof(br->toast), "%s", err[0] ? err : "Error al eliminar puzzle");
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;
            }

            case SK_ACT_OPEN_CUSTOM:
                if (ui.pending_custom_idx >= 0 && ui.pending_custom_idx < puzzles.count) {
                    const SK_CustomPuzzle *cp = &puzzles.items[ui.pending_custom_idx];
                    if (sk_game_start_puzzle(&game, cp->given, cp->difficulty, cp->title, true)) {
                        ui.screen = SK_SCREEN_GAME;
                        ui.game_menu = false;
                        ui.confirm_restart = false;
                        ui.confirm_solve = false;
                        sk_ui_set_status(&ui, "Puzzle cargado");
                        sk_save_game(&game, save_path);
                        last_sec_us = sk_now_us();
                    } else {
                        snprintf(br->toast, sizeof(br->toast), "No se pudo abrir este puzzle");
                    }
                } else {
                    snprintf(br->toast, sizeof(br->toast), "Puzzle no disponible (recarga la lista)");
                }
                sk_ui_render(&canvas, &ui, &game, &puzzles);
                present_canvas(&canvas, &game, true);
                break;

            case SK_ACT_SAVE_EDITOR: {
                char target[SK_FS_PATH_MAX], err[96] = "", stitle[48] = "";
                SK_Difficulty sdiff = SK_DIFF_MEDIUM;
                bool suniq = true;
                if (ui.ed.target_file[0]) {
                    snprintf(target, sizeof(target), "%s", ui.ed.target_file);
                } else {
                    sk_fs_join(br->root_dir, "mis_sudokus.txt", target, sizeof(target));
                }
                int rc = 0;
                if (ui.ed.edit_index >= 0) {
                    rc = sk_loader_update_puzzle(target, ui.ed.edit_index, ui.ed.grid,
                                                 ui.ed.edit_title[0] ? ui.ed.edit_title : NULL,
                                                 &sdiff, &suniq, err, sizeof(err));
                    snprintf(stitle, sizeof(stitle), "%s",
                             ui.ed.edit_title[0] ? ui.ed.edit_title : "Puzzle");
                } else {
                    rc = sk_loader_append_to_file(target, ui.ed.grid,
                                                  ui.ed.edit_title[0] ? ui.ed.edit_title : NULL,
                                                  &sdiff, &suniq,
                                                  stitle, sizeof(stitle), err, sizeof(err));
                }
                if (rc == 1) {
                    if (br->in_file && sk_fs_is_same_path(br->cur_file, target)) {
                        browser_load_open_file(br, &puzzles);
                    }
                    ui.ed.saved_modal = true;
                    ui.ed.last_diff = sdiff;
                    ui.ed.last_unique = suniq;
                    snprintf(ui.ed.last_title, sizeof(ui.ed.last_title), "%s", stitle);
                    sk_fs_rel_display(br->root_dir, target, ui.ed.last_path, sizeof(ui.ed.last_path));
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
                    ui.game_menu = false;
                    ui.confirm_restart = false;
                    ui.confirm_solve = false;
                    sk_ui_set_status(&ui, "Jugando tu puzzle personalizado");
                    sk_save_game(&game, save_path);
                    last_sec_us = sk_now_us();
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
                    ui.game_menu = false;
                    ui.confirm_restart = false;
                    ui.confirm_solve = false;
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
