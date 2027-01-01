#ifndef INFILTRATR_GADTOOLS_V1_H
#define INFILTRATR_GADTOOLS_V1_H

#include <infiltratr/menu_v1.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IF_GADTOOLS_PATH "/System/Libraries/gadtools.so"

typedef int32_t (*IfMenuMeasureV1)(void *context, const char *text, int32_t size);

int LayoutMenuItemsA(IfMenuLayoutV1 *layout, int32_t i, IfMenuMeasureV1 measure, void *ctx);
int LayoutMenusA(IfMenuLayoutV1 *out, uint32_t capacity, const IfMenuGroupV1 *groups,
                  int32_t count, int32_t titles, int32_t width, int32_t height,
                  IfMenuMeasureV1 measure, void *ctx);

const IfMenuItemV1 *GetMenuCommand(const char *);
const IfMenuGroupV1 *GetDefaultMenus(int32_t *);

#ifdef __cplusplus
}
#endif
#endif
