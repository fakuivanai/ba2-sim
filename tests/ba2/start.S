    .abi 3
    .section .text.start,"ax"
    .global _start
    .type _start,@function

_start:
    b.jal main
    b.nop 1
1:
    b.j 1b
    .size _start,.-_start
