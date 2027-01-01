// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef INFILTRATR_FILE_DIALOG_V1_H
#define INFILTRATR_FILE_DIALOG_V1_H
#include "file_requester_v1.h"
#ifdef __cplusplus
extern "C" {
#endif
#define INFILTRATR_ASL_SYMBOL "AslRequest"
#define INFILTRATR_FILE_DIALOG_SYMBOL "infiltratr_file_dialog_v1"
/* FileRequester draws and runs the window. A caller may provide filtering and
 * pixels, never controls or layout. The callbacks are serial and may run on a
 * worker while this call is active. No data is retained when the call ends.
 * preview fills at most edge*edge packed ARGB pixels in row order, setting
 * width and height, then returns 1 on success. Use zero for unavailable. */
typedef struct {
    size_t size;
    uint32_t mode;
    uint32_t parent_xid;
    const char *title;
    const char *directory;
    const char *suggested_name;
    void *context;
    int (*accepts)(void *, const char *);
    int (*preview)(void *, const char *, uint32_t edge, uint32_t *pixels,
                   uint32_t *width, uint32_t *height);
} IfrDialogV1;
typedef int (*IfrDialogFnV1)(const IfrDialogV1 *, char *, size_t);
/* Native Linux interface. Both functions take the same request and output buffer. */
int AslRequest(const IfrDialogV1 *, char *, size_t);
int infiltratr_file_dialog_v1(const IfrDialogV1 *, char *, size_t);
#ifdef __cplusplus
}
#endif
#endif
