/* Test input for the offline readers only. Never executed. */
.text
.globl _too_many
_too_many:
.rept 257
    lzcntq %rax, %rax
.endr
    ret
#ifndef ONLY_REJECTED
.globl _first
_first:
    vpxor %ymm0, %ymm0, %ymm0
    lzcntq %rax, %rax
    ret
.section __TEXT.1,__text,regular,pure_instructions
.globl _second
_second:
    vpcmpeqd %ymm1, %ymm1, %ymm1
    tzcntq %rax, %rax
    vpxor %ymm2, %ymm2, %ymm2
#endif
.subsections_via_symbols
