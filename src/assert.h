/*
 * assert.h shim for prc-tools (gcc 2.95 for Palm OS ships no <assert.h>).
 * Found via -Isrc. We build with -DNDEBUG, so assert() is a no-op anyway.
 */
#ifndef PALMQR_ASSERT_H
#define PALMQR_ASSERT_H
#define assert(expr) ((void)0)
#endif
