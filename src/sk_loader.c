#include "sk_loader.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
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

void sk_loader_scan_default(const char *override_dir, SK_PuzzleList *out_list) {
    memset(out_list, 0, sizeof(*out_list));
    if (override_dir && override_dir[0]) {
        sk_loader_scan_dir(override_dir, out_list);
        return;
    }
    const char *dirs[] = {
        "/mnt/us/documents/sudoku_puzzles",
        "/mnt/us/games/kindle-sudoku/puzzles",
        "puzzles",
        NULL
    };
    for (int i = 0; dirs[i]; i++) {
        sk_loader_scan_dir(dirs[i], out_list);
    }
}
