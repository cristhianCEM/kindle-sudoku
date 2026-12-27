#include "sk_loader.h"
#include "sk_fs.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

static void trim_inplace(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' ||
                       s[len - 1] == ' '  || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static bool has_puzzle_ext(const char *name) {
    size_t len = strlen(name);
    if (len < 4) return false;
    const char *ext = name + len - 4;
    char low[5] = {
        (char)tolower((unsigned char)ext[0]),
        (char)tolower((unsigned char)ext[1]),
        (char)tolower((unsigned char)ext[2]),
        (char)tolower((unsigned char)ext[3]),
        '\0'
    };
    return (strcmp(low, ".txt") == 0 || strcmp(low, ".sdm") == 0 || strcmp(low, ".sdk") == 0);
}

static bool add_puzzle(SK_PuzzleList *list, const uint8_t grid[SK_CELLS],
                       const char *title, const char *source_name) {
    if (list->count >= SK_MAX_CUSTOM_PUZZLES) return false;
    int clues = sk_count_clues(grid);
    if (clues < 17 || sk_has_immediate_conflict(grid)) {
        list->rejected++;
        return false;
    }

    uint64_t hash = sk_puzzle_hash(grid);
    for (int i = 0; i < list->count; i++) {
        if (list->items[i].hash == hash) return false; /* Deduplicate silently */
    }

    uint8_t sol[SK_CELLS];
    int sols = sk_solve_count(grid, 2, sol, NULL);
    if (sols == 0) {
        list->rejected++;
        return false;
    }

    SK_Grade gr = sk_grade_puzzle(grid);
    SK_CustomPuzzle *p = &list->items[list->count++];
    memset(p, 0, sizeof(*p));
    memcpy(p->given, grid, SK_CELLS);
    p->difficulty = gr.difficulty;
    p->clues = clues;
    p->unique_solution = (sols == 1);
    p->hash = hash;
    snprintf(p->source_file, sizeof(p->source_file), "%s", source_name ? source_name : "custom");
    if (title && title[0]) {
        snprintf(p->title, sizeof(p->title), "%s", title);
    } else {
        snprintf(p->title, sizeof(p->title), "Puzzle %d", list->count);
    }
    return true;
}

static bool is_puzzle_char(char ch) {
    return (ch >= '0' && ch <= '9') || ch == '.' || ch == '_' || ch == '*';
}

/* Extracts up to max_out grid chars from a line if it looks purely like grid content. */
static int extract_grid_row(const char *line, uint8_t out[9]) {
    int n = 0;
    for (const char *p = line; *p; p++) {
        char ch = *p;
        if (is_puzzle_char(ch)) {
            if (n >= 9) return 0; /* >9 means single-line 81-char or non-row */
            out[n++] = (ch >= '1' && ch <= '9') ? (uint8_t)(ch - '0') : 0;
        } else if (ch == ' ' || ch == '\t' || ch == '|' || ch == '+' || ch == '-' || ch == '=') {
            continue;
        } else {
            return 0;
        }
    }
    return (n == 9) ? 9 : 0;
}

static bool is_separator_line(const char *line) {
    bool saw = false;
    for (const char *p = line; *p; p++) {
        char ch = *p;
        if (ch == ' ' || ch == '\t') continue;
        if (ch == '-' || ch == '+' || ch == '=' || ch == '|') { saw = true; continue; }
        return false;
    }
    return saw;
}

/* Parses an 81-char puzzle line (optionally followed by | Title or tab Title). */
static bool try_parse_81_line(const char *line, uint8_t out[SK_CELLS], char *out_title, size_t title_sz) {
    int n = 0;
    const char *p = line;
    while (*p && n < SK_CELLS) {
        if (is_puzzle_char(*p)) {
            out[n++] = (*p >= '1' && *p <= '9') ? (uint8_t)(*p - '0') : 0;
        } else if (*p == ' ' || *p == '\t') {
            if (n > 0 && n < SK_CELLS) {
                /* Stop if whitespace splits puzzle and trailing title after 81 digits were missed */
                if (strspn(p, " \t0123456789._*") == strlen(p)) {
                    p++;
                    continue;
                }
                break;
            }
        } else {
            break;
        }
        p++;
    }
    if (n != SK_CELLS) return false;

    out_title[0] = '\0';
    while (*p == ' ' || *p == '\t' || *p == '|' || *p == ';' || *p == ',') p++;
    if (*p && *p != '#') {
        snprintf(out_title, title_sz, "%s", p);
        trim_inplace(out_title);
    }
    return true;
}

int sk_loader_parse_text(const char *text, const char *source_name, SK_PuzzleList *out_list) {
    if (!text || !out_list) return 0;
    int added_before = out_list->count;

    const char *cur = text;
    /* Strip UTF-8 BOM if file was saved by Windows Notepad */
    if ((unsigned char)cur[0] == 0xEF &&
        (unsigned char)cur[1] == 0xBB &&
        (unsigned char)cur[2] == 0xBF) {
        cur += 3;
    }
    char line[512];
    char pending_title[64] = "";
    uint8_t block[SK_CELLS];
    int block_rows = 0;

    while (*cur) {
        size_t len = 0;
        while (*cur && *cur != '\n' && len + 1 < sizeof(line)) {
            line[len++] = *cur++;
        }
        while (*cur && *cur != '\n') cur++;
        if (*cur == '\n') cur++;
        line[len] = '\0';
        trim_inplace(line);

        if (line[0] == '\0') {
            if (block_rows == 9) {
                add_puzzle(out_list, block, pending_title, source_name);
                pending_title[0] = '\0';
            }
            block_rows = 0;
            continue;
        }

        if (line[0] == '#' || (line[0] == '/' && line[1] == '/')) {
            if (block_rows == 9) {
                add_puzzle(out_list, block, pending_title, source_name);
                block_rows = 0;
            }
            char *meta = line + (line[0] == '#' ? 1 : 2);
            if (meta[0] == 'D' && (meta[1] == ' ' || meta[1] == '\t')) {
                meta += 2;
                trim_inplace(meta);
                snprintf(pending_title, sizeof(pending_title), "%s", meta);
            } else if (meta[0] != 'A' && meta[0] != 'S' && meta[0] != 'C' &&
                       meta[0] != 'B' && meta[0] != 'U' && meta[0] != 'L') {
                trim_inplace(meta);
                if (meta[0]) snprintf(pending_title, sizeof(pending_title), "%s", meta);
            }
            continue;
        }

        if (is_separator_line(line)) continue;

        uint8_t single[SK_CELLS];
        char inline_title[64] = "";
        if (try_parse_81_line(line, single, inline_title, sizeof(inline_title))) {
            if (block_rows == 9) {
                add_puzzle(out_list, block, pending_title, source_name);
                block_rows = 0;
            }
            const char *use_title = inline_title[0] ? inline_title : pending_title;
            add_puzzle(out_list, single, use_title, source_name);
            pending_title[0] = '\0';
            continue;
        }

        uint8_t row[9];
        if (extract_grid_row(line, row) == 9) {
            if (block_rows < 9) {
                memcpy(block + block_rows * 9, row, 9);
                block_rows++;
                if (block_rows == 9) {
                    add_puzzle(out_list, block, pending_title, source_name);
                    pending_title[0] = '\0';
                    block_rows = 0;
                }
            }
        } else {
            block_rows = 0;
        }
    }

    if (block_rows == 9) {
        add_puzzle(out_list, block, pending_title, source_name);
    }
    return out_list->count - added_before;
}

int sk_loader_load_file(const char *path, const char *source_name, SK_PuzzleList *out_list) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz <= 0 || sz > 2 * 1024 * 1024) { fclose(f); return 0; }
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return 0; }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';

    int added = sk_loader_parse_text(buf, source_name, out_list);
    free(buf);
    return added;
}

int sk_loader_scan_dir(const char *dir_path, SK_PuzzleList *out_list) {
    if (!dir_path || !*dir_path || !out_list) return 0;
    int before = out_list->count;

#ifdef _WIN32
    char pattern[512];
    snprintf(pattern, sizeof(pattern), "%s\\*", dir_path);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (!has_puzzle_ext(fd.cFileName)) continue;
        char full[512];
        snprintf(full, sizeof(full), "%s\\%s", dir_path, fd.cFileName);
        sk_loader_load_file(full, fd.cFileName, out_list);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir_path);
    if (!d) return 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;
        if (!has_puzzle_ext(ent->d_name)) continue;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        struct stat st;
        if (stat(full, &st) == 0 && S_ISREG(st.st_mode)) {
            sk_loader_load_file(full, ent->d_name, out_list);
        }
    }
    closedir(d);
#endif

    return out_list->count - before;
}

static bool ensure_dir(const char *dir_path) {
    if (!dir_path || !dir_path[0]) return false;
#ifdef _WIN32
    if (_mkdir(dir_path) == 0 || errno == EEXIST) return true;
    DWORD attr = GetFileAttributesA(dir_path);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY));
#else
    if (mkdir(dir_path, 0755) == 0 || errno == EEXIST) return true;
    struct stat st;
    return (stat(dir_path, &st) == 0 && S_ISDIR(st.st_mode));
#endif
}

const char *sk_loader_default_save_dir(const char *override_dir, char *buf, size_t buf_sz) {
    if (override_dir && override_dir[0]) {
        snprintf(buf, buf_sz, "%s", override_dir);
        return buf;
    }
#ifndef _WIN32
    struct stat st;
    if (stat("/mnt/us", &st) == 0 && S_ISDIR(st.st_mode)) {
        snprintf(buf, buf_sz, "/mnt/us/sudokus");
        return buf;
    }
#endif
    snprintf(buf, buf_sz, "puzzles");
    return buf;
}

static int next_custom_number(const SK_PuzzleList *existing) {
    int max_n = 0;
    if (!existing) return 1;
    for (int i = 0; i < existing->count; i++) {
        int n = 0;
        if (sscanf(existing->items[i].title, "Mi Sudoku #%d", &n) == 1 && n > max_n) {
            max_n = n;
        }
    }
    return max_n + 1;
}

int sk_loader_save_custom(const char *dir_path, const uint8_t given[SK_CELLS],
                          const SK_PuzzleList *existing,
                          SK_Difficulty *out_diff, bool *out_unique,
                          char *out_title, size_t title_sz,
                          char *out_path, size_t path_sz,
                          char *out_err, size_t err_sz) {
    if (!dir_path || !given) return -1;
    int clues = sk_count_clues(given);
    if (clues < 17) {
        if (out_err && err_sz) {
            snprintf(out_err, err_sz, "Faltan pistas (%d/17 mínimo)", clues);
        }
        return 0;
    }
    if (sk_has_immediate_conflict(given)) {
        if (out_err && err_sz) {
            snprintf(out_err, err_sz, "Hay números duplicados en fila, col o caja");
        }
        return 0;
    }

    uint64_t hash = sk_puzzle_hash(given);
    if (existing) {
        for (int i = 0; i < existing->count; i++) {
            if (existing->items[i].hash == hash) {
                if (out_err && err_sz) {
                    snprintf(out_err, err_sz, "Este puzzle ya existe: %s", existing->items[i].title);
                }
                return 0;
            }
        }
    }

    uint8_t sol[SK_CELLS];
    int sols = sk_solve_count(given, 2, sol, NULL);
    if (sols == 0) {
        if (out_err && err_sz) {
            snprintf(out_err, err_sz, "El tablero no tiene solución válida");
        }
        return 0;
    }

    SK_Grade gr = sk_grade_puzzle(given);
    if (out_diff) *out_diff = gr.difficulty;
    if (out_unique) *out_unique = (sols == 1);

    if (!ensure_dir(dir_path)) {
        if (out_err && err_sz) {
            snprintf(out_err, err_sz, "No se pudo crear la carpeta %s", dir_path);
        }
        return -1;
    }

    char path[512];
#ifdef _WIN32
    snprintf(path, sizeof(path), "%s\\mis_sudokus.txt", dir_path);
#else
    snprintf(path, sizeof(path), "%s/mis_sudokus.txt", dir_path);
#endif
    if (out_path && path_sz) snprintf(out_path, path_sz, "%s", path);

    int num = next_custom_number(existing);
    char title[48];
    snprintf(title, sizeof(title), "Mi Sudoku #%d", num);
    if (out_title && title_sz) snprintf(out_title, title_sz, "%s", title);

    char line81[SK_CELLS + 1];
    for (int i = 0; i < SK_CELLS; i++) {
        line81[i] = (given[i] >= 1 && given[i] <= 9) ? (char)('0' + given[i]) : '0';
    }
    line81[SK_CELLS] = '\0';

    FILE *f = fopen(path, "ab");
    if (!f) {
        if (out_err && err_sz) {
            snprintf(out_err, err_sz, "Error al abrir %s", path);
        }
        return -1;
    }
    int nwr = fprintf(f, "# Creado en Kindle Sudoku (%s, %d pistas%s)\n%s | %s\n\n",
                      sk_diff_label(gr.difficulty), clues,
                      (sols == 1) ? ", solución única" : ", múltiples soluciones",
                      line81, title);
    bool ok = (nwr > 0);
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        if (out_err && err_sz) {
            snprintf(out_err, err_sz, "Error al escribir en %s", path);
        }
        return -1;
    }
    return 1;
}

static void grid_to_line81(const uint8_t grid[SK_CELLS], char out[SK_CELLS + 1]) {
    for (int i = 0; i < SK_CELLS; i++) {
        out[i] = (grid[i] >= 1 && grid[i] <= 9) ? (char)('0' + grid[i]) : '0';
    }
    out[SK_CELLS] = '\0';
}

bool sk_loader_write_file(const char *path, const SK_PuzzleList *list) {
    if (!path || !path[0] || !list) return false;
    char tmp[520];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    fprintf(f, "# Archivo de puzzles para Kindle Sudoku\n\n");
    char line81[SK_CELLS + 1];
    bool ok = true;
    for (int i = 0; i < list->count; i++) {
        const SK_CustomPuzzle *p = &list->items[i];
        grid_to_line81(p->given, line81);
        if (fprintf(f, "# %s (%d pistas%s)\n%s | %s\n\n",
                    sk_diff_label(p->difficulty), p->clues,
                    p->unique_solution ? ", solución única" : ", múltiples soluciones",
                    line81, p->title[0] ? p->title : "Puzzle") <= 0) {
            ok = false;
            break;
        }
    }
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

int sk_loader_append_to_file(const char *file_path, const uint8_t given[SK_CELLS],
                             const char *title,
                             SK_Difficulty *out_diff, bool *out_unique,
                             char *out_title, size_t title_sz,
                             char *out_err, size_t err_sz) {
    if (!file_path || !given) return -1;
    int clues = sk_count_clues(given);
    if (clues < 17) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Faltan pistas (%d/17 mínimo)", clues);
        return 0;
    }
    if (sk_has_immediate_conflict(given)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Hay números duplicados");
        return 0;
    }
    uint8_t sol[SK_CELLS];
    int sols = sk_solve_count(given, 2, sol, NULL);
    if (sols == 0) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "El tablero no tiene solución");
        return 0;
    }

    SK_PuzzleList *cur = (SK_PuzzleList *)calloc(1, sizeof(SK_PuzzleList));
    if (!cur) return -1;
    sk_loader_load_file(file_path, "custom", cur);
    uint64_t h = sk_puzzle_hash(given);
    for (int i = 0; i < cur->count; i++) {
        if (cur->items[i].hash == h) {
            if (out_err && err_sz) snprintf(out_err, err_sz, "Ya existe en este archivo: %s", cur->items[i].title);
            free(cur);
            return 0;
        }
    }

    SK_Grade gr = sk_grade_puzzle(given);
    if (out_diff) *out_diff = gr.difficulty;
    if (out_unique) *out_unique = (sols == 1);

    char final_title[48];
    if (title && title[0]) {
        snprintf(final_title, sizeof(final_title), "%s", title);
    } else {
        int num = next_custom_number(cur);
        snprintf(final_title, sizeof(final_title), "Mi Sudoku #%d", num);
    }
    if (out_title && title_sz) snprintf(out_title, title_sz, "%s", final_title);
    free(cur);

    char line81[SK_CELLS + 1];
    grid_to_line81(given, line81);

    /* Check whether existing file ends with a newline before appending */
    bool needs_nl = false;
    FILE *chk = fopen(file_path, "rb");
    if (chk) {
        if (fseek(chk, 0, SEEK_END) == 0 && ftell(chk) > 0) {
            if (fseek(chk, -1, SEEK_END) == 0) {
                int last = fgetc(chk);
                if (last != '\n' && last != EOF) needs_nl = true;
            }
        }
        fclose(chk);
    }

    FILE *f = fopen(file_path, "ab");
    if (!f) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Error al abrir el archivo");
        return -1;
    }
    int nwr = fprintf(f, "%s# %s (%d pistas%s)\n%s | %s\n\n",
                      needs_nl ? "\n\n" : "",
                      sk_diff_label(gr.difficulty), clues,
                      (sols == 1) ? ", solución única" : ", múltiples soluciones",
                      line81, final_title);
    bool ok = (nwr > 0) && (fflush(f) == 0);
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Error al guardar en archivo");
        return -1;
    }
    return 1;
}

int sk_loader_update_puzzle(const char *file_path, int index,
                            const uint8_t given[SK_CELLS], const char *new_title,
                            SK_Difficulty *out_diff, bool *out_unique,
                            char *out_err, size_t err_sz) {
    SK_PuzzleList *list = (SK_PuzzleList *)calloc(1, sizeof(SK_PuzzleList));
    if (!list) return -1;
    sk_loader_load_file(file_path, "custom", list);
    if (index < 0 || index >= list->count) {
        free(list);
        if (out_err && err_sz) snprintf(out_err, err_sz, "Puzzle no encontrado");
        return 0;
    }
    const uint8_t *use_grid = given ? given : list->items[index].given;
    int clues = sk_count_clues(use_grid);
    if (clues < 17) {
        free(list);
        if (out_err && err_sz) snprintf(out_err, err_sz, "Faltan pistas (%d/17 mínimo)", clues);
        return 0;
    }
    if (sk_has_immediate_conflict(use_grid)) {
        free(list);
        if (out_err && err_sz) snprintf(out_err, err_sz, "Hay números duplicados");
        return 0;
    }
    uint8_t sol[SK_CELLS];
    int sols = sk_solve_count(use_grid, 2, sol, NULL);
    if (sols == 0) {
        free(list);
        if (out_err && err_sz) snprintf(out_err, err_sz, "El tablero no tiene solución");
        return 0;
    }
    uint64_t new_hash = sk_puzzle_hash(use_grid);
    for (int i = 0; i < list->count; i++) {
        if (i != index && list->items[i].hash == new_hash) {
            free(list);
            if (out_err && err_sz) snprintf(out_err, err_sz, "Ya existe otro puzzle igual en este archivo");
            return 0;
        }
    }
    SK_Grade gr = sk_grade_puzzle(use_grid);
    memcpy(list->items[index].given, use_grid, SK_CELLS);
    list->items[index].difficulty = gr.difficulty;
    list->items[index].clues = clues;
    list->items[index].unique_solution = (sols == 1);
    list->items[index].hash = new_hash;
    if (new_title && new_title[0]) {
        snprintf(list->items[index].title, sizeof(list->items[index].title), "%s", new_title);
    }
    if (out_diff) *out_diff = gr.difficulty;
    if (out_unique) *out_unique = (sols == 1);

    bool ok = sk_loader_write_file(file_path, list);
    free(list);
    if (!ok) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No se pudo actualizar el archivo");
        return -1;
    }
    return 1;
}

int sk_loader_delete_puzzle(const char *file_path, int index, char *out_err, size_t err_sz) {
    SK_PuzzleList *list = (SK_PuzzleList *)calloc(1, sizeof(SK_PuzzleList));
    if (!list) return -1;
    sk_loader_load_file(file_path, "custom", list);
    if (index < 0 || index >= list->count) {
        free(list);
        if (out_err && err_sz) snprintf(out_err, err_sz, "Puzzle no encontrado");
        return 0;
    }
    for (int i = index; i < list->count - 1; i++) {
        list->items[i] = list->items[i + 1];
    }
    list->count--;
    bool ok = sk_loader_write_file(file_path, list);
    free(list);
    if (!ok) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No se pudo guardar el archivo");
        return -1;
    }
    return 1;
}

int sk_loader_move_puzzle(const char *src_path, int index, const char *dst_path,
                          char *out_err, size_t err_sz) {
    if (!src_path || !dst_path || sk_fs_is_same_path(src_path, dst_path)) return 1;
    SK_PuzzleList *src = (SK_PuzzleList *)calloc(1, sizeof(SK_PuzzleList));
    if (!src) return -1;
    sk_loader_load_file(src_path, "custom", src);
    if (index < 0 || index >= src->count) {
        free(src);
        if (out_err && err_sz) snprintf(out_err, err_sz, "Puzzle no encontrado");
        return 0;
    }
    int rc = sk_loader_append_to_file(dst_path, src->items[index].given,
                                      src->items[index].title,
                                      NULL, NULL, NULL, 0, out_err, err_sz);
    free(src);
    if (rc != 1) return rc;
    return sk_loader_delete_puzzle(src_path, index, out_err, err_sz);
}

void sk_loader_scan_default(const char *override_dir, SK_PuzzleList *out_list) {
    memset(out_list, 0, sizeof(*out_list));
    if (override_dir && override_dir[0]) {
        sk_loader_scan_dir(override_dir, out_list);
        return;
    }
    const char *dirs[] = {
        "/mnt/us/sudokus",
        "/mnt/us/games/kindle-sudoku/puzzles",
        "puzzles",
        NULL
    };
    for (int i = 0; dirs[i]; i++) {
        sk_loader_scan_dir(dirs[i], out_list);
    }
}
