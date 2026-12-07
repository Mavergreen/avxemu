/* Code in a second executable segment, as Claude Code 2.1.339 lays itself out:
 * __TEXT.1 holds a __text of its own, with a declared jump table in it. */
.section __TEXT.1,__text,regular,pure_instructions
.globl _split_probe
.p2align 4
_split_probe:
    leal 7(%rdi), %eax
    ret
.globl _split_table
.p2align 4
_split_table:
    leaq L_split_jt(%rip), %rax
    ret
    .p2align 2
    .data_region jt32
L_split_jt:
    .long _split_probe - L_split_jt
    .long _split_after - L_split_jt
    .end_data_region
.globl _split_after
.p2align 4
_split_after:
    ret
.subsections_via_symbols
