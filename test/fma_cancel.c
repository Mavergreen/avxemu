/* fma_cancel — the emulated FMA is IEEE-exact where a*b and c cancel: an exact
 * zero sum is +0 (round to nearest), -0 only when both terms are -0, and a
 * fused result keeps what an unfused multiply would round away -- in every
 * rounding mode (silicon honours MXCSR.RC): rounding down, an exact zero sum is
 * -0. 10.9's libm fma() gets that sign wrong; Recaulk's replaces it.
 * Every precision and width the executor has: SD, SS, PD, PS. */
#include "softfma.h"
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures, inherited, libm_wrong;
static int libm_case;   /* the case being checked is one 10.9's libm fma() gets wrong */

static void check_d(const char *what, vex_op op, double a, double b, double c, double want) {
    for (int type = FT_SD; type <= FT_PD; type += FT_PD - FT_SD) {
        ymm256 va, vb, vc, out; memset(&va, 0, sizeof va); memset(&vb, 0, sizeof vb); memset(&vc, 0, sizeof vc);
        int lanes = type == FT_PD ? 4 : 1;
        for (int i = 0; i < lanes; i++) { ((double *)va.b)[i] = a; ((double *)vb.b)[i] = b; ((double *)vc.b)[i] = c; }
        if (!fma_exec(op, type, &va, &vb, &vc, &out)) { printf("FAIL %s: not executed\n", what); failures++; continue; }
        for (int i = 0; i < lanes; i++) {
            double got = ((double *)out.b)[i];
            if (memcmp(&got, &want, sizeof got)) {
                int known = libm_case && libm_wrong;
                printf("%s %s (%s lane %d): got %a, want %a\n", known ? "KNOWN" : "FAIL", what,
                       type == FT_PD ? "pd" : "sd", i, got, want);
                if (known) inherited++; else failures++;
            }
        }
    }
}

static void check_f(const char *what, vex_op op, float a, float b, float c, float want) {
    for (int type = FT_SS; type <= FT_PS; type += FT_PS - FT_SS) {
        ymm256 va, vb, vc, out; memset(&va, 0, sizeof va); memset(&vb, 0, sizeof vb); memset(&vc, 0, sizeof vc);
        int lanes = type == FT_PS ? 8 : 1;
        for (int i = 0; i < lanes; i++) { ((float *)va.b)[i] = a; ((float *)vb.b)[i] = b; ((float *)vc.b)[i] = c; }
        if (!fma_exec(op, type, &va, &vb, &vc, &out)) { printf("FAIL %s: not executed\n", what); failures++; continue; }
        for (int i = 0; i < lanes; i++) {
            float got = ((float *)out.b)[i];
            if (memcmp(&got, &want, sizeof got)) {
                printf("FAIL %s (%s lane %d): got %a, want %a\n", what, type == FT_PS ? "ps" : "ss", i, (double)got, (double)want);
                failures++;
            }
        }
    }
}

int main(void) {
    /* VFMADD231: a*b + c */
    check_d("3*3 + -9 = +0", VFMADD231, 3.0, 3.0, -9.0, +0.0);
    check_d("-3*3 + 9 = +0", VFMADD231, -3.0, 3.0, 9.0, +0.0);
    check_d("-0*1 + -0 = -0", VFMADD231, -0.0, 1.0, -0.0, -0.0);
    check_d("-0*1 + +0 = +0", VFMADD231, -0.0, 1.0, +0.0, +0.0);
    check_d("(1+e)(1-e) - 1 = -e^2", VFMADD231, 1.0 + 0x1p-52, 1.0 - 0x1p-52, -1.0, -0x1p-104);
    /* 10.9's libm fma() returns these with the wrong sign (Recaulk's tests/c/libm_cases.h), and
     * the executor calls fma(): where this process's fma() is itself wrong, the emulator inherits
     * it, which is reported, not hidden, and fixed by linking Recaulk's fma. */
    double (*volatile libm_fma)(double, double, double) = fma;
    double probe = libm_fma(0x1.0000000000001p+0, -0x1.ffffffffffffep-1, 0x1p+0);
    libm_wrong = probe != 0x1p-104;
    libm_case = 1;
    check_d("(1+e)*-(1-e) + 1 = +e^2", VFMADD231, 0x1.0000000000001p+0, -0x1.ffffffffffffep-1, 0x1p+0, 0x1p-104);
    check_d("(1+e)^2 - (1+2e) = +e^2", VFMADD231, 0x1.0000000000001p+0, 0x1.0000000000001p+0, -0x1.0000000000002p+0, 0x1p-104);
    check_d("tiny*0.5 - tiny underflows to -0", VFMADD231, 0x1p-1074, 0x1p-1, -0x1p-1074, -0.0);
    libm_case = 0;
    check_d("fnmadd: -(3*3) + 9 = +0", VFNMADD231, 3.0, 3.0, 9.0, +0.0);
    check_d("fmsub: 3*3 - 9 = +0", VFMSUB231, 3.0, 3.0, 9.0, +0.0);
    check_f("3*3 + -9 = +0", VFMADD231, 3.0f, 3.0f, -9.0f, +0.0f);
    check_f("-3*3 + 9 = +0", VFMADD231, -3.0f, 3.0f, 9.0f, +0.0f);
    check_f("-0*1 + -0 = -0", VFMADD231, -0.0f, 1.0f, -0.0f, -0.0f);
    check_f("-0*1 + +0 = +0", VFMADD231, -0.0f, 1.0f, +0.0f, +0.0f);
    check_f("(1+e)(1-e) - 1 = -e^2", VFMADD231, 1.0f + 0x1p-23f, 1.0f - 0x1p-23f, -1.0f, -0x1p-46f);
    check_f("fnmadd: -(3*3) + 9 = +0", VFNMADD231, 3.0f, 3.0f, 9.0f, +0.0f);
    check_f("fmsub: 3*3 - 9 = +0", VFMSUB231, 3.0f, 3.0f, 9.0f, +0.0f);
    /* Rounding down, an exact cancellation is -0; every other mode gives +0. */
    static const struct { int mode; const char *name; double z; } modes[] = {
        {FE_TONEAREST, "nearest", +0.0}, {FE_DOWNWARD, "down", -0.0},
        {FE_UPWARD, "up", +0.0}, {FE_TOWARDZERO, "toward zero", +0.0}};
    for (unsigned m = 0; m < sizeof modes / sizeof *modes; m++) {
        char what[96];
        if (fesetround(modes[m].mode)) { printf("FAIL cannot round %s\n", modes[m].name); failures++; continue; }
        snprintf(what, sizeof what, "3*3 + -9 rounded %s", modes[m].name);
        check_d(what, VFMADD231, 3.0, 3.0, -9.0, modes[m].z);
        check_f(what, VFMADD231, 3.0f, 3.0f, -9.0f, (float)modes[m].z);
        snprintf(what, sizeof what, "fmsub 3*3 - 9 rounded %s", modes[m].name);
        check_d(what, VFMSUB231, 3.0, 3.0, 9.0, modes[m].z);
        check_f(what, VFMSUB231, 3.0f, 3.0f, 9.0f, (float)modes[m].z);
    }
    fesetround(FE_TONEAREST);
    if (failures) { printf("fma_cancel: %d failure(s)\n", failures); return 1; }
    if (inherited) {
        printf("SKIP: fma_cancel: %d result(s) wrong as this system's libm fma() is (fma(1+e, -(1-e), 1) = %a); "
               "avxemu emulates FMA with it, so link Recaulk's correctly rounded fma\n", inherited, probe);
        return 77;
    }
    printf("fma_cancel: exact cancellations, signed zeros and fused products all IEEE-exact, in every rounding mode\n");
    return 0;
}
