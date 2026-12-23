/*
* Copyright (c) 2026 Calvin Rose
*
* Permission is hereby granted, free of charge, to any person obtaining a copy
* of this software and associated documentation files (the "Software"), to
* deal in the Software without restriction, including without limitation the
* rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
* sell copies of the Software, and to permit persons to whom the Software is
* furnished to do so, subject to the following conditions:
*
* The above copyright notice and this permission notice shall be included in
* all copies or substantial portions of the Software.
*
* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
* IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
* FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
* AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
* LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
* FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
* IN THE SOFTWARE.
*/

#ifndef JANET_UTIL_H_defined
#define JANET_UTIL_H_defined

#ifndef JANET_AMALG
#include "features.h"
#include <janet.h>
#include "state.h"
#endif

#include <stdio.h>
#include <errno.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

#ifdef JANET_EV
#ifndef JANET_WINDOWS
#include <pthread.h>
#endif
#endif

#if !defined(JANET_REDUCED_OS) || !defined(JANET_SINGLE_THREADED)
#include <time.h>
#define JANET_GETTIME
#endif

/* Handle runtime errors */
#ifndef JANET_EXIT
#include <stdio.h>
#define JANET_EXIT(m) do { \
    fprintf(stderr, "janet abort at %s:%d: %s\n",\
        __FILE__,\
        __LINE__,\
        (m));\
    abort();\
} while (0)
#endif

#define JANET_MARSHAL_DECREF 0x40000

#define janet_assert(c, m) do { \
    if (!(c)) JANET_EXIT((m)); \
} while (0)

/* Embed bitset into array of uint32_ts */
static inline void bs_set_bit(uint32_t *bitset, int32_t index) {
    bitset[index >> 5] |= (uint32_t)1 << (index & 0x1F);
}
static inline void bs_clear_bit(uint32_t *bitset, int32_t index) {
    bitset[index >> 5] &= ~((uint32_t)1 << (index & 0x1F));
}
static inline int bs_read_bit(const uint32_t *bitset, int32_t index) {
    return !!(bitset[index >> 5] & ((uint32_t)1 << (index & 0x1F)));
}

static inline void byteset_init(uint32_t set[8], JanetByteView view) {
    memset(set, 0, 8 * sizeof(uint32_t));
    for (int32_t i = 0; i < view.len; i++)
        bs_set_bit(set, view.bytes[i]);
}

/* Utils */
uint32_t janet_hash_mix(uint32_t input, uint32_t more);
int32_t janet_hash_u64(uint64_t h);

#define janet_maphash(cap, hash) ((uint32_t)(hash) & (cap - 1))

/* janet_bitwise_same is true when x and y are the same type and bits,
 * guarded for the nanboxed implementation */
#if defined(JANET_NANBOX_64) || defined(JANET_NANBOX_32)
#define janet_bitwise_same(x, y) (janet_u64(x) == janet_u64(y))
#else
#define janet_bitwise_same(x, y) ((x).type == (y).type && janet_u64(x) == janet_u64(y))
#endif

int janet_valid_utf8(const uint8_t *str, int32_t len);

int janet_is_symbol_char(uint8_t c);

extern const char janet_base64[65];

static inline void janet_storage_fill_values(Janet *dest, int32_t n, Janet value) {
    for (int32_t i = 0; i < n; i++) dest[i] = value;
}

#ifdef JANET_BIG_ENDIAN
#define JANET_REVERSE_LE 1
#else
#define JANET_REVERSE_LE 0
#endif

static inline Janet janet_buffer_push_ordered(JanetBuffer *buffer, int reverse, const void *data, int32_t n) {
    const uint8_t *bytes = data;
    janet_buffer_extra(buffer, n);
    uint8_t *out = buffer->data + buffer->count;
    for (int32_t i = 0; i < n; i++) out[i] = bytes[reverse ? n - 1 - i : i];
    buffer->count += n;
    return janet_wrap_buffer(buffer);
}

static inline int32_t blit_split(uintptr_t a, uintptr_t b, int64_t delta, int32_t n) {
    if (a >= b) return 0;
    if (!delta) return n;
    int64_t k = 1 + (int64_t)(b - a - 1) / delta;
    return k < n ? (int32_t)k : n;
}

#define JANET_DEFINE_STORAGE_BLIT(NAME, DEST, T, ENSURE, SETCOUNT, ZERO, MAX) \
static inline DEST *NAME(DEST *dest, int32_t at, const T *src, int32_t start, \
                        int32_t n, int64_t ds, int64_t ss, const char *error, int incremental) { \
    if (n < 0) janet_panic(error); \
    if (!n) return dest; \
    int64_t step = ds < 0 ? -ds : ds; \
    int64_t limit = at + 1LL + (n - 1) * step; \
    if (limit > MAX) janet_panic(error); \
    int32_t end = (int32_t)limit; \
    src += start; \
    if (n == 1 && at == dest->count) { \
        T value = *src; \
        if (end > dest->capacity) ENSURE(dest, end, 2); \
        dest->data[dest->count++] = value; \
        return dest; \
    } \
    if (end > dest->capacity) { \
        uintptr_t offset = (uintptr_t)src - (uintptr_t)dest->data; \
        size_t cap = (size_t)dest->capacity * sizeof(T); \
        int64_t size = incremental ? dest->capacity : end; \
        while (size < end) size = 2 * (size + 1); \
        ENSURE(dest, size > MAX ? MAX : (int32_t)size, incremental ? 1 : 2); \
        if (offset < cap) src = dest->data + offset / sizeof(T); \
    } \
    T *out = dest->data + at; \
    /* Contiguous copy */ \
    if (ds == 1 && ss == 1) { \
        memmove(out, src, (size_t)n * sizeof(T)); \
    /* Disjoint step ranges */ \
    } else if ((uintptr_t)src >= (uintptr_t)(dest->data + end) || \
               (uintptr_t)out > (uintptr_t)(src + (n - 1) * ss)) { \
        if (step > 1 && end > dest->count) SETCOUNT(dest, end); \
        if (ds < 0) out = dest->data + end - 1; \
        for (int64_t i = 0; i < n; i++) out[i * ds] = src[i * ss]; \
    /* Overlapping step ranges */ \
    } else { \
        if (out != src || step != ss) { \
            /* Split at crossing point by copying left forward and right back*/ \
            int spread = step > ss; \
            uintptr_t d = (uintptr_t)out, s = (uintptr_t)src; \
            int32_t k = spread ? blit_split(d, s, (step - ss) * (int64_t)sizeof(T), n) \
                               : blit_split(s, d, (ss - step) * (int64_t)sizeof(T), n); \
            for (int64_t i = spread ? 0 : k; i < (spread ? k : n); i++) out[i * step] = src[i * ss]; \
            for (int64_t i = spread ? n : k; i-- > (spread ? k : 0);) out[i * step] = src[i * ss]; \
        } \
        /* Restore negative step by reversing in place */ \
        if (ds < 0) for (int64_t i = 0, j = end - at - 1; i < j; i += step, j -= step) { \
            T tmp = out[i]; out[i] = out[j]; out[j] = tmp; \
        } \
        /* Read source before filling gaps (to avoid aliasing problem) */ \
        if (step > 1) for (int64_t j = end - 1; j > dest->count; j -= step) \
            for (int64_t i = j - 1; i > j - step && i >= dest->count; i--) dest->data[i] = ZERO; \
    } \
    if (end > dest->count) dest->count = end; \
    return dest; \
}

#define JANET_DEFINE_BLIT(NAME, DEST, GETDEST, VIEW, GETVIEW, FIELD, BLIT, ERROR, SOURCES, FILL) \
    JANET_CORE_FN(cfun_##NAME##_blit, \
                  "(" #NAME "/blit dest src &opt dest-start src-start src-end dest-step src-step)", \
                  "Overwrite `dest` with `src` (" SOURCES ") and return `dest`. \n\n" \
                  "Optional indices indicate which part of `src` to copy into which part of `dest`, if negative they index from the end. " \
                  "Optional steps (default 1) for `src` and `dest` let you e.g. take every 2nd value " \
                  "from `src` and write them in every 3rd position of `dest`. If negative, steps start at " \
                  "the end of their range. Indices skipped past `dest`'s original length filled with " FILL ".") { \
        janet_arity(argc, 2, 7); \
        DEST *dest = GETDEST(argv, 0); \
        VIEW src = GETVIEW(argv, 1); \
        int32_t at = 0, start = 0, end = src.len; \
        if (argc > 2 && !janet_checktype(argv[2], JANET_NIL)) at = janet_gethalfrange(argv, 2, dest->count, "dest-start"); \
        if (argc > 3 && !janet_checktype(argv[3], JANET_NIL)) start = janet_gethalfrange(argv, 3, src.len, "src-start"); \
        if (argc > 4 && !janet_checktype(argv[4], JANET_NIL)) end = janet_gethalfrange(argv, 4, src.len, "src-end"); \
        int64_t ds = janet_optinteger(argv, argc, 5, 1); \
        int64_t ss = janet_optinteger(argv, argc, 6, 1); \
        if (!ds || !ss) janet_panic("blit step must be nonzero"); \
        if (end <= start) return argv[0]; \
        int64_t step = ss < 0 ? -ss : ss; \
        int32_t n = step == 1 ? end - start : 1 + (int32_t)((end - start - 1) / step); \
        /* Normalize to a positive step by reversing both */ \
        if (ss < 0) { ds = -ds; start = end - 1 - (int32_t)((n - 1) * step); } \
        BLIT(dest, at, src.FIELD, start, n, ds, step, ERROR, 0); \
        return argv[0]; \
    }

JanetRange janet_slice_range(int32_t argc, const Janet *argv, int32_t length);

#define JANET_SLICE(argc, argv, view, field, result) do { \
    JanetRange range_ = janet_slice_range(argc, argv, (view).len); \
    if (range_.start) (view).field += range_.start; \
    (view).len = range_.end - range_.start; \
    result; \
} while (0)

#define JANET_DEFINE_SLICE(name, arg, doc, viewtype, getview, field, result) \
    JANET_CORE_FN(cfun_##name##_slice, "(" #name "/slice " #arg " &opt start end)", doc) { \
        viewtype view = getview(argv, 0); \
        JANET_SLICE(argc, argv, view, field, result); \
    }

int32_t janet_array_calchash(const Janet *array, int32_t len);

int32_t janet_kv_calchash(const JanetKV *kvs, int32_t len);

int32_t janet_string_calchash(const uint8_t *str, int32_t len);

int32_t janet_tablen(int32_t n);

int32_t janet_dict_capacity(int32_t count);

JanetBuffer *janet_scratch_begin(int32_t *start);
Janet janet_scratch_end(int32_t start, JanetType type);
void janet_scratch_drop(int32_t start);

void safe_memcpy(void *dest, const void *src, size_t len);

void janet_buffer_push_types(JanetBuffer *buffer, int types);

const JanetKV *janet_dict_find_deep(const JanetKV *buckets, int32_t cap, Janet key);

const JanetKV *janet_dict_find(const JanetKV *buckets, int32_t cap, Janet key);

void janet_memempty(JanetKV *mem, int32_t count);

void *janet_memalloc_empty(int32_t count);

JanetTable *janet_get_core_table(const char *name);

void janet_def_addflags(JanetFuncDef *def);

void janet_buffer_dtostr(JanetBuffer *buffer, double x);

const char *janet_strerror(int e);

const void *janet_strbinsearch(
    const void *tab,
    size_t tabcount,
    size_t itemsize,
    const uint8_t *key);

void janet_buffer_format(
    JanetBuffer *b,
    const char *strfrmt,
    int32_t argstart,
    int32_t argc,
    Janet *argv);

Janet janet_next_impl(Janet ds, Janet key, int is_interpreter);

JanetBinding janet_binding_from_entry(Janet entry);

JanetByteView janet_text_substitution(
    Janet *subst,
    const uint8_t *bytes,
    uint32_t len,
    JanetArray *extra_args);

Janet janet_join_bytes(int32_t count, const Janet *items,
                       const JanetByteView *sep, JanetType type);

const JanetKV *janet_dict_find_keyword(
    const JanetKV *buckets,
    int32_t cap,
    const uint8_t *cstr,
    int32_t cstr_len);

Janet janet_table_get_keyword(JanetTable *t, const char *keyword);

/* Registry functions */
void janet_registry_put(
    JanetCFunction key,
    const char *name,
    const char *name_prefix,
    const char *source_file,
    int32_t source_line);
JanetCFunRegistry *janet_registry_get(JanetCFunction key);

/* Inside the janet core, defining globals is different
 * at bootstrap time and normal runtime */
#ifdef JANET_BOOTSTRAP
#define JANET_CORE_REG JANET_REG
#define JANET_CORE_FN JANET_FN
#define JANET_CORE_DEF JANET_DEF
#define janet_core_def_sm janet_def_sm
#define janet_core_cfuns_ext janet_cfuns_ext
#else
#define JANET_CORE_REG JANET_REG_S
#define JANET_CORE_FN JANET_FN_S
#define JANET_CORE_DEF(ENV, NAME, X, DOC) janet_core_def_sm(ENV, NAME, X, DOC, NULL, 0)
void janet_core_def_sm(JanetTable *env, const char *name, Janet x, const void *p, const void *sf, int32_t sl);
void janet_core_cfuns_ext(JanetTable *env, const char *regprefix, const JanetRegExt *cfuns);
#endif

/* Clock gettime */
#ifdef JANET_GETTIME
enum JanetTimeSource {
    JANET_TIME_REALTIME,
    JANET_TIME_MONOTONIC,
    JANET_TIME_CPUTIME
};
int janet_gettime(struct timespec *spec, enum JanetTimeSource source);
#endif

#ifdef JANET_64
#define DICT_MAX INT32_MAX
#else
#define DICT_MAX (int32_t) ((SIZE_MAX / (sizeof(JanetKV))) - sizeof(JanetStructHead))
#endif

#ifdef JANET_BOOTSTRAP
extern int64_t total_instruction_count;
extern int64_t total_optimize_fixpoint_loops;
extern int64_t total_funcdefs_optimized;
#endif

/* strdup */
#ifdef JANET_WINDOWS
#define strdup(x) _strdup(x)
#endif

/* Safely allocate arrays */
void *array_allocate(size_t element_size, int32_t count);

/* Use LoadLibrary on windows or dlopen on posix to load dynamic libraries
 * with native code. */
#if defined(JANET_NO_DYNAMIC_MODULES)
typedef int Clib;
#define load_clib(name) ((void) name, 0)
#define symbol_clib(lib, sym) ((void) lib, (void) sym, NULL)
const char *error_clib(void);
#define free_clib(c) ((void) (c), 0)
#elif defined(JANET_WINDOWS)
#include <windows.h>
typedef HINSTANCE Clib;
void *symbol_clib(Clib clib, const char *sym);
void free_clib(Clib clib);
Clib load_clib(const char *name);
char *error_clib(void);
#else
#include <dlfcn.h>
typedef void *Clib;
#define load_clib(name) dlopen((name), RTLD_NOW)
#define free_clib(lib) dlclose((lib))
#define symbol_clib(lib, sym) dlsym((lib), (sym))
#define error_clib dlerror
#endif
char *get_processed_name(const char *name);

#ifdef JANET_PLAN9
#define RETRY_EINTR(RC, CALL) (RC) = CALL;
#else
#define RETRY_EINTR(RC, CALL) do { (RC) = CALL; } while((RC) < 0 && errno == EINTR)
#endif

#ifdef JANET_EV
#ifdef JANET_WINDOWS
#include <winsock2.h>
#include <windows.h>
#include <io.h>
typedef struct {
    union {
        OVERLAPPED overlapped;
        WSAOVERLAPPED wsaoverlapped;
    } as;
    uint32_t bytes_transfered;
} JanetOverlapped;
#endif
#endif

/* Initialize builtin libraries */
void janet_lib_io(JanetTable *env);
void janet_lib_math(JanetTable *env);
void janet_lib_array(JanetTable *env);
void janet_lib_tuple(JanetTable *env);
void janet_lib_buffer(JanetTable *env);
void janet_lib_table(JanetTable *env);
void janet_lib_struct(JanetTable *env);
void janet_lib_fiber(JanetTable *env);
void janet_lib_os(JanetTable *env);
void janet_lib_string(JanetTable *env);
void janet_lib_marsh(JanetTable *env);
void janet_lib_parse(JanetTable *env);
#ifdef JANET_ASSEMBLER
void janet_lib_asm(JanetTable *env);
#endif
void janet_lib_compile(JanetTable *env);
void janet_lib_debug(JanetTable *env);
#ifdef JANET_PEG
void janet_lib_peg(JanetTable *env);
#endif
#ifdef JANET_INT_TYPES
void janet_lib_inttypes(JanetTable *env);
#endif
#ifdef JANET_NET
void janet_lib_net(JanetTable *env);
extern const JanetAbstractType janet_address_type;
#endif
#ifdef JANET_EV
void janet_lib_ev(JanetTable *env);
void janet_ev_mark(void);
void janet_async_start_fiber(JanetFiber *fiber, JanetStream *stream, JanetAsyncMode mode, JanetEVCallback callback, void *state);
int janet_make_pipe(JanetHandle handles[2], int mode);
#ifdef JANET_FILEWATCH
void janet_lib_filewatch(JanetTable *env);
#endif
#endif
#ifdef JANET_FFI
void janet_lib_ffi(JanetTable *env);
#endif

#endif
