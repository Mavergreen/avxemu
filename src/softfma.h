#ifndef AVXEMU_SOFTFMA_H
#define AVXEMU_SOFTFMA_H

#include <stdint.h>
#include "vexops.h"

/* IEEE half -> float (exact; no rounding needed). For F16C VCVTPH2PS. */
float half_to_float(uint16_t h);

/*
 * FMA executor: out = fma-variant(a, b, c) per element.
 * `type` is FT_SS/FT_SD/FT_PS/FT_PD. For scalar types the upper lanes follow
 * Intel's rule (preserve c's upper bits, zero bits 255:128). The standalone Darwin build maps
 * fma() to Recaulk's software routine and leaves fmaf() with libm.
 */
int fma_exec(vex_op op, int type,
             const ymm256 *a, const ymm256 *b, const ymm256 *c, ymm256 *out);

#endif /* AVXEMU_SOFTFMA_H */
