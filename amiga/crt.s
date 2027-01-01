| Startup for every program of ADF Manager. The first thing in the file, so also where another part of it enters after LoadSeg.
    .text
    .globl _start
    .extern rt_main
_start:
    movem.l %d2-%d7/%a2-%a6,-(%sp)
    move.l  %d0,-(%sp)              | length of the arguments, or 'ADFM' when called by another part
    move.l  %a0,-(%sp)              | arguments, or the call
    jsr     rt_main
    addq.l  #8,%sp
    movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts
| void rt_onstack(void (*f)(void), struct StackSwapStruct *s): runs f on another stack
    .globl rt_onstack
rt_onstack:
    movem.l %a2-%a3/%a6,-(%sp)
    move.l  16(%sp),%a2
    move.l  20(%sp),%a3
    move.l  SysBase,%a6
    move.l  %a3,%a0
    jsr     -732(%a6)
    jsr     (%a2)
    move.l  SysBase,%a6
    move.l  %a3,%a0
    jsr     -732(%a6)
    movem.l (%sp)+,%a2-%a3/%a6
    rts
