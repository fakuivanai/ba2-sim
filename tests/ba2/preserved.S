    .abi 3
    .section .text
    .global check_preserved
    .type check_preserved, @function

check_preserved:
    b.addi r1, r1, -32
    b.sw 28(r1), r9
    b.sw 24(r1), r10
    b.sw 20(r1), r11
    b.sw 16(r1), r12
    b.sw 12(r1), r13
    b.sw 8(r1), r14
    b.sw 4(r1), r15
    b.ori r10, r0, 10
    b.ori r11, r0, 11
    b.ori r12, r0, 12
    b.ori r13, r0, 13
    b.ori r14, r0, 14
    b.ori r15, r0, 15
    b.jal abi_preserve_target
    b.sfeqi r3, 318
    b.bnf 1f
    b.sfeqi r10, 10
    b.bnf 1f
    b.sfeqi r11, 11
    b.bnf 1f
    b.sfeqi r12, 12
    b.bnf 1f
    b.sfeqi r13, 13
    b.bnf 1f
    b.sfeqi r14, 14
    b.bnf 1f
    b.sfeqi r15, 15
    b.bnf 1f
    b.movi r3, 0
    b.j 2f
1:
    b.ori r3, r0, 41
2:
    b.lwz r15, 4(r1)
    b.lwz r14, 8(r1)
    b.lwz r13, 12(r1)
    b.lwz r12, 16(r1)
    b.lwz r11, 20(r1)
    b.lwz r10, 24(r1)
    b.lwz r9, 28(r1)
    b.addi r1, r1, 32
    b.jr r9
    .size check_preserved, .-check_preserved
