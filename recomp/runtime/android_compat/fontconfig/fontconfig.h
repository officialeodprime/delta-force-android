#ifndef ANDROID_FCSHIM_H
#define ANDROID_FCSHIM_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef unsigned char FcChar8;
typedef int FcResult; enum { FcResultMatch = 0, FcResultNoMatch = 1 };
typedef int FcMatchKind; enum { FcMatchPattern = 0 };
#define FC_FAMILY "family"
#define FC_WEIGHT "weight"
#define FC_SLANT "slant"
#define FC_FILE "file"
#define FC_INDEX "index"
#define FC_WEIGHT_REGULAR 80
#define FC_WEIGHT_BOLD 200
#define FC_SLANT_ROMAN 0
#define FC_SLANT_ITALIC 100
typedef struct FcPattern { int bold, italic; const char *file; } FcPattern;
static inline int FcInit(void) { return 1; }
static inline FcPattern *FcPatternCreate(void) { return (FcPattern *)calloc(1, sizeof(FcPattern)); }
static inline void FcPatternDestroy(FcPattern *p) { free(p); }
static inline int FcPatternAddString(FcPattern *p, const char *o, const FcChar8 *s) { (void)p; (void)o; (void)s; return 1; }
static inline int FcPatternAddInteger(FcPattern *p, const char *o, int v) {
    if (!strcmp(o, FC_WEIGHT)) p->bold = v >= FC_WEIGHT_BOLD;
    else if (!strcmp(o, FC_SLANT)) p->italic = v == FC_SLANT_ITALIC;
    return 1; }
static inline int FcConfigSubstitute(void *c, FcPattern *p, FcMatchKind k) { (void)c; (void)p; (void)k; return 1; }
static inline void FcDefaultSubstitute(FcPattern *p) { (void)p; }
static inline FcPattern *FcFontMatch(void *c, FcPattern *p, FcResult *r) {
    static const char *reg[] = {"/system/fonts/Roboto-Regular.ttf", "/system/fonts/RobotoStatic-Regular.ttf", "/system/fonts/DroidSans.ttf", "/system/fonts/NotoSans-Regular.ttf", 0};
    static const char *bld[] = {"/system/fonts/Roboto-Bold.ttf", "/system/fonts/RobotoStatic-Bold.ttf", "/system/fonts/DroidSans-Bold.ttf", 0};
    static const char *ita[] = {"/system/fonts/Roboto-Italic.ttf", "/system/fonts/RobotoStatic-Italic.ttf", 0};
    const char **lists[3] = { p->italic ? ita : p->bold ? bld : reg, reg, 0 };
    (void)c;
    for (int l = 0; l < 2; l++) for (int k = 0; lists[l][k]; k++) {
        FILE *f = fopen(lists[l][k], "rb");
        if (f) { fclose(f); FcPattern *m = FcPatternCreate(); m->file = lists[l][k]; *r = FcResultMatch; return m; } }
    *r = FcResultNoMatch; return 0; }
static inline FcResult FcPatternGetString(const FcPattern *p, const char *o, int n, FcChar8 **s) {
    (void)n; if (!strcmp(o, FC_FILE) && p && p->file) { *s = (FcChar8 *)p->file; return FcResultMatch; } return FcResultNoMatch; }
static inline FcResult FcPatternGetInteger(const FcPattern *p, const char *o, int n, int *v) { (void)p; (void)o; (void)n; *v = 0; return FcResultMatch; }
#endif
