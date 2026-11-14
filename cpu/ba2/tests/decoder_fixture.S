# SPDX-License-Identifier: GPL-3.0-or-later
# Decoder-only fixture; high registers intentionally test all register bits.
# Rebuild with vendor binutils:
# ba-elf-as -mba2 -o decoder_fixture.o decoder_fixture.S
# ba-elf-ld -Ttext 0 -e decoder_probe --no-relax -o decoder_fixture.elf decoder_fixture.o
# ba-elf-objcopy -j .text -O binary decoder_fixture.elf decoder_fixture.bin
    .abi 3
    .text
    .global decoder_probe
decoder_probe:
    bt.movi r15,-7
    bt.addi r2,6
    bt.mov r3,r4
    bt.add r5,r6
    bt.j decoder_probe
    bn.addi r31,r16,-128
    bn.sw 252(r15),r13
    bn.lhz r8,254(r7)
    bg.lwz r15,-12(r7)
    bw.addi r7,r0,-1985229329
    bn.sfgtsi r5,-7
    bg.bgeui r12,-1,decoder_probe
    bw.jal decoder_probe
    bn.mlwz r9,248(r1),3
    b.trap 0
    b.nop 0
    b.rfe
