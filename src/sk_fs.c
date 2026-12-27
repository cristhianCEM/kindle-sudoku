#include "sk_fs.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define SK_SEP '\\'
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#define SK_SEP '/'
#endif

static void norm_slashes(char *s) {
    for (; *s; s++) {
#ifdef _WIN32
        if (*s == '/') *s = '\\';
#else
        if (*s == '\\') *s = '/';
#endif
    }
}

static void strip_trailing_sep(char *s) {
    size_t len = strlen(s);
    while (len > 1 && (s[len - 1] == '/' || s[len - 1] == '\\')) {
#ifdef _WIN32
        if (len == 3 && s[1] == ':') break;
#endif
        s[--len] = '\0';
    }
}

static int ci_cmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

bool sk_fs_has_puzzle_ext(const char *name) {
    if (!name) return false;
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

bool sk_fs_is_safe_name(const char *name) {
    if (!name || !name[0]) return false;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return false;
    size_t len = strlen(name);
    if (len >= SK_FS_NAME_MAX - 1) return false;
    if (name[0] == ' ' || name[len - 1] == ' ' || name[0] == '.' || name[len - 1] == '.') {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' ||
            c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            return false;
        }
    }
    return true;
}

bool sk_fs_ensure_dir(const char *dir_path) {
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

static bool path_exists(const char *path) {
#ifdef _WIN32
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return (stat(path, &st) == 0);
#endif
}

const char *sk_fs_root_dir(const char *override_dir, char *buf, size_t buf_sz) {
    if (override_dir && override_dir[0]) {
        snprintf(buf, buf_sz, "%s", override_dir);
    } else {
#ifndef _WIN32
        struct stat st;
        if (stat("/mnt/us", &st) == 0 && S_ISDIR(st.st_mode)) {
            snprintf(buf, buf_sz, "/mnt/us/sudokus");
        } else {
            snprintf(buf, buf_sz, "puzzles");
        }
#else
        snprintf(buf, buf_sz, "puzzles");
#endif
    }
    norm_slashes(buf);
    strip_trailing_sep(buf);
    sk_fs_ensure_dir(buf);
    return buf;
}

void sk_fs_join(const char *dir, const char *name, char *out, size_t out_sz) {
    char d[SK_FS_PATH_MAX];
    snprintf(d, sizeof(d), "%s", dir ? dir : "");
    norm_slashes(d);
    strip_trailing_sep(d);
    snprintf(out, out_sz, "%s%c%s", d, SK_SEP, name ? name : "");
}

bool sk_fs_is_same_path(const char *a, const char *b) {
    char pa[SK_FS_PATH_MAX], pb[SK_FS_PATH_MAX];
    snprintf(pa, sizeof(pa), "%s", a ? a : "");
    snprintf(pb, sizeof(pb), "%s", b ? b : "");
    norm_slashes(pa); strip_trailing_sep(pa);
    norm_slashes(pb); strip_trailing_sep(pb);
#ifdef _WIN32
    return ci_cmp(pa, pb) == 0;
#else
    return strcmp(pa, pb) == 0;
#endif
}

bool sk_fs_is_inside(const char *dir, const char *candidate) {
    char d[SK_FS_PATH_MAX], c[SK_FS_PATH_MAX];
    snprintf(d, sizeof(d), "%s", dir ? dir : "");
    snprintf(c, sizeof(c), "%s", candidate ? candidate : "");
    norm_slashes(d); strip_trailing_sep(d);
    norm_slashes(c); strip_trailing_sep(c);
    size_t dl = strlen(d);
    if (dl == 0) return false;
#ifdef _WIN32
    if (strlen(c) <= dl) return false;
    for (size_t i = 0; i < dl; i++) {
        if (tolower((unsigned char)d[i]) != tolower((unsigned char)c[i])) return false;
    }
#else
    if (strlen(c) <= dl || strncmp(c, d, dl) != 0) return false;
#endif
    return (c[dl] == '/' || c[dl] == '\\');
}

void sk_fs_parent_dir(const char *root_dir, const char *cur_dir, char *out, size_t out_sz) {
    if (sk_fs_is_same_path(root_dir, cur_dir) || !sk_fs_is_inside(root_dir, cur_dir)) {
        snprintf(out, out_sz, "%s", root_dir);
        return;
    }
    snprintf(out, out_sz, "%s", cur_dir);
    norm_slashes(out);
    strip_trailing_sep(out);
    char *slash = strrchr(out, SK_SEP);
    if (slash) *slash = '\0';
    if (!sk_fs_is_same_path(root_dir, out) && !sk_fs_is_inside(root_dir, out)) {
        snprintf(out, out_sz, "%s", root_dir);
    }
}

void sk_fs_rel_display(const char *root_dir, const char *abs_path, char *out, size_t out_sz) {
    if (sk_fs_is_same_path(root_dir, abs_path)) {
        snprintf(out, out_sz, "/sudokus");
        return;
    }
    char r[SK_FS_PATH_MAX], p[SK_FS_PATH_MAX];
    snprintf(r, sizeof(r), "%s", root_dir ? root_dir : "");
    snprintf(p, sizeof(p), "%s", abs_path ? abs_path : "");
    norm_slashes(r); strip_trailing_sep(r);
    norm_slashes(p); strip_trailing_sep(p);
    size_t rl = strlen(r);
    if (sk_fs_is_inside(r, p)) {
        snprintf(out, out_sz, "/sudokus%s", p + rl);
        for (char *s = out; *s; s++) if (*s == '\\') *s = '/';
    } else {
        snprintf(out, out_sz, "%s", p);
    }
}

static int cmp_entries(const void *pa, const void *pb) {
    const SK_FsEntry *a = (const SK_FsEntry *)pa;
    const SK_FsEntry *b = (const SK_FsEntry *)pb;
    if (a->is_dir != b->is_dir) return a->is_dir ? -1 : 1;
    return ci_cmp(a->name, b->name);
}

int sk_fs_list_dir(const char *dir_path, SK_FsList *out_list) {
    memset(out_list, 0, sizeof(*out_list));
    if (!dir_path || !dir_path[0]) return 0;

#ifdef _WIN32
    char pattern[SK_FS_PATH_MAX];
    snprintf(pattern, sizeof(pattern), "%s\\*", dir_path);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        const char *name = fd.cFileName;
        if (name[0] == '.') continue;
        bool is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!is_dir && !sk_fs_has_puzzle_ext(name)) continue;
        if (out_list->count >= SK_FS_MAX_ENTRIES) { out_list->truncated = true; break; }
        SK_FsEntry *e = &out_list->items[out_list->count++];
        snprintf(e->name, sizeof(e->name), "%s", name);
        e->is_dir = is_dir;
        e->size_bytes = is_dir ? 0 : (((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir_path);
    if (!d) return 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        const char *name = ent->d_name;
        if (name[0] == '.') continue;
        char full[SK_FS_PATH_MAX];
        sk_fs_join(dir_path, name, full, sizeof(full));
        struct stat st;
        if (stat(full, &st) != 0) continue;
        bool is_dir = S_ISDIR(st.st_mode);
        if (!is_dir && (!S_ISREG(st.st_mode) || !sk_fs_has_puzzle_ext(name))) continue;
        if (out_list->count >= SK_FS_MAX_ENTRIES) { out_list->truncated = true; break; }
        SK_FsEntry *e = &out_list->items[out_list->count++];
        snprintf(e->name, sizeof(e->name), "%s", name);
        e->is_dir = is_dir;
        e->size_bytes = is_dir ? 0 : (uint64_t)st.st_size;
    }
    closedir(d);
#endif

    if (out_list->count > 1) {
        qsort(out_list->items, (size_t)out_list->count, sizeof(SK_FsEntry), cmp_entries);
    }
    return out_list->count;
}

static void collect_dirs_rec(const char *root_dir, const char *cur_dir, const char *exclude_dir,
                             int depth, SK_FsTargetList *out) {
    if (depth > 6 || out->count >= SK_FS_MAX_DIRS) return;
    SK_FsList ls;
    sk_fs_list_dir(cur_dir, &ls);
    for (int i = 0; i < ls.count && out->count < SK_FS_MAX_DIRS; i++) {
        if (!ls.items[i].is_dir) continue;
        char full[SK_FS_PATH_MAX];
        sk_fs_join(cur_dir, ls.items[i].name, full, sizeof(full));
        if (exclude_dir && exclude_dir[0] &&
            (sk_fs_is_same_path(full, exclude_dir) || sk_fs_is_inside(exclude_dir, full))) {
            continue;
        }
        SK_FsTarget *t = &out->items[out->count++];
        snprintf(t->abs_path, sizeof(t->abs_path), "%s", full);
        sk_fs_rel_display(root_dir, full, t->rel_label, sizeof(t->rel_label));
        collect_dirs_rec(root_dir, full, exclude_dir, depth + 1, out);
    }
}

int sk_fs_list_move_dirs(const char *root_dir, const char *exclude_dir, SK_FsTargetList *out_list) {
    memset(out_list, 0, sizeof(*out_list));
    SK_FsTarget *root_t = &out_list->items[out_list->count++];
    snprintf(root_t->abs_path, sizeof(root_t->abs_path), "%s", root_dir);
    snprintf(root_t->rel_label, sizeof(root_t->rel_label), "/sudokus (raíz)");
    collect_dirs_rec(root_dir, root_dir, exclude_dir, 0, out_list);
    return out_list->count;
}

static void collect_files_rec(const char *root_dir, const char *cur_dir, const char *exclude_file,
                              int depth, SK_FsTargetList *out) {
    if (depth > 6 || out->count >= SK_FS_MAX_DIRS) return;
    SK_FsList ls;
    sk_fs_list_dir(cur_dir, &ls);
    for (int i = 0; i < ls.count && out->count < SK_FS_MAX_DIRS; i++) {
        char full[SK_FS_PATH_MAX];
        sk_fs_join(cur_dir, ls.items[i].name, full, sizeof(full));
        if (ls.items[i].is_dir) {
            collect_files_rec(root_dir, full, exclude_file, depth + 1, out);
        } else {
            if (exclude_file && exclude_file[0] && sk_fs_is_same_path(full, exclude_file)) continue;
            SK_FsTarget *t = &out->items[out->count++];
            snprintf(t->abs_path, sizeof(t->abs_path), "%s", full);
            sk_fs_rel_display(root_dir, full, t->rel_label, sizeof(t->rel_label));
        }
    }
}

int sk_fs_list_move_files(const char *root_dir, const char *exclude_file, SK_FsTargetList *out_list) {
    memset(out_list, 0, sizeof(*out_list));
    collect_files_rec(root_dir, root_dir, exclude_file, 0, out_list);
    return out_list->count;
}

static int count_tree_rec(const char *dir_path, int depth) {
    if (depth > 8) return 0;
    int total = 0;
#ifdef _WIN32
    char pattern[SK_FS_PATH_MAX];
    snprintf(pattern, sizeof(pattern), "%s\\*", dir_path);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        const char *name = fd.cFileName;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        total++;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            char sub[SK_FS_PATH_MAX];
            sk_fs_join(dir_path, name, sub, sizeof(sub));
            total += count_tree_rec(sub, depth + 1);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir_path);
    if (!d) return 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        const char *name = ent->d_name;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        total++;
        char sub[SK_FS_PATH_MAX];
        sk_fs_join(dir_path, name, sub, sizeof(sub));
        struct stat st;
        if (stat(sub, &st) == 0 && S_ISDIR(st.st_mode)) {
            total += count_tree_rec(sub, depth + 1);
        }
    }
    closedir(d);
#endif
    return total;
}

int sk_fs_count_tree(const char *dir_path) {
    return count_tree_rec(dir_path, 0);
}

int sk_fs_create_dir(const char *parent_dir, const char *name, char *out_err, size_t err_sz) {
    if (!sk_fs_is_safe_name(name)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Nombre de carpeta no válido");
        return 0;
    }
    char full[SK_FS_PATH_MAX];
    sk_fs_join(parent_dir, name, full, sizeof(full));
    if (path_exists(full)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Ya existe '%s'", name);
        return 0;
    }
#ifdef _WIN32
    if (_mkdir(full) != 0) {
#else
    if (mkdir(full, 0755) != 0) {
#endif
        if (out_err && err_sz) snprintf(out_err, err_sz, "No se pudo crear la carpeta");
        return -1;
    }
    return 1;
}

int sk_fs_create_file(const char *parent_dir, const char *name,
                      char *out_full_path, size_t path_sz,
                      char *out_err, size_t err_sz) {
    if (!sk_fs_is_safe_name(name)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Nombre de archivo no válido");
        return 0;
    }
    char final_name[SK_FS_NAME_MAX];
    if (sk_fs_has_puzzle_ext(name)) {
        snprintf(final_name, sizeof(final_name), "%s", name);
    } else {
        snprintf(final_name, sizeof(final_name), "%s.txt", name);
    }
    if (!sk_fs_is_safe_name(final_name)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Nombre demasiado largo");
        return 0;
    }

    char full[SK_FS_PATH_MAX];
    sk_fs_join(parent_dir, final_name, full, sizeof(full));
    if (path_exists(full)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Ya existe '%s'", final_name);
        return 0;
    }
    FILE *f = fopen(full, "wb");
    if (!f) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No se pudo crear '%s'", final_name);
        return -1;
    }
    fprintf(f, "# Archivo de puzzles para Kindle Sudoku\n\n");
    bool ok = (fflush(f) == 0);
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Error al escribir archivo");
        return -1;
    }
    if (out_full_path && path_sz) snprintf(out_full_path, path_sz, "%s", full);
    return 1;
}

int sk_fs_rename(const char *parent_dir, const char *old_name, const char *new_name,
                 bool is_dir, char *out_new_name, size_t name_sz,
                 char *out_err, size_t err_sz) {
    if (!sk_fs_is_safe_name(new_name)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Nombre no válido");
        return 0;
    }
    char final_name[SK_FS_NAME_MAX];
    if (!is_dir && !sk_fs_has_puzzle_ext(new_name)) {
        /* Preserve original extension (.txt / .sdm / .sdk) */
        size_t ol = strlen(old_name);
        const char *ext = (ol >= 4 && sk_fs_has_puzzle_ext(old_name)) ? (old_name + ol - 4) : ".txt";
        snprintf(final_name, sizeof(final_name), "%s%s", new_name, ext);
    } else {
        snprintf(final_name, sizeof(final_name), "%s", new_name);
    }
    if (out_new_name && name_sz) snprintf(out_new_name, name_sz, "%s", final_name);

    char old_p[SK_FS_PATH_MAX], new_p[SK_FS_PATH_MAX];
    sk_fs_join(parent_dir, old_name, old_p, sizeof(old_p));
    sk_fs_join(parent_dir, final_name, new_p, sizeof(new_p));
    if (strcmp(old_name, final_name) == 0) return 1;
    if (path_exists(new_p) && !sk_fs_is_same_path(old_p, new_p)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Ya existe '%s'", final_name);
        return 0;
    }
    if (rename(old_p, new_p) != 0) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No se pudo renombrar");
        return -1;
    }
    return 1;
}

int sk_fs_move(const char *root_dir, const char *src_path, const char *dst_dir,
               bool is_dir, char *out_err, size_t err_sz) {
    if (sk_fs_is_same_path(src_path, root_dir)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No puedes mover la raíz");
        return 0;
    }
    if (!sk_fs_is_same_path(dst_dir, root_dir) && !sk_fs_is_inside(root_dir, dst_dir)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Destino fuera de /sudokus/");
        return 0;
    }
    if (is_dir && (sk_fs_is_same_path(src_path, dst_dir) || sk_fs_is_inside(src_path, dst_dir))) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No puedes mover una carpeta dentro de sí misma");
        return 0;
    }

    char src_copy[SK_FS_PATH_MAX];
    snprintf(src_copy, sizeof(src_copy), "%s", src_path);
    norm_slashes(src_copy);
    strip_trailing_sep(src_copy);
    const char *base = strrchr(src_copy, SK_SEP);
    base = base ? (base + 1) : src_copy;

    char dst_p[SK_FS_PATH_MAX];
    sk_fs_join(dst_dir, base, dst_p, sizeof(dst_p));
    if (sk_fs_is_same_path(src_copy, dst_p)) return 1;
    if (path_exists(dst_p)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Ya existe '%s' en destino", base);
        return 0;
    }
    if (rename(src_copy, dst_p) != 0) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "Error al mover elemento");
        return -1;
    }
    return 1;
}

int sk_fs_delete_file(const char *file_path, char *out_err, size_t err_sz) {
    if (remove(file_path) != 0) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No se pudo eliminar el archivo");
        return -1;
    }
    return 1;
}

static bool remove_tree_rec(const char *dir_path, int depth) {
    if (depth > 8) return false;
    bool ok = true;
#ifdef _WIN32
    char pattern[SK_FS_PATH_MAX];
    snprintf(pattern, sizeof(pattern), "%s\\*", dir_path);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const char *name = fd.cFileName;
            if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
            char sub[SK_FS_PATH_MAX];
            sk_fs_join(dir_path, name, sub, sizeof(sub));
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!remove_tree_rec(sub, depth + 1)) ok = false;
            } else {
                if (remove(sub) != 0) ok = false;
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    if (_rmdir(dir_path) != 0) ok = false;
#else
    DIR *d = opendir(dir_path);
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            const char *name = ent->d_name;
            if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
            char sub[SK_FS_PATH_MAX];
            sk_fs_join(dir_path, name, sub, sizeof(sub));
            struct stat st;
            if (stat(sub, &st) == 0 && S_ISDIR(st.st_mode)) {
                if (!remove_tree_rec(sub, depth + 1)) ok = false;
            } else {
                if (remove(sub) != 0) ok = false;
            }
        }
        closedir(d);
    }
    if (rmdir(dir_path) != 0) ok = false;
#endif
    return ok;
}

int sk_fs_delete_dir_recursive(const char *root_dir, const char *target_dir,
                               char *out_err, size_t err_sz) {
    if (sk_fs_is_same_path(root_dir, target_dir) || !sk_fs_is_inside(root_dir, target_dir)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No se puede eliminar esta carpeta");
        return 0;
    }
    if (!remove_tree_rec(target_dir, 0)) {
        if (out_err && err_sz) snprintf(out_err, err_sz, "No se pudo eliminar toda la carpeta");
        return -1;
    }
    return 1;
}
