// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef INFILTRATR_FILE_REQUESTER_V1_H
#define INFILTRATR_FILE_REQUESTER_V1_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

#define INFILTRATR_ASL_PATH "/System/Libraries/asl.so"
#define INFILTRATR_FILE_REQUESTER_PATH INFILTRATR_ASL_PATH
#define INFILTRATR_FILE_REQUESTER_SYMBOL "infiltratr_file_requester_v1"

enum { IFR_OPEN = 1, IFR_SAVE_AS, IFR_FOLDER, IFR_OPEN_OR_FOLDER };
enum { IFR_OK = 1, IFR_CANCELLED = 0, IFR_INVALID = -1, IFR_NO_SPACE = -2,
       IFR_UNAVAILABLE = -3, IFR_IO = -4 };
enum { IFR_CANCEL = 0, IFR_SUBMIT, IFR_ENTER, IFR_UP, IFR_HOME, IFR_HIDDEN,
       IFR_REFRESH, IFR_ACTIVATE, IFR_REPLACE, IFR_BACK, IFR_SELECT_FOLDER };

typedef struct {
    const char *name;
    uint32_t folder;
} IfrEntryV1;

/* Borrowed strings and entries are valid during one presentation call. */
typedef struct {
    uint32_t mode, show_hidden;
    const char *title, *accept, *directory, *message;
    const char *replace_path; /* Non-null only during overwrite confirmation. */
    const IfrEntryV1 *entries;
    size_t count;
} IfrViewV1;

/* IFR_OPEN_OR_FOLDER behaves like IFR_OPEN, with one extra action.
 * IFR_SELECT_FOLDER accepts a folder row or SIZE_MAX for the current directory.
 * Return a row for ACTIVATE or text for SUBMIT/ENTER. Text belongs to the
 * host and stays valid until the next call or the end of this request. */
typedef struct {
    uint32_t action;
    size_t row;
    const char *text;
} IfrActionV1;

typedef void (*IfrPresentV1)(void *context, const IfrViewV1 *view, IfrActionV1 *action);
typedef struct {
    size_t size;
    uint32_t mode;
    const char *title;       /* Optional */
    const char *directory;   /* Optional, defaults to the user's home */
    IfrPresentV1 present;
    void *context;
} IfrRequestV1;

/* Synchronous, one absolute path. All lengths include the trailing NUL.
 * The output is untouched on cancellation and error. No file is written. */
typedef int (*IfrRequestFnV1)(const IfrRequestV1 *, char *, size_t);
int infiltratr_file_requester_v1(const IfrRequestV1 *request, char *output, size_t capacity);
#ifdef __cplusplus
}
#endif
#endif
