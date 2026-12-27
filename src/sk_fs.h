#ifndef SK_FS_H
#define SK_FS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SK_FS_MAX_ENTRIES 256
#define SK_FS_MAX_DIRS    128
#define SK_FS_NAME_MAX    96
#define SK_FS_PATH_MAX    512

typedef struct {
    char name[SK_FS_NAME_MAX];
    bool is_dir;
    uint64_t size_bytes;
} SK_FsEntry;

typedef struct {
    SK_FsEntry items[SK_FS_MAX_ENTRIES];
    int count;
    bool truncated;
} SK_FsList;

typedef struct {
    char abs_path[SK_FS_PATH_MAX];
    char rel_label[SK_FS_NAME_MAX + 32]; /* e.g. "/sudokus" or "Faciles/diarios.txt" */
} SK_FsTarget;

typedef struct {
    SK_FsTarget items[SK_FS_MAX_DIRS];
    int count;
} SK_FsTargetList;

/* Root directory helpers */
const char *sk_fs_root_dir(const char *override_dir, char *buf, size_t buf_sz);
bool sk_fs_ensure_dir(const char *dir_path);
bool sk_fs_is_safe_name(const char *name);
bool sk_fs_has_puzzle_ext(const char *name);
void sk_fs_join(const char *dir, const char *name, char *out, size_t out_sz);
void sk_fs_parent_dir(const char *root_dir, const char *cur_dir, char *out, size_t out_sz);
bool sk_fs_is_same_path(const char *a, const char *b);
bool sk_fs_is_inside(const char *dir, const char *candidate);
void sk_fs_rel_display(const char *root_dir, const char *abs_path, char *out, size_t out_sz);

/* Lazy single-directory listing (does NOT read/parse puzzle contents). */
int sk_fs_list_dir(const char *dir_path, SK_FsList *out_list);

/* Recursive directory / file listing (used ONLY when opening Move picker). */
int sk_fs_list_move_dirs(const char *root_dir, const char *exclude_dir, SK_FsTargetList *out_list);
int sk_fs_list_move_files(const char *root_dir, const char *exclude_file, SK_FsTargetList *out_list);

/* Count entries inside a folder recursively (for delete confirmation warnings). */
int sk_fs_count_tree(const char *dir_path);

/* CRUD operations (return 1 on success, 0 on validation/conflict, -1 on I/O error). */
int sk_fs_create_dir(const char *parent_dir, const char *name, char *out_err, size_t err_sz);
int sk_fs_create_file(const char *parent_dir, const char *name,
                      char *out_full_path, size_t path_sz,
                      char *out_err, size_t err_sz);
int sk_fs_rename(const char *parent_dir, const char *old_name, const char *new_name,
                 bool is_dir, char *out_new_name, size_t name_sz,
                 char *out_err, size_t err_sz);
int sk_fs_move(const char *root_dir, const char *src_path, const char *dst_dir,
               bool is_dir, char *out_err, size_t err_sz);
int sk_fs_delete_file(const char *file_path, char *out_err, size_t err_sz);
int sk_fs_delete_dir_recursive(const char *root_dir, const char *target_dir,
                               char *out_err, size_t err_sz);

#ifdef __cplusplus
}
#endif

#endif /* SK_FS_H */
