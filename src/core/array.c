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

#ifndef JANET_AMALG
#include "features.h"
#include <janet.h>
#include "gc.h"
#include "util.h"
#include "state.h"
#endif

#include <string.h>

#ifdef JANET_64
#define MAX_ARRAY_CAPACITY INT32_MAX
#else
#define MAX_ARRAY_CAPACITY ((int32_t) (SIZE_MAX / sizeof(Janet)))
#endif

static void janet_array_impl(JanetArray *array, int32_t capacity) {
    Janet *data = NULL;
    if (capacity > 0) {
        janet_vm.next_collection += capacity * sizeof(Janet);
        data = (Janet *) array_allocate(sizeof(Janet), capacity);
        if (NULL == data) {
            JANET_OUT_OF_MEMORY;
        }
    }
    array->count = 0;
    array->capacity = capacity;
    array->data = data;
}

/* Creates a new array */
JanetArray *janet_array(int32_t capacity) {
    JanetArray *array = janet_gcalloc(JANET_MEMORY_ARRAY, sizeof(JanetArray));
    janet_array_impl(array, capacity);
    return array;
}

/* Creates a new array with weak references */
JanetArray *janet_array_weak(int32_t capacity) {
    JanetArray *array = janet_gcalloc(JANET_MEMORY_ARRAY_WEAK, sizeof(JanetArray));
    janet_array_impl(array, capacity);
    return array;
}

/* Creates a new array from n elements. */
JanetArray *janet_array_n(const Janet *elements, int32_t n) {
    JanetArray *array = janet_gcalloc(JANET_MEMORY_ARRAY, sizeof(JanetArray));
    array->capacity = n;
    array->count = n;
    array->data = array_allocate(sizeof(Janet), (size_t) n);
    if (!array->data) {
        JANET_OUT_OF_MEMORY;
    }
    safe_memcpy(array->data, elements, (size_t)n * sizeof(Janet));
    return array;
}

/* Ensure the array has enough capacity for elements */
void janet_array_ensure(JanetArray *array, int32_t capacity, int32_t growth) {
    Janet *newData;
    Janet *old = array->data;
    if (capacity <= array->capacity) return;
    int64_t new_capacity = ((int64_t) capacity) * growth;
    if (new_capacity > MAX_ARRAY_CAPACITY) new_capacity = MAX_ARRAY_CAPACITY;
    capacity = (int32_t) new_capacity;
    newData = janet_realloc(old, capacity * sizeof(Janet));
    if (NULL == newData) {
        JANET_OUT_OF_MEMORY;
    }
    janet_vm.next_collection += (capacity - array->capacity) * sizeof(Janet);
    array->data = newData;
    array->capacity = capacity;
}

/* Set the count of an array. Extend with nil if needed. */
void janet_array_setcount(JanetArray *array, int32_t count) {
    if (count < 0)
        return;
    if (count > array->count) {
        int32_t i;
        janet_array_ensure(array, count, 1);
        for (i = array->count; i < count; i++) {
            array->data[i] = janet_wrap_nil();
        }
    }
    array->count = count;
}

JANET_DEFINE_STORAGE_BLIT(array_blit, JanetArray, Janet, janet_array_ensure,
                          janet_array_setcount, janet_wrap_nil(),
                          MAX_ARRAY_CAPACITY)

/* Push a value to the top of the array */
void janet_array_push(JanetArray *array, Janet x) {
    array_blit(array, array->count, &x, 0, 1, 1, 1, "array overflow", 0);
}

/* Pop a value from the top of the array */
Janet janet_array_pop(JanetArray *array) {
    if (array->count) {
        return array->data[--array->count];
    } else {
        return janet_wrap_nil();
    }
}

/* Look at the last value in the array */
Janet janet_array_peek(JanetArray *array) {
    if (array->count) {
        return array->data[array->count - 1];
    } else {
        return janet_wrap_nil();
    }
}

JANET_DEFINE_BLIT(array, JanetArray, janet_getarray, JanetView, janet_getindexed, items, array_blit, "array blit out of range", "array or tuple", "nil")

/* C Functions */

JANET_CORE_FN(cfun_array_new,
              "(array/new capacity)",
              "Creates and returns a new empty array with a pre-allocated "
              "capacity. The same as `array` but can be more efficient if "
              "the maximum size is known.") {
    janet_fixarity(argc, 1);
    int32_t cap = janet_getinteger(argv, 0);
    JanetArray *array = janet_array(cap);
    return janet_wrap_array(array);
}

JANET_CORE_FN(cfun_array_weak,
              "(array/weak capacity)",
              "Creates and returns a new empty array with a pre-allocated "
              "capacity and support for weak references. Similar to "
              "`array/new`.") {
    janet_fixarity(argc, 1);
    int32_t cap = janet_getinteger(argv, 0);
    JanetArray *array = janet_array_weak(cap);
    return janet_wrap_array(array);
}

JANET_CORE_FN(cfun_array_new_filled,
              "(array/new-filled n &opt val)",
              "Creates and returns a new array of `n` values, all set to "
              "`val`, which defaults to nil.") {
    janet_arity(argc, 1, 2);
    int32_t count = janet_getnat(argv, 0);
    Janet x = (argc == 2) ? argv[1] : janet_wrap_nil();
    JanetArray *array = janet_array(count);
    for (int32_t i = 0; i < count; i++) {
        array->data[i] = x;
    }
    array->count = count;
    return janet_wrap_array(array);
}

JANET_CORE_FN(cfun_array_fill,
              "(array/fill arr &opt val)",
              "Replace all values of an array `arr` with `val` "
              "(defaulting to nil) without changing the length of `arr`. "
              "Returns `arr`.") {
    janet_arity(argc, 1, 2);
    JanetArray *array = janet_getarray(argv, 0);
    Janet x = (argc == 2) ? argv[1] : janet_wrap_nil();
    for (int32_t i = 0; i < array->count; i++) {
        array->data[i] = x;
    }
    return argv[0];
}

JANET_CORE_FN(cfun_array_pop,
              "(array/pop arr)",
              "Remove and return the last value of an array `arr`. If "
              "`arr` is empty, returns nil. Modifies `arr`.") {
    janet_fixarity(argc, 1);
    JanetArray *array = janet_getarray(argv, 0);
    return janet_array_pop(array);
}

JANET_CORE_FN(cfun_array_peek,
              "(array/peek arr)",
              "Returns the last value of an array `arr`. Does not modify "
              "`arr`.") {
    janet_fixarity(argc, 1);
    JanetArray *array = janet_getarray(argv, 0);
    return janet_array_peek(array);
}

JANET_CORE_FN(cfun_array_push,
              "(array/push arr & xs)",
              "Push all the values of `xs` to the end of an array `arr`. "
              "Returns `arr`.") {
    janet_arity(argc, 1, -1);
    JanetArray *array = janet_getarray(argv, 0);
    if (MAX_ARRAY_CAPACITY - argc + 1 <= array->count) {
        janet_panic("array overflow");
    }
    array_blit(array, array->count, argv, 1, argc - 1, 1, 1, "array overflow", 0);
    return argv[0];
}

JANET_CORE_FN(cfun_array_ensure,
              "(array/ensure arr capacity growth)",
              "Ensures that the memory backing the array `arr` is large "
              "enough for `capacity` items at the given rate `growth`. "
              "`capacity` and `growth` must be integers. If the backing "
              "capacity is already enough, then there is no change. "
              "Otherwise, the backing memory will be reallocated so that "
              "there is enough space. Returns `arr`.") {
    janet_fixarity(argc, 3);
    JanetArray *array = janet_getarray(argv, 0);
    int32_t newcount = janet_getinteger(argv, 1);
    int32_t growth = janet_getinteger(argv, 2);
    if (newcount < 1) janet_panic("expected positive integer");
    if (growth < 1) janet_panic("expected positive integer for growth");
    janet_array_ensure(array, newcount, growth);
    return argv[0];
}

JANET_DEFINE_SLICE(array, ind,
                   "Same as `tuple/slice`, but returns an array.",
                   JanetView, janet_getindexed, items,
                   return janet_wrap_array(janet_array_n(view.items, view.len)))

static Janet array_concat(int32_t argc, Janet *argv, int strict) {
    janet_arity(argc, 1, -1);
    JanetArray *array = janet_getarray(argv, 0);
    for (int32_t i = 1; i < argc; i++) {
        int32_t len;
        const Janet *vals;
        if (janet_indexed_view(argv[i], &vals, &len)) {
            array_blit(array, array->count, vals, 0, len, 1, 1, "array overflow", 1);
        } else if (strict) {
            janet_panicf("expected indexed type for argument %d, got %v", i, argv[i]);
        } else {
            janet_array_push(array, argv[i]);
        }
    }
    return argv[0];
}

JANET_CORE_FN(cfun_array_concat,
              "(array/concat arr & parts)",
              "Concatenates `parts`, a variable number of arrays and "
              "tuples, into the first argument `arr` which must be an "
              "array. If any of `parts` are arrays or tuples, their values "
              "are inserted into `arr`. Otherwise, each value in `parts` "
              "will be appended to `arr` in order. Returns `arr`.") {
    return array_concat(argc, argv, 0);
}

JANET_CORE_FN(cfun_array_join,
              "(array/join arr & parts)",
              "Join `parts`, a variable number of arrays and tuples, into "
              "the first argument `arr` which must be an array. Returns "
              "`arr`.") {
    return array_concat(argc, argv, 1);
}

JANET_CORE_FN(cfun_array_insert,
              "(array/insert arr at & xs)",
              "Insert all `xs` into array `arr` at index `at`. `at` can be "
              "an integer between 0 and the length of `arr`. If `at` is "
              "negative, will index backwards from the end of `arr`, "
              "inserting after the index such that inserting at -1 appends "
              "to `arr`. Returns `arr`.") {
    janet_arity(argc, 2, -1);
    JanetArray *array = janet_getarray(argv, 0);
    int32_t at = janet_getinteger(argv, 1);
    if (at < 0) {
        at = array->count + at + 1;
    }
    if (at < 0 || at > array->count)
        janet_panicf("insertion index %d out of range [0,%d]", at, array->count);
    if (argc > 2) {
        if (argc - 2 > MAX_ARRAY_CAPACITY - array->count) janet_panic("array overflow");
        array_blit(array, at + (argc - 2), array->data, at, array->count - at, 1, 1, "array overflow", 0);
        array_blit(array, at, argv, 2, argc - 2, 1, 1, "array overflow", 0);
    }
    return argv[0];
}

JANET_CORE_FN(cfun_array_remove,
              "(array/remove arr at &opt n)",
              "Remove up to `n` values starting at index `at` in array "
              "`arr`. `at` can index from the end of the array with a "
              "negative index, and `n` must be a non-negative integer. "
              "By default `n` is 1. Returns `arr`.") {
    janet_arity(argc, 2, 3);
    JanetArray *array = janet_getarray(argv, 0);
    int32_t at = janet_getinteger(argv, 1);
    int32_t n = 1;
    if (at < 0) {
        at = array->count + at;
    }
    if (at < 0 || at > array->count)
        janet_panicf("removal index %d out of range [0,%d]", at, array->count);
    if (argc == 3) {
        n = janet_getinteger(argv, 2);
        if (n < 0)
            janet_panicf("expected non-negative integer for argument n, got %v", argv[2]);
    }
    if (n > array->count - at) {
        n = array->count - at;
    }
    array_blit(array, at, array->data, at + n, array->count - at - n, 1, 1, "array overflow", 0);
    array->count -= n;
    return argv[0];
}

JANET_CORE_FN(cfun_array_trim,
              "(array/trim arr)",
              "Set the backing capacity of an array `arr` to its current "
              "length. Returns `arr`.") {
    janet_fixarity(argc, 1);
    JanetArray *array = janet_getarray(argv, 0);
    if (array->count) {
        if (array->count < array->capacity) {
            Janet *newData = janet_realloc(array->data, array->count * sizeof(Janet));
            if (NULL == newData) {
                JANET_OUT_OF_MEMORY;
            }
            array->data = newData;
            array->capacity = array->count;
        }
    } else {
        array->capacity = 0;
        janet_free(array->data);
        array->data = NULL;
    }
    return argv[0];
}

JANET_CORE_FN(cfun_array_clear,
              "(array/clear arr)",
              "Empties an array `arr`, setting its count to 0 but does not "
              "free the backing capacity. Returns `arr`.") {
    janet_fixarity(argc, 1);
    JanetArray *array = janet_getarray(argv, 0);
    array->count = 0;
    return argv[0];
}

/* Load the array module */
void janet_lib_array(JanetTable *env) {
    JanetRegExt array_cfuns[] = {
        JANET_CORE_REG("array/new", cfun_array_new),
        JANET_CORE_REG("array/weak", cfun_array_weak),
        JANET_CORE_REG("array/new-filled", cfun_array_new_filled),
        JANET_CORE_REG("array/fill", cfun_array_fill),
        JANET_CORE_REG("array/pop", cfun_array_pop),
        JANET_CORE_REG("array/peek", cfun_array_peek),
        JANET_CORE_REG("array/push", cfun_array_push),
        JANET_CORE_REG("array/ensure", cfun_array_ensure),
        JANET_CORE_REG("array/slice", cfun_array_slice),
        JANET_CORE_REG("array/concat", cfun_array_concat),
        JANET_CORE_REG("array/insert", cfun_array_insert),
        JANET_CORE_REG("array/remove", cfun_array_remove),
        JANET_CORE_REG("array/trim", cfun_array_trim),
        JANET_CORE_REG("array/clear", cfun_array_clear),
        JANET_CORE_REG("array/join", cfun_array_join),
        JANET_CORE_REG("array/blit", cfun_array_blit),
        JANET_REG_END
    };
    janet_core_cfuns_ext(env, NULL, array_cfuns);
}
