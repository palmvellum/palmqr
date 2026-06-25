/*
 * palmqr_compat.h — Palm OS / prc-tools build shim.
 *
 * The vendored qrcodegen.h pulls in <stdbool.h>, whose gcc-2.95 version
 * declares `true`/`false` as enumerators. The Palm OS SDK (PalmTypes.h,
 * via PalmOS.h) already declares the same two names as an anonymous enum,
 * so including both gives "conflicting types for `false'/`true'".
 *
 * Force-included before everything (see Makefile -include): pull in the
 * Palm types first, then neutralise <stdbool.h> and supply `bool`.
 */
#ifndef PALMQR_COMPAT_H
#define PALMQR_COMPAT_H

#include <PalmOS.h>          /* defines true/false (enum) and Boolean */

#ifndef __STDBOOL_H__
#define __STDBOOL_H__ 1      /* make a later <stdbool.h> a no-op */
typedef Boolean bool;        /* qrcodegen uses `bool` */
#define __bool_true_false_are_defined 1
#endif

#endif /* PALMQR_COMPAT_H */
