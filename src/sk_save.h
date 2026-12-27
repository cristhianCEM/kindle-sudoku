#ifndef SK_SAVE_H
#define SK_SAVE_H

#include <stdbool.h>
#include "sk_sudoku.h"

#ifdef __cplusplus
extern "C" {
#endif

bool sk_save_game(const SK_Game *g, const char *path);
bool sk_load_game(SK_Game *g, const char *path);

#ifdef __cplusplus
}
#endif

#endif /* SK_SAVE_H */
