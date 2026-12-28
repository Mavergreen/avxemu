.text
.p2align 4
.globl _run_site
_run_site:
    movl %edi, %esi
    /* Keep the site at run_site + 2 without a second function symbol. */
    tzcntl %esi, %eax
    ret
