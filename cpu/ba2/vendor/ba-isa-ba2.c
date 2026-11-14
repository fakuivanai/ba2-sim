/* Table of opcodes for the BA2 ISA.
   Copyright 2006 Free Software Foundation, Inc.

   Rewritten by Gyorgy Jeney (nog@beyondsemi.com) for Beyond Semiconductor Inc.
   Based on ba-isa-ba1.c
   
This file is part of gen_ba_isa, basim, GDB and GAS.

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.  */

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include <stdio.h>

#ifndef HAS_EXECUTION
#include "bfd.h"
#endif

/* Needed by simple-execution */
struct iqueue_entry;

#include "ba-isa.h"

/* **INDENT-OFF** */

/* We treat all letters the same in encode/decode routines so
   we need to assign some characteristics to them like signess etc.*/
static const struct ba_letter ba_ba2_letters[] = {

{ 'A', OPTYPE_REG,				5, 0 },
{ 'B', OPTYPE_REG,				5, 0 },
{ 'R', OPTYPE_REG,				5, 0 },
{ 'D', OPTYPE_REG | OPTYPE_DST,			5, 0 },
{ 'Q', OPTYPE_REG | OPTYPE_DST,			5, 0 },
{ 'r', OPTYPE_SYM | OPTYPE_REGPRE,		0, 0 },

{ 'C', OPTYPE_LSB,				2, 0 },
{ 'E', OPTYPE_LSB,				3, 0 },
{ 'F', OPTYPE_LSB,				4, 0 },
{ 'G', OPTYPE_SIG | OPTYPE_LSB,			4, 0 },
{ 'L', OPTYPE_SIG | OPTYPE_LSB,			4, 2 },
{ 'H', OPTYPE_LSB,				5, 0 },
{ 'I', OPTYPE_SIG | OPTYPE_LSB,			5, 0 },
{ 'J', OPTYPE_LSB,				5, 3 },
{ 'K', OPTYPE_LSB,				6, 2 },
{ 'M', OPTYPE_LSB,				7, 1 },
{ 'N', OPTYPE_LSB,				8, 0 },
{ 'O', OPTYPE_SIG | OPTYPE_LSB,			8, 0 },
{ 'P', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	8, 0 },

{ 'T', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	10, 0 },
{ 'U', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	12, 0 },
{ 'S', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	12, 0 },
{ 'V', OPTYPE_SIG | OPTYPE_LSB,			13, 3 },
{ 'W', OPTYPE_SIG | OPTYPE_LSB,			14, 2 },
{ 'X', OPTYPE_SIG | OPTYPE_LSB,			15, 1 },
{ 'Y', OPTYPE_SIG | OPTYPE_LSB,			16, 0 },
{ 'Z', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	16, 0 },

{ 's', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	18, 0 },
{ 'o', OPTYPE_LSB,				24, 0 },
{ 'p', OPTYPE_SIG | OPTYPE_LSB,			24, 0 },
{ 't', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	24, 0 },
{ 'u', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	28, 0 },
{ 'v', OPTYPE_SIG | OPTYPE_LSB | OPTYPE_DUNSIG,	29, 3 },
{ 'w', OPTYPE_SIG | OPTYPE_LSB | OPTYPE_DUNSIG,	30, 2 },
{ 'i', OPTYPE_SIG | OPTYPE_LSB | OPTYPE_DUNSIG,	31, 1 },
{ 'g', OPTYPE_SIG | OPTYPE_LSB,			32, 0 },
{ 'h', OPTYPE_SIG | OPTYPE_LSB | OPTYPE_DUNSIG,	32, 0 },
{ 'z', OPTYPE_SIG | OPTYPE_REL | OPTYPE_LSB,	32, 0 },

{ 'x', OPTYPE_LSB,				10, 0 },
{ 'y', OPTYPE_LSB,				27, 0 },

{ '\0', 0, 0, 0 }     /* dummy entry */
};

/* Opcode encoding */

#ifdef HAS_EXECUTION
# if COMPLEX_EXECUTION
#  define EFN { function_name: "l_none" }
#  define EFI { function_name: "l_invalid" }
#  ifdef __GNUC__
#   define EF(func) { function_name: #func }
#  else
#   define EF(func) { function_name: "func" }
#  endif
# else /* DYNAMIC_EXECUTION */
#  define EFN { dyn_exec: &l_none }
#  define EF(func) { dyn_exec: &(gen_ ##func) }
#  define EFI { dyn_exec: &gen_l_invalid }
# endif
#else /* HAS_EXECUTION */
# define EFN { nothing: NULL }
# define EF(func) EFN
# define EFI EFN
#endif /* HAS_EXECUTION */

static const struct ba_opcode ba_ba2_opcodes[] = {

{ "bt.movi",	"rD,G",		"0x0 00 DD DDD0 GGGG", EF(b_movi), 0, it_arith },
{ "bt.addi",	"rD,G",		"0x0 00 DD DDD1 GGGG", EF(bt_add), 0, it_arith },

{ "bt.mov",	"rD,rA",	"0x0 01 DD DDDA AAAA", EF(b_mov), 0, it_arith },
{ "bt.add",	"rD,rA",	"0x0 10 DD DDDA AAAA", EF(bt_add), 0, it_arith },

{ "bt.j",	"T",		"0x0 11 TT TTTT TTTT", EF(b_j), 0, it_jump },

/* ----------------------------- 0x1 ----------------------------- */

{ "bn.sb",	"N(rA),rB",	"0x2 00 BB BBBA AAAA NNNN NNNN", EF(l_sb), 0, it_store },
{ "bn.lbz",	"rD,N(rA)",	"0x2 01 DD DDDA AAAA NNNN NNNN", EF(l_lbz), 0, it_load },
{ "bn.sh",	"M(rA),rB",	"0x2 10 BB BBBA AAAA 0MMM MMMM", EF(l_sh), 0, it_store },
{ "bn.lhz",	"rD,M(rA)",	"0x2 10 DD DDDA AAAA 1MMM MMMM", EF(l_lhz), 0, it_load },
{ "bn.sw",	"K(rA),rB",	"0x2 11 BB BBBA AAAA 00KK KKKK", EF(l_sw), 0, it_store },
{ "bn.lwz",	"rD,K(rA)",	"0x2 11 DD DDDA AAAA 01KK KKKK", EF(l_lwz), 0, it_load },
{ "bn.lws",	"rD,K(rA)",	"0x2 11 DD DDDA AAAA 10KK KKKK", EF(b_lws), 0, it_load },
{ "bn.sd",	"J(rA),rB",	"0x2 11 BB BBBA AAAA 110J JJJJ", EF(b_sd), 0, it_store },
{ "bn.ld",	"rD,J(rA)",	"0x2 11 DD DDDA AAAA 111J JJJJ", EF(b_ld), 0, it_load },

{ "bn.addi",	"rD,rA,O",	"0x3 00 DD DDDA AAAA OOOO OOOO", EF(b_add), 0, it_arith },
{ "bn.andi",	"rD,rA,N",	"0x3 01 DD DDDA AAAA NNNN NNNN", EF(l_and), 0, it_arith },
{ "bn.ori",	"rD,rA,N",	"0x3 10 DD DDDA AAAA NNNN NNNN", EF(l_or), 0, it_arith },

{ "bn.sfeqi",	"rA,O",		"0x3 11 00 000A AAAA OOOO OOOO", EF(l_sfeq), BA_W_FLAG, it_compare },
{ "bn.sfnei",	"rA,O",		"0x3 11 00 001A AAAA OOOO OOOO", EF(l_sfne), BA_W_FLAG, it_compare },
{ "bn.sfgesi",	"rA,O",		"0x3 11 00 010A AAAA OOOO OOOO", EF(l_sfges), BA_W_FLAG, it_compare },
{ "bn.sfgeui",	"rA,O",		"0x3 11 00 011A AAAA OOOO OOOO", EF(l_sfgeu), BA_W_FLAG, it_compare },
{ "bn.sfgtsi",	"rA,O",		"0x3 11 00 100A AAAA OOOO OOOO", EF(l_sfgts), BA_W_FLAG, it_compare },
{ "bn.sfgtui",	"rA,O",		"0x3 11 00 101A AAAA OOOO OOOO", EF(l_sfgtu), BA_W_FLAG, it_compare },
{ "bn.sflesi",	"rA,O",		"0x3 11 00 110A AAAA OOOO OOOO", EF(l_sfles), BA_W_FLAG, it_compare },
{ "bn.sfleui",	"rA,O",		"0x3 11 00 111A AAAA OOOO OOOO", EF(l_sfleu), BA_W_FLAG, it_compare },
{ "bn.sfltsi",	"rA,O",		"0x3 11 01 000A AAAA OOOO OOOO", EF(l_sflts), BA_W_FLAG, it_compare },
{ "bn.sfltui",	"rA,O",		"0x3 11 01 001A AAAA OOOO OOOO", EF(l_sfltu), BA_W_FLAG, it_compare },

{ "bn.sfeq",	"rA,rB",	"0x3 11 01 010A AAAA BBBB B---", EF(l_sfeq), BA_W_FLAG, it_compare },
{ "bn.sfne",	"rA,rB",	"0x3 11 01 011A AAAA BBBB B---", EF(l_sfne), BA_W_FLAG, it_compare },
{ "bn.sfges",	"rA,rB",	"0x3 11 01 100A AAAA BBBB B---", EF(l_sfges), BA_W_FLAG, it_compare },
{ "bn.sfgeu",	"rA,rB",	"0x3 11 01 101A AAAA BBBB B---", EF(l_sfgeu), BA_W_FLAG, it_compare },
{ "bn.sfgts",	"rA,rB",	"0x3 11 01 110A AAAA BBBB B---", EF(l_sfgts), BA_W_FLAG, it_compare },
{ "bn.sfgtu",	"rA,rB",	"0x3 11 01 111A AAAA BBBB B---", EF(l_sfgtu), BA_W_FLAG, it_compare },

{ "bn.extbz",	"rD,rA",	"0x3 11 10 -00A AAAA DDDD D000", EF(b_extbz), 0, it_move },
{ "bn.extbs",	"rD,rA",	"0x3 11 10 -00A AAAA DDDD D001", EF(b_extbs), 0, it_move },
{ "bn.exthz",	"rD,rA",	"0x3 11 10 -00A AAAA DDDD D010", EF(b_exthz), 0, it_move },
{ "bn.exths",	"rD,rA",	"0x3 11 10 -00A AAAA DDDD D011", EF(b_exths), 0, it_move },
{ "bn.ff1",	"rD,rA",	"0x3 11 10 -00A AAAA DDDD D100", EF(l_ff1), 0, it_arith },
{ "bn.clz",	"rD,rA",	"0x3 11 10 -00A AAAA DDDD D101", EF(b_clz), 0, it_arith },
{ "bn.bitrev",	"rD,rA",	"0x3 11 10 -00A AAAA DDDD D110", EF(b_bitrev), 0, it_arith },
{ "bn.swab",	"rD,rA",	"0x3 11 10 -00A AAAA DDDD D111", EF(b_swab), 0, it_arith },

{ "bn.mfspr",	"rD,rA",	"0x3 11 10 -01A AAAA DDDD D000", EF(bn_mfspr), 0, it_move },
{ "bn.mtspr",	"rA,rB",	"0x3 11 10 -01A AAAA BBBB B001", EF(bn_mtspr), 0, it_move },

{ "bn.abs",	"rD,rA",	"0x3 11 10 -10A AAAA DDDD D000", EF(b_abs), 0, it_arith },
{ "bn.sqr",	"rD,rA",	"0x3 11 10 -10A AAAA DDDD D001", EF(b_sqr), 0, it_arith },
{ "bn.sqra",	"rD,rA",	"0x3 11 10 -10A AAAA DDDD D010", EF(b_sqra), 0, it_arith },

{ "bn.casei",	"rA,N",		"0x3 11 11 -00A AAAA NNNN NNNN", EF(b_casei), 0, it_jump },

/* ----------------------------- 0x3 11 11 --------------------------------- */

{ "bn.beqi",	"rB,E,P",	"0x4 00 00 EEEB BBBB PPPP PPPP", EF(b_beq), 0, it_branch },
{ "bn.bnei",	"rB,E,P",	"0x4 00 01 EEEB BBBB PPPP PPPP", EF(b_bne), 0, it_branch },
{ "bn.bgesi",	"rB,E,P",	"0x4 00 10 EEEB BBBB PPPP PPPP", EF(b_bges), 0, it_branch },
{ "bn.bgtsi",	"rB,E,P",	"0x4 00 11 EEEB BBBB PPPP PPPP", EF(b_bgts), 0, it_branch },
{ "bn.blesi",	"rB,E,P",	"0x4 01 00 EEEB BBBB PPPP PPPP", EF(b_bles), 0, it_branch },
{ "bn.bltsi",	"rB,E,P",	"0x4 01 01 EEEB BBBB PPPP PPPP", EF(b_blts), 0, it_branch },
{ "bn.j",	"Z",		"0x4 01 10 ZZZZ ZZZZ ZZZZ ZZZZ", EF(b_j), 0, it_jump },

/* ----------------------------- 0x4 01 11 000 ----------------------------- */

{ "bn.bf",	"S",		"0x4 01 11 0010 SSSS SSSS SSSS", EF(b_bf), BA_R_FLAG, it_branch },
{ "bn.bnf",	"S",		"0x4 01 11 0011 SSSS SSSS SSSS", EF(b_bnf), BA_R_FLAG, it_branch },
{ "bn.bo",	"S",		"0x4 01 11 0100 SSSS SSSS SSSS", EF(b_bo), 0, it_branch },
{ "bn.bno",	"S",		"0x4 01 11 0101 SSSS SSSS SSSS", EF(b_bno), 0, it_branch },
{ "bn.bc",	"S",		"0x4 01 11 0110 SSSS SSSS SSSS", EF(b_bc), 0, it_branch },
{ "bn.bnc",	"S",		"0x4 01 11 0111 SSSS SSSS SSSS", EF(b_bnc), 0, it_branch },

/* ----------------------------- 0x4 01 11 100 ----------------------------- */

{ "bn.entri",	"F,N",		"0x4 01 11 1010 FFFF NNNN NNNN", EF(l_entri), 0, it_store },
{ "bn.reti",	"F,N",		"0x4 01 11 1011 FFFF NNNN NNNN", EF(b_reti), 0, it_load },
{ "bn.rtnei",	"F,N",		"0x4 01 11 1100 FFFF NNNN NNNN", EF(l_rtnei), 0, it_load },
{ "bn.return",	"",		"0x4 01 11 1101 --00 ---- ----", EF(b_return), 0, it_jump },
{ "bn.jalr",	"rA",		"0x4 01 11 1101 --01 AAAA A---", EF(b_jalr), 0, it_jump },
{ "bn.jr",	"rA",		"0x4 01 11 1101 --10 AAAA A---", EF(b_jr), 0, it_jump },

{ "bn.jal",	"s",		"0x4 10 ss ssss ssss ssss ssss", EF(b_jal), 0, it_jump },

/* ----------------------------- 0x4 11 ----------------------------- */

/* ----------------------------- 0x5 0 ----------------------------- */

{ "bn.mlwz",	"rD,K(rA),C",	"0x5 00 DD DDDA AAAA CCKK KKKK", EF(b_mlwz), 0, it_load },
{ "bn.msw",	"K(rA),rB,C",	"0x5 01 BB BBBA AAAA CCKK KKKK", EF(b_msw), 0, it_store },

/* ----------------------------- 0x5 1 ----------------------------- */

{ "bn.mld",	"rD,H(rA),C",	"0x5 10 DD DDDA AAAA CC0H HHHH", EF(b_mld), 0, it_load },
{ "bn.msd",	"H(rA),rB,C",	"0x5 10 BB BBBA AAAA CC1H HHHH", EF(b_msd), 0, it_store },

{ "bn.lwza",	"rD,rA,L",	"0x5 11 DD DDDA AAAA 1100 LLLL", EF(b_lwza), 0, it_load },
{ "bn.swa",	"rA,rB,L",	"0x5 11 BB BBBA AAAA 1101 LLLL", EF(b_swa), 0, it_store },

/* ----------------------------- 0x6 ----------------------------- */

{ "bn.and",	"rD,rA,rB",	"0x6 00 DD DDDA AAAA BBBB B000", EF(l_and), 0, it_arith },
{ "bn.or",	"rD,rA,rB",	"0x6 00 DD DDDA AAAA BBBB B001", EF(l_or), 0, it_arith },
{ "bn.xor",	"rD,rA,rB",	"0x6 00 DD DDDA AAAA BBBB B010", EF(l_xor), 0, it_arith },
{ "bn.nand",	"rD,rA,rB",	"0x6 00 DD DDDA AAAA BBBB B011", EF(b_nand), 0, it_arith },
{ "bn.add",	"rD,rA,rB",	"0x6 00 DD DDDA AAAA BBBB B100", EF(b_add), 0, it_arith },
{ "bn.sub",	"rD,rA,rB",	"0x6 00 DD DDDA AAAA BBBB B101", EF(b_sub), 0, it_arith },
{ "bn.sll",	"rD,rA,rB",	"0x6 00 DD DDDA AAAA BBBB B110", EF(l_sll), 0, it_shift },
{ "bn.srl",	"rD,rA,rB",	"0x6 00 DD DDDA AAAA BBBB B111", EF(l_srl), 0, it_shift },
{ "bn.sra",	"rD,rA,rB",	"0x6 01 DD DDDA AAAA BBBB B000", EF(l_sra), 0, it_shift },
{ "bn.ror",	"rD,rA,rB",	"0x6 01 DD DDDA AAAA BBBB B001", EF(l_ror), 0, it_shift },
{ "bn.cmov",	"rD,rA,rB",	"0x6 01 DD DDDA AAAA BBBB B010", EF(l_cmov), 0, it_arith },
{ "bn.mul",	"rD,rA,rB",	"0x6 01 DD DDDA AAAA BBBB B011", EF(l_mul), 0, it_arith },
{ "bn.div",	"rD,rA,rB",	"0x6 01 DD DDDA AAAA BBBB B100", EF(l_div), 0, it_arith },
{ "bn.divu",	"rD,rA,rB",	"0x6 01 DD DDDA AAAA BBBB B101", EF(l_divu), 0, it_arith },
{ "bn.mac",	"rA,rB",	"0x6 01 00 000A AAAA BBBB B110", EF(l_mac), 0, it_mac },
{ "bn.macs",	"rA,rB",	"0x6 01 00 001A AAAA BBBB B110", EF(b_macs), 0, it_mac },
{ "bn.macsu",	"rA,rB",	"0x6 01 00 010A AAAA BBBB B110", EF(b_macsu), 0, it_mac },
{ "bn.macuu",	"rA,rB",	"0x6 01 00 011A AAAA BBBB B110", EF(b_macuu), 0, it_mac },
{ "bn.smactt",	"rA,rB",	"0x6 01 00 100A AAAA BBBB B110", EF(b_smactt), 0, it_mac },
{ "bn.smacbb",	"rA,rB",	"0x6 01 00 101A AAAA BBBB B110", EF(b_smacbb), 0, it_mac },
{ "bn.smactb",	"rA,rB",	"0x6 01 00 110A AAAA BBBB B110", EF(b_smactb), 0, it_mac },
{ "bn.umactt",	"rA,rB",	"0x6 01 00 111A AAAA BBBB B110", EF(b_umactt), 0, it_mac },
{ "bn.umacbb",	"rA,rB",	"0x6 01 01 000A AAAA BBBB B110", EF(b_umacbb), 0, it_mac },
{ "bn.umactb",	"rA,rB",	"0x6 01 01 001A AAAA BBBB B110", EF(b_umactb), 0, it_mac },
{ "bn.msu",	"rA,rB",	"0x6 01 01 010A AAAA BBBB B110", EF(b_msu), 0, it_mac },
{ "bn.msus",	"rA,rB",	"0x6 01 01 011A AAAA BBBB B110", EF(b_msus), 0, it_mac },
{ "bn.addc",	"rD,rA,rB",	"0x6 01 DD DDDA AAAA BBBB B111", EF(b_addc), 0, it_arith },
{ "bn.subb",	"rD,rA,rB",	"0x6 10 DD DDDA AAAA BBBB B000", EF(b_subb), 0, it_arith },
{ "bn.flb",	"rD,rA,rB",	"0x6 10 DD DDDA AAAA BBBB B001", EF(l_flb), 0, it_arith },
{ "bn.mulhu",	"rD,rA,rB",	"0x6 10 DD DDDA AAAA BBBB B010", EF(b_mulhu), 0, it_arith },
{ "bn.mulh",	"rD,rA,rB",	"0x6 10 DD DDDA AAAA BBBB B011", EF(b_mulh), 0, it_arith },
{ "bn.mod",	"rD,rA,rB",	"0x6 10 DD DDDA AAAA BBBB B100", EF(b_mod), 0, it_arith },
{ "bn.modu",	"rD,rA,rB",	"0x6 10 DD DDDA AAAA BBBB B101", EF(b_modu), 0, it_arith },
{ "bn.aadd",	"rD,rA,rB",	"0x6 10 DD DDDA AAAA BBBB B110", EF(b_aadd), 0, it_arith },
{ "bn.cmpxchg",	"rD,rA,rB",	"0x6 10 DD DDDA AAAA BBBB B111", EF(b_cmpxchg), 0, it_arith },

{ "bn.slli",	"rD,rA,H",	"0x6 11 DD DDDA AAAA HHHH H-00", EF(l_sll), 0, it_shift },
{ "bn.srli",	"rD,rA,H",	"0x6 11 DD DDDA AAAA HHHH H-01", EF(l_srl), 0, it_shift },
{ "bn.srai",	"rD,rA,H",	"0x6 11 DD DDDA AAAA HHHH H-10", EF(l_sra), 0, it_shift },
{ "bn.rori",	"rD,rA,H",	"0x6 11 DD DDDA AAAA HHHH H-11", EF(l_ror), 0, it_shift },

/* ----------------------------- 0x7 ----------------------------- */

{ "fn.add.s",	"rD,rA,rB",	"0x7 00 DD DDDA AAAA BBBB B000", EF(lf_add_s), 0, it_float },
{ "fn.sub.s",	"rD,rA,rB",	"0x7 00 DD DDDA AAAA BBBB B001", EF(lf_sub_s), 0, it_float },
{ "fn.mul.s",	"rD,rA,rB",	"0x7 00 DD DDDA AAAA BBBB B010", EF(lf_mul_s), 0, it_float },
{ "fn.div.s",	"rD,rA,rB",	"0x7 00 DD DDDA AAAA BBBB B011", EF(lf_div_s), 0, it_float },

{ "bn.adds",	"rD,rA,rB",	"0x7 01 DD DDDA AAAA BBBB B000", EF(b_adds), 0, it_arith },
{ "bn.subs",	"rD,rA,rB",	"0x7 01 DD DDDA AAAA BBBB B001", EF(b_subs), 0, it_arith },
{ "bn.xaadd",	"rD,rA,rB",	"0x7 01 DD DDDA AAAA BBBB B010", EF(b_xaadd), 0, it_arith },
{ "bn.xcmpxchg","rD,rA,rB",	"0x7 01 DD DDDA AAAA BBBB B011", EF(b_xcmpxchg), 0, it_arith },
{ "bn.max",	"rD,rA,rB",	"0x7 01 DD DDDA AAAA BBBB B100", EF(b_max), 0, it_arith },
{ "bn.min",	"rD,rA,rB",	"0x7 01 DD DDDA AAAA BBBB B101", EF(b_min), 0, it_arith },
{ "bn.lim",	"rD,rA,rB",	"0x7 01 DD DDDA AAAA BBBB B110", EF(b_lim), 0, it_arith },

{ "bn.slls",	"rD,rA,rB",	"0x7 10 DD DDDA AAAA BBBB B-00", EF(b_slls), 0, it_shift},
{ "bn.sllis",	"rD,rA,H",	"0x7 10 DD DDDA AAAA HHHH H-01", EF(b_sllis), 0, it_shift},

{ "fn.ftoi.s",	"rD,rA",	"0x7 11 10 --0A AAAA DDDD D000", EF(lf_ftoi_s), 0, it_float },
{ "fn.itof.s",	"rD,rA",	"0x7 11 10 --0A AAAA DDDD D001", EF(lf_itof_s), 0, it_float },


{ "bw.sb",	"h(rA),rB",	"0x8 00 BB BBBA AAAA hhhh hhhh hhhh hhhh hhhh hhhh hhhh hhhh", EF(l_sb), 0, it_store },
{ "bw.lbz",	"rD,h(rA)",	"0x8 01 DD DDDA AAAA hhhh hhhh hhhh hhhh hhhh hhhh hhhh hhhh", EF(l_lbz), 0, it_load },
{ "bw.sh",	"i(rA),rB",	"0x8 10 BB BBBA AAAA 0iii iiii iiii iiii iiii iiii iiii iiii", EF(l_sh), 0, it_store },
{ "bw.lhz",	"rD,i(rA)",	"0x8 10 DD DDDA AAAA 1iii iiii iiii iiii iiii iiii iiii iiii", EF(l_lhz), 0, it_load },
{ "bw.sw",	"w(rA),rB",	"0x8 11 BB BBBA AAAA 00ww wwww wwww wwww wwww wwww wwww wwww", EF(l_sw), 0, it_store },
{ "bw.lwz",	"rD,w(rA)",	"0x8 11 DD DDDA AAAA 01ww wwww wwww wwww wwww wwww wwww wwww", EF(l_lwz), 0, it_load },
{ "bw.lws",	"rD,w(rA)",	"0x8 11 DD DDDA AAAA 10ww wwww wwww wwww wwww wwww wwww wwww", EF(b_lws), 0, it_load },
{ "bw.sd",	"v(rA),rB",	"0x8 11 BB BBBA AAAA 110v vvvv vvvv vvvv vvvv vvvv vvvv vvvv", EF(b_sd), 0, it_store },
{ "bw.ld",	"rD,v(rA)",	"0x8 11 DD DDDA AAAA 111v vvvv vvvv vvvv vvvv vvvv vvvv vvvv", EF(b_ld), 0, it_load },

{ "bw.addi",	"rD,rA,g",	"0x9 00 DD DDDA AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(b_add), 0, it_arith },
{ "bw.andi",	"rD,rA,h",	"0x9 01 DD DDDA AAAA hhhh hhhh hhhh hhhh hhhh hhhh hhhh hhhh", EF(l_and), 0, it_arith },
{ "bw.ori",	"rD,rA,h",	"0x9 10 DD DDDA AAAA hhhh hhhh hhhh hhhh hhhh hhhh hhhh hhhh", EF(l_or), 0, it_arith },

/* ----------------------------- 0x9 11 00 ----------------------------- */

{ "bw.sfeqi",	"rA,g",		"0x9 11 01 10-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfeq), BA_W_FLAG, it_compare },
{ "bw.sfnei",	"rA,g",		"0x9 11 01 11-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfne), BA_W_FLAG, it_compare },
{ "bw.sfgesi",	"rA,g",		"0x9 11 10 00-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfges), BA_W_FLAG, it_compare },
{ "bw.sfgeui",	"rA,g",		"0x9 11 10 01-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfgeu), BA_W_FLAG, it_compare },
{ "bw.sfgtsi",	"rA,g",		"0x9 11 10 10-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfgts), BA_W_FLAG, it_compare },
{ "bw.sfgtui",	"rA,g",		"0x9 11 10 11-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfgtu), BA_W_FLAG, it_compare },
{ "bw.sflesi",	"rA,g",		"0x9 11 11 00-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfles), BA_W_FLAG, it_compare },
{ "bw.sfleui",	"rA,g",		"0x9 11 11 01-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfleu), BA_W_FLAG, it_compare },
{ "bw.sfltsi",	"rA,g",		"0x9 11 11 10-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sflts), BA_W_FLAG, it_compare },
{ "bw.sfltui",	"rA,g",		"0x9 11 11 11-A AAAA gggg gggg gggg gggg gggg gggg gggg gggg", EF(l_sfltu), BA_W_FLAG, it_compare },

{ "bw.beqi",	"rB,I,u",	"0xa 00 00 00II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_beq), 0, it_branch },
{ "bw.bnei",	"rB,I,u",	"0xa 00 00 01II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bne), 0, it_branch },
{ "bw.bgesi",	"rB,I,u",	"0xa 00 00 10II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bges), 0, it_branch },
{ "bw.bgtsi",	"rB,I,u",	"0xa 00 00 11II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bgts), 0, it_branch },
{ "bw.blesi",	"rB,I,u",	"0xa 00 01 00II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bles), 0, it_branch },
{ "bw.bltsi",	"rB,I,u",	"0xa 00 01 01II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_blts), 0, it_branch },
{ "bw.bgeui",	"rB,I,u",	"0xa 00 01 10II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bgeu), 0, it_branch },
{ "bw.bgtui",	"rB,I,u",	"0xa 00 01 11II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bgtu), 0, it_branch },
{ "bw.bleui",	"rB,I,u",	"0xa 00 10 00II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bleu), 0, it_branch },
{ "bw.bltui",	"rB,I,u",	"0xa 00 10 01II IIIB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bltu), 0, it_branch },
{ "bw.beq",	"rA,rB,u",	"0xa 00 10 10AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_beq), 0, it_branch },
{ "bw.bne",	"rA,rB,u",	"0xa 00 10 11AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bne), 0, it_branch },
{ "bw.bges",	"rA,rB,u",	"0xa 00 11 00AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bges), 0, it_branch },
{ "bw.bgts",	"rA,rB,u",	"0xa 00 11 01AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bgts), 0, it_branch },
{ "bw.bgeu",	"rA,rB,u",	"0xa 00 11 10AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bgeu), 0, it_branch },
{ "bw.bgtu",	"rA,rB,u",	"0xa 00 11 11AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(b_bgtu), 0, it_branch },

{ "bw.jal",	"z",		"0xa 01 00 00-- ---- zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_jal), 0, it_jump },
{ "bw.j",	"z",		"0xa 01 00 01-- ---- zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_j), 0, it_jump },
{ "bw.bf",	"z",		"0xa 01 00 10-- ---- zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_bf), BA_R_FLAG, it_branch },
{ "bw.bnf",	"z",		"0xa 01 00 11-- ---- zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_bnf), BA_R_FLAG, it_branch },
{ "bw.ja",	"g",		"0xa 01 01 00-- ---- gggg gggg gggg gggg gggg gggg gggg gggg", EF(b_ja), 0, it_jump },
{ "bw.jma",	"rD,z",		"0xa 01 01 01DD DDD0 zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_jma), 0, it_jump },
{ "bw.jmal",	"rD,z",		"0xa 01 01 01DD DDD1 zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_jmal),0, it_jump },
{ "bw.lma",	"rD,z",		"0xa 01 01 10DD DDD0 zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_lma), 0, it_load },
{ "bw.sma",	"rB,z",		"0xa 01 01 10BB BBB1 zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_sma), 0, it_store },

{ "bw.casewi",	"rB,z",		"0xa 01 01 11BB BBB0 zzzz zzzz zzzz zzzz zzzz zzzz zzzz zzzz", EF(b_casewi), 0, it_jump },

{ "fw.beq.s",	"rA,rB,u",	"0xa 01 10 00AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(f_beq_s), 0, it_branch },
{ "fw.bne.s",	"rA,rB,u",	"0xa 01 10 01AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(f_bne_s), 0, it_branch },
{ "fw.bge.s",	"rA,rB,u",	"0xa 01 10 10AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(f_bge_s), 0, it_branch },
{ "fw.bgt.s",	"rA,rB,u",	"0xa 01 10 11AA AAAB BBBB uuuu uuuu uuuu uuuu uuuu uuuu uuuu", EF(f_bgt_s), 0, it_branch },

{ "bw.mfspr",	"rD,rA,o",	"0xa 10 DD DDDA AAAA oooo oooo oooo oooo oooo oooo ---- -000", EF(l_mfspr), 0, it_move },
{ "bw.mtspr",	"rA,rB,o",	"0xa 10 BB BBBA AAAA oooo oooo oooo oooo oooo oooo ---- -001", EF(l_mtspr), 0, it_move },
{ "bw.addci",	"rD,rA,p",	"0xa 10 DD DDDA AAAA pppp pppp pppp pppp pppp pppp ---- -010", EF(b_addc), 0, it_arith },
{ "bw.divi",	"rD,rA,p",	"0xa 10 DD DDDA AAAA pppp pppp pppp pppp pppp pppp ---- -011", EF(l_div), 0, it_arith },
{ "bw.divui",	"rD,rA,o",	"0xa 10 DD DDDA AAAA oooo oooo oooo oooo oooo oooo ---- -100", EF(l_divu), 0, it_arith },
{ "bw.muli",	"rD,rA,p",	"0xa 10 DD DDDA AAAA pppp pppp pppp pppp pppp pppp ---- -101", EF(l_mul), 0, it_arith },
{ "bw.xori",	"rD,rA,p",	"0xa 10 DD DDDA AAAA pppp pppp pppp pppp pppp pppp ---- -110", EF(l_xor), 0, it_arith },

/* ----------------------------- 0xa 11 -------------------------- */
{ "bw.mulas",	"rD,rA,rB,H",	"0xa 11 DD DDDA AAAA BBBB BHHH HH-- ---- ---- ---- --00 0000", EF(b_mulas), 0, it_arith},
{ "bw.muluas",	"rD,rA,rB,H",	"0xa 11 DD DDDA AAAA BBBB BHHH HH-- ---- ---- ---- --00 0001", EF(b_muluas), 0, it_arith},
{ "bw.mulras",	"rD,rA,rB,H",	"0xa 11 DD DDDA AAAA BBBB BHHH HH-- ---- ---- ---- --00 0010", EF(b_mulras), 0, it_arith},
{ "bw.muluras",	"rD,rA,rB,H",	"0xa 11 DD DDDA AAAA BBBB BHHH HH-- ---- ---- ---- --00 0011", EF(b_muluras), 0, it_arith},
{ "bw.mulsu",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --00 0100", EF(b_mulsu), 0, it_arith},
{ "bw.mulhsu",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --00 0101", EF(b_mulhsu), 0, it_arith},
{ "bw.mulhlsu",	"rD,rQ,rA,rB",	"0xa 11 DD DDDA AAAA BBBB BQQQ QQ-- ---- ---- ---- --00 0110", EF(b_mulhlsu), 0, it_arith},
                                                                                        
{ "bw.smultt",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 0000", EF(b_smultt), 0, it_arith},
{ "bw.smultb",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 0001", EF(b_smultb), 0, it_arith},
{ "bw.smulbb",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 0010", EF(b_smulbb), 0, it_arith},
{ "bw.smulwb",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 0011", EF(b_smulwb), 0, it_arith},
{ "bw.smulwt",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 0100", EF(b_smulwt), 0, it_arith},

{ "bw.umultt",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 1000", EF(b_umultt), 0, it_arith},
{ "bw.umultb",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 1001", EF(b_umultb), 0, it_arith},
{ "bw.umulbb",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 1010", EF(b_umulbb), 0, it_arith},
{ "bw.umulwb",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 1011", EF(b_umulwb), 0, it_arith},
{ "bw.umulwt",	"rD,rA,rB",	"0xa 11 DD DDDA AAAA BBBB B--- ---- ---- ---- ---- --10 1100", EF(b_umulwt), 0, it_arith},

{ "bw.smadtt",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 0000", EF(b_smadtt), 0, it_arith},
{ "bw.smadtb",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 0001", EF(b_smadtb), 0, it_arith},
{ "bw.smadbb",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 0010", EF(b_smadbb), 0, it_arith},
{ "bw.smadwb",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 0011", EF(b_smadwb), 0, it_arith},
{ "bw.smadwt",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 0100", EF(b_smadwt), 0, it_arith},

{ "bw.umadtt",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 1000", EF(b_umadtt), 0, it_arith},
{ "bw.umadtb",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 1001", EF(b_umadtb), 0, it_arith},
{ "bw.umadbb",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 1010", EF(b_umadbb), 0, it_arith},
{ "bw.umadwb",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 1011", EF(b_umadwb), 0, it_arith},
{ "bw.umadwt",	"rD,rA,rB,rR",	"0xa 11 DD DDDA AAAA BBBB BRRR RR-- ---- ---- ---- --11 1100", EF(b_umadwt), 0, it_arith},

/* ----------------------------- 0xb ----------------------------- */
{ "bw.copdss",	"rD,rA,rB,y",	"0xb 00 DD DDDA AAAA BBBB Byyy yyyy yyyy yyyy yyyy yyyy yyyy", EF(b_copdss), 0, it_arith},
{ "bw.copd",	"rD,g,H",	"0xb 01 DD DDDH HHHH gggg gggg gggg gggg gggg gggg gggg gggg", EF(b_copd), 0, it_arith},
{ "bw.cop",	"g,x",		"0xb 10 xx xxxx xxxx gggg gggg gggg gggg gggg gggg gggg gggg", EF(b_cop), 0, it_arith},

{ "bg.sb",	"Y(rA),rB",	"0xc 00 BB BBBA AAAA YYYY YYYY YYYY YYYY", EF(l_sb), 0, it_store },
{ "bg.lbz",	"rD,Y(rA)",	"0xc 01 DD DDDA AAAA YYYY YYYY YYYY YYYY", EF(l_lbz), 0, it_load },
{ "bg.sh",	"X(rA),rB",	"0xc 10 BB BBBA AAAA 0XXX XXXX XXXX XXXX", EF(l_sh), 0, it_store },
{ "bg.lhz",	"rD,X(rA)",	"0xc 10 DD DDDA AAAA 1XXX XXXX XXXX XXXX", EF(l_lhz), 0, it_load },
{ "bg.sw",	"W(rA),rB",	"0xc 11 BB BBBA AAAA 00WW WWWW WWWW WWWW", EF(l_sw), 0, it_store },
{ "bg.lwz",	"rD,W(rA)",	"0xc 11 DD DDDA AAAA 01WW WWWW WWWW WWWW", EF(l_lwz), 0, it_load },
{ "bg.lws",	"rD,W(rA)",	"0xc 11 DD DDDA AAAA 10WW WWWW WWWW WWWW", EF(b_lws), 0, it_load },
{ "bg.sd",	"V(rA),rB",	"0xc 11 BB BBBA AAAA 110V VVVV VVVV VVVV", EF(b_sd), 0, it_store },
{ "bg.ld",	"rD,V(rA)",	"0xc 11 DD DDDA AAAA 111V VVVV VVVV VVVV", EF(b_ld), 0, it_load },

{ "bg.beqi",	"rB,I,U",	"0xd 00 00 00II IIIB BBBB UUUU UUUU UUUU", EF(b_beq), 0, it_branch },
{ "bg.bnei",	"rB,I,U",	"0xd 00 00 01II IIIB BBBB UUUU UUUU UUUU", EF(b_bne), 0, it_branch },
{ "bg.bgesi",	"rB,I,U",	"0xd 00 00 10II IIIB BBBB UUUU UUUU UUUU", EF(b_bges), 0, it_branch },
{ "bg.bgtsi",	"rB,I,U",	"0xd 00 00 11II IIIB BBBB UUUU UUUU UUUU", EF(b_bgts), 0, it_branch },
{ "bg.blesi",	"rB,I,U",	"0xd 00 01 00II IIIB BBBB UUUU UUUU UUUU", EF(b_bles), 0, it_branch },
{ "bg.bltsi",	"rB,I,U",	"0xd 00 01 01II IIIB BBBB UUUU UUUU UUUU", EF(b_blts), 0, it_branch },
{ "bg.bgeui",	"rB,I,U",	"0xd 00 01 10II IIIB BBBB UUUU UUUU UUUU", EF(b_bgeu), 0, it_branch },
{ "bg.bgtui",	"rB,I,U",	"0xd 00 01 11II IIIB BBBB UUUU UUUU UUUU", EF(b_bgtu), 0, it_branch },
{ "bg.bleui",	"rB,I,U",	"0xd 00 10 00II IIIB BBBB UUUU UUUU UUUU", EF(b_bleu), 0, it_branch },
{ "bg.bltui",	"rB,I,U",	"0xd 00 10 01II IIIB BBBB UUUU UUUU UUUU", EF(b_bltu), 0, it_branch },
{ "bg.beq",	"rA,rB,U",	"0xd 00 10 10AA AAAB BBBB UUUU UUUU UUUU", EF(b_beq), 0, it_branch },
{ "bg.bne",	"rA,rB,U",	"0xd 00 10 11AA AAAB BBBB UUUU UUUU UUUU", EF(b_bne), 0, it_branch },
{ "bg.bges",	"rA,rB,U",	"0xd 00 11 00AA AAAB BBBB UUUU UUUU UUUU", EF(b_bges), 0, it_branch },
{ "bg.bgts",	"rA,rB,U",	"0xd 00 11 01AA AAAB BBBB UUUU UUUU UUUU", EF(b_bgts), 0, it_branch },
{ "bg.bgeu",	"rA,rB,U",	"0xd 00 11 10AA AAAB BBBB UUUU UUUU UUUU", EF(b_bgeu), 0, it_branch },
{ "bg.bgtu",	"rA,rB,U",	"0xd 00 11 11AA AAAB BBBB UUUU UUUU UUUU", EF(b_bgtu), 0, it_branch },

{ "bg.jal",	"t",		"0xd 01 00 tttt tttt tttt tttt tttt tttt", EF(b_jal), 0, it_jump },
{ "bg.j",	"t",		"0xd 01 01 tttt tttt tttt tttt tttt tttt", EF(b_j), 0, it_jump },
{ "bg.bf",	"t",		"0xd 01 10 tttt tttt tttt tttt tttt tttt", EF(b_bf), BA_R_FLAG, it_branch },
{ "bg.bnf",	"t",		"0xd 01 11 tttt tttt tttt tttt tttt tttt", EF(b_bnf), BA_R_FLAG, it_branch },

{ "bg.addi",	"rD,rA,Y",	"0xd 10 DD DDDA AAAA YYYY YYYY YYYY YYYY", EF(b_add), 0, it_arith },

{ "fg.beq.s",	"rA,rB,U",	"0xd 11 00 00AA AAAB BBBB UUUU UUUU UUUU", EF(f_beq_s), 0, it_branch },
{ "fg.bne.s",	"rA,rB,U",	"0xd 11 00 01AA AAAB BBBB UUUU UUUU UUUU", EF(f_bne_s), 0, it_branch },
{ "fg.bge.s",	"rA,rB,U",	"0xd 11 00 10AA AAAB BBBB UUUU UUUU UUUU", EF(f_bge_s), 0, it_branch },
{ "fg.bgt.s",	"rA,rB,U",	"0xd 11 00 11AA AAAB BBBB UUUU UUUU UUUU", EF(f_bgt_s), 0, it_branch },

/* ----------------------------- 0xe ----------------------------- */

/* ----------------------------- 0xf ----------------------------- */

{ "", "", "", EFI, 0, 0 }

};

static const struct ba_insn_equiv ba2_b_movi = {
 "b.movi", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bt.movi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_addi = {
 "b.addi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { //"bt.addi",
   "bn.addi",
   "bg.addi",
   "bw.addi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_xori = {
 "b.xori", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.xori",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mov = {
 "b.mov", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_b_add = {
 "b.add", EQFLAG_DISAS,
 NULL,
 NULL,
 { //"bt.add",
   "bn.add",
   NULL }
};

static const struct ba_insn_equiv ba2_b_adds = {
 "b.adds", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.adds",
   NULL }
};

static const struct ba_insn_equiv ba2_b_subs = {
 "b.subs", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.subs",
   NULL }
};

static const struct ba_insn_equiv ba2_b_macs = {
 "b.macs", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.macs",
   NULL }
};

static const struct ba_insn_equiv ba2_b_j = {
 "b.j", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bt.j",
   "bn.j",
   "bg.j",
   "bw.j",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sb = {
 "b.sb", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sb",
   "bg.sb",
   "bw.sb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_lbz = {
 "b.lbz", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.lbz",
   "bg.lbz",
   "bw.lbz",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sh = {
 "b.sh", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sh",
   "bg.sh",
   "bw.sh",
   NULL }
};

static const struct ba_insn_equiv ba2_b_lhz = {
 "b.lhz", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.lhz",
   "bg.lhz",
   "bw.lhz",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sw = {
 "b.sw", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sw",
   "bg.sw",
   "bw.sw",
   NULL }
};

static const struct ba_insn_equiv ba2_b_lwz = {
 "b.lwz", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.lwz",
   "bg.lwz",
   "bw.lwz",
   NULL }
};

static const struct ba_insn_equiv ba2_b_lws = {
 "b.lws", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.lws",
   "bg.lws",
   "bw.lws",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sd = {
 "b.sd", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sd",
   "bg.sd",
   "bw.sd",
   NULL }
};

static const struct ba_insn_equiv ba2_b_ld = {
 "b.ld", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.ld",
   "bg.ld",
   "bw.ld",
   NULL }
};

static const struct ba_insn_equiv ba2_b_andi = {
 "b.andi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.andi",
   "bw.andi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_ori = {
 "b.ori", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.ori",
   "bw.ori",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfeqi = {
 "b.sfeqi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfeqi",
   "bw.sfeqi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfnei = {
 "b.sfnei", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 {  "bn.sfnei",
    "bw.sfnei",
    NULL }
};

static const struct ba_insn_equiv ba2_b_sfgesi = {
 "b.sfgesi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfgesi",
   "bw.sfgesi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfgeui = {
 "b.sfgeui", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfgeui",
   "bw.sfgeui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfgtsi = {
 "b.sfgtsi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfgtsi",
   "bw.sfgtsi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfgtui = {
 "b.sfgtui", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfgtui",
   "bw.sfgtui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sflesi = {
 "b.sflesi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sflesi",
   "bw.sflesi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfleui = {
 "b.sfleui", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfleui",
   "bw.sfleui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfltsi = {
 "b.sfltsi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfltsi",
   "bw.sfltsi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfltui = {
 "b.sfltui", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfltui",
   "bw.sfltui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfeq = {
 "b.sfeq", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.sfeq",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfne = {
 "b.sfne", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sfne",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfges = {
 "b.sfges", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sfges",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfgeu = {
 "b.sfgeu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sfgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfgts = {
 "b.sfgts", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sfgts",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfgtu = {
 "b.sfgtu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sfgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfles = {
 "b.sfles", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfges",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sflts = {
 "b.sflts", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgts",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfleu = {
 "b.sfleu", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sfltu = {
 "b.sfltu", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_bn_sfles = {
 "bn.sfles", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfges",
   NULL }
};

static const struct ba_insn_equiv ba2_bn_sflts = {
 "bn.sflts", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgts",
   NULL }
};

static const struct ba_insn_equiv ba2_bn_sfleu = {
 "bn.sfleu", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_bn_sfltu = {
 "bn.sfltu", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_extbz = {
 "b.extbz", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.extbz",
   NULL }
};

static const struct ba_insn_equiv ba2_b_extbs = {
 "b.extbs", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.extbs",
   NULL }
};

static const struct ba_insn_equiv ba2_b_exthz = {
 "b.exthz", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.exthz",
   NULL }
};

static const struct ba_insn_equiv ba2_b_exths = {
 "b.exths", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.exths",
   NULL }
};

static const struct ba_insn_equiv ba2_b_ff1 = {
 "b.ff1", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.ff1",
   NULL }
};

static const struct ba_insn_equiv ba2_b_clz = {
 "b.clz", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.clz",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bitrev = {
 "b.bitrev", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.bitrev",
   NULL }
};

static const struct ba_insn_equiv ba2_b_swab = {
 "b.swab", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.swab",
   NULL }
};

static const struct ba_insn_equiv ba2_b_beqi = {
 "b.beqi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.beqi",
   "bg.beqi",
   "bw.beqi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bnei = {
 "b.bnei", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.bnei",
   "bg.bnei",
   "bw.bnei",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bgesi = {
 "b.bgesi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.bgesi",
   "bg.bgesi",
   "bw.bgesi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bgtsi = {
 "b.bgtsi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.bgtsi",
   "bg.bgtsi",
   "bw.bgtsi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_blesi = {
 "b.blesi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.blesi",
   "bg.blesi",
   "bw.blesi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bltsi = {
 "b.bltsi", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.bltsi",
   "bg.bltsi",
   "bw.bltsi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bf = {
 "b.bf", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.bf",
   "bg.bf",
   "bw.bf",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bnf = {
 "b.bnf", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.bnf",
   "bg.bnf",
   "bw.bnf",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bo = {
 "b.bo", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.bo",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bno = {
 "b.bno", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.bno",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bc = {
 "b.bc", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.bc",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bnc = {
 "b.bnc", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.bnc",
   NULL }
};

static const struct ba_insn_equiv ba2_b_cov = {
 "b.cov", EQFLAG_DISAS,
 "",
 "3",
 { "bn.bno",
   NULL }
};

static const struct ba_insn_equiv ba2_bn_cov = {
 "bn.cov", EQFLAG_NODISAS,
 "",
 "3",
 { "bn.bno",
   NULL }
};

static const struct ba_insn_equiv ba2_b_entri = {
 "b.entri", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.entri",
   NULL }
};

static const struct ba_insn_equiv ba2_b_reti = {
 "b.reti", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.reti",
   NULL }
};

static const struct ba_insn_equiv ba2_b_rtnei = {
 "b.rtnei", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.rtnei",
   NULL }
};

static const struct ba_insn_equiv ba2_b_return = {
 "b.return", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.return",
   NULL }
};

static const struct ba_insn_equiv ba2_b_jalr = {
 "b.jalr", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.jalr",
   NULL }
};

static const struct ba_insn_equiv ba2_b_jr = {
 "b.jr", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.jr",
   NULL }
};

static const struct ba_insn_equiv ba2_b_jal = {
 "b.jal", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bn.jal",
   "bg.jal",
   "bw.jal",
   NULL }
};

static const struct ba_insn_equiv ba2_b_jma = {
 "b.jma", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.jma",
   NULL }
};

static const struct ba_insn_equiv ba2_b_jmal = {
 "b.jmal", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.jmal",
   NULL }
};

static const struct ba_insn_equiv ba2_b_lma = {
 "b.lma", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.lma",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sma = {
 "b.sma", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.sma",
   NULL }
};

static const struct ba_insn_equiv ba2_b_casei = {
 "b.casei", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.casei",
   NULL }
};

static const struct ba_insn_equiv ba2_b_casewi = {
 "b.casewi", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.casewi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_ja = {
 "b.ja", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.ja",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mlwz = {
 "b.mlwz", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.mlwz",
   NULL }
};

static const struct ba_insn_equiv ba2_b_msw = {
 "b.msw", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.msw",
   NULL }
};

static const struct ba_insn_equiv ba2_b_and = {
 "b.and", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.and",
   NULL }
};

static const struct ba_insn_equiv ba2_b_or = {
 "b.or", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.or",
   NULL }
};

static const struct ba_insn_equiv ba2_b_xor = {
 "b.xor", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.xor",
   NULL }
};

static const struct ba_insn_equiv ba2_b_nand = {
 "b.nand", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.nand",
   NULL }
};

static const struct ba_insn_equiv ba2_b_not = {
 "b.not", EQFLAG_DISAS,
 "rD,rA",
 "rD,rA,rA",
 { "bn.nand",
   NULL }
};

static const struct ba_insn_equiv ba2_bn_not = {
 "bn.not", EQFLAG_NODISAS,
 "rD,rA",
 "rD,rA,rA",
 { "bn.nand",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sub = {
 "b.sub", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sub",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sll = {
 "b.sll", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sll",
   NULL }
};

static const struct ba_insn_equiv ba2_b_srl = {
 "b.srl", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.srl",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sra = {
 "b.sra", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sra",
   NULL }
};

static const struct ba_insn_equiv ba2_b_ror = {
 "b.ror", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.ror",
   NULL }
};

static const struct ba_insn_equiv ba2_b_cmov = {
 "b.cmov", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.cmov",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mul = {
 "b.mul", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.mul",
   NULL }
};

static const struct ba_insn_equiv ba2_b_div = {
 "b.div", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.div",
   NULL }
};

static const struct ba_insn_equiv ba2_b_divu = {
 "b.divu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.divu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mac = {
 "b.mac", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.mac",
   NULL }
};

static const struct ba_insn_equiv ba2_b_addc = {
 "b.addc", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.addc",
   NULL }
};

static const struct ba_insn_equiv ba2_b_subb = {
 "b.subb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.subb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_flb = {
 "b.flb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.flb",
   NULL }
};

//static const struct ba_insn_equiv ba2_b_mac2 = {
// "b.mac2", EQFLAG_DISAS,
// NULL,
// NULL,
// { "bn.mac2",
//   NULL }
//};
//
//static const struct ba_insn_equiv ba2_b_mul2 = {
// "b.mul2", EQFLAG_DISAS,
// NULL,
// NULL,
// { "bn.mul2",
//   NULL }
//};

static const struct ba_insn_equiv ba2_b_mulhu = {
 "b.mulhu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.mulhu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mulh = {
 "b.mulh", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.mulh",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mod = {
 "b.mod", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.mod",
   NULL }
};

static const struct ba_insn_equiv ba2_b_modu = {
 "b.modu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.modu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_aadd = {
 "b.aadd", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.aadd",
   NULL }
};

static const struct ba_insn_equiv ba2_b_cmpxchg = {
 "b.cmpxchg", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.cmpxchg",
   NULL }
};


static const struct ba_insn_equiv ba2_b_slli = {
 "b.slli", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.slli",
   NULL }
};

static const struct ba_insn_equiv ba2_b_srli = {
 "b.srli", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.srli",
   NULL }
};

static const struct ba_insn_equiv ba2_b_srai = {
 "b.srai", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.srai",
   NULL }
};

static const struct ba_insn_equiv ba2_b_rori = {
 "b.rori", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.rori",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bgeui = {
 "b.bgeui", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bgeui",
   "bw.bgeui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bgtui = {
 "b.bgtui", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bgtui",
   "bw.bgtui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bleui = {
 "b.bleui", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bleui",
   "bw.bleui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bltui = {
 "b.bltui", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bltui",
   "bw.bltui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_beq = {
 "b.beq", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.beq",
   "bw.beq",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bne = {
 "b.bne", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bne",
   "bw.bne",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bges = {
 "b.bges", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bges",
   "bw.bges",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bgts = {
 "b.bgts", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bgts",
   "bw.bgts",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bgeu = {
 "b.bgeu", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bgeu",
   "bw.bgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bgtu = {
 "b.bgtu", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "bg.bgtu",
   "bw.bgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bles = {
 "b.bles", EQFLAG_NODISAS | EQFLAG_LRELAX,
 "rA,rB,C",
 "rB,rA,C",
 { "bg.bges",
   "bw.bges",
   NULL }
};

static const struct ba_insn_equiv ba2_b_blts = {
 "b.blts", EQFLAG_NODISAS | EQFLAG_LRELAX,
 "rA,rB,C",
 "rB,rA,C",
 { "bg.bgts",
   "bw.bgts",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bleu = {
 "b.bleu", EQFLAG_NODISAS | EQFLAG_LRELAX,
 "rA,rB,C",
 "rB,rA,C",
 { "bg.bgeu",
   "bw.bgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_bltu = {
 "b.bltu", EQFLAG_NODISAS | EQFLAG_LRELAX,
 "rA,rB,C",
 "rB,rA,C",
 { "bg.bgtu",
   "bw.bgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_bg_bles = {
 "bg.bles", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "bg.bges",
   NULL }
};

static const struct ba_insn_equiv ba2_bg_blts = {
 "bg.blts", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "bg.bgts",
   NULL }
};

static const struct ba_insn_equiv ba2_bg_bleu = {
 "bg.bleu", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "bg.bgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_bg_bltu = {
 "bg.bltu", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "bg.bgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_bw_bles = {
 "bw.bles", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "bw.bges",
   NULL }
};

static const struct ba_insn_equiv ba2_bw_blts = {
 "bw.blts", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "bw.bgts",
   NULL }
};

static const struct ba_insn_equiv ba2_bw_bleu = {
 "bw.bleu", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "bw.bgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_bw_bltu = {
 "bw.bltu", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "bw.bgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mfspr = {
 "b.mfspr", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.mfspr",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mtspr = {
 "b.mtspr", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.mtspr",
   NULL }
};

static const struct ba_insn_equiv ba2_b_trap = {
 "b.trap", EQFLAG_DISAS,
 "I",
 "r0,I",
 { "bt.movi",
   NULL }
};

static const struct ba_insn_equiv ba2_bt_trap = {
 "bt.trap", EQFLAG_DISAS,
 "I",
 "r0,I",
 { "bt.movi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_nop = {
 "b.nop", EQFLAG_DISAS,
 "I",
 "r0,I",
 { "bt.addi",
   NULL }
};

static const struct ba_insn_equiv ba2_bt_nop = {
 "bt.nop", EQFLAG_NODISAS,
 "I",
 "r0,I",
 { "bt.addi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_rfe = {
 "b.rfe", EQFLAG_DISAS,
 "",
 "r0,r0",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_bt_rfe = {
 "bt.rfe", EQFLAG_NODISAS,
 "",
 "r0,r0",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_b_ei = {
 "b.ei", EQFLAG_DISAS,
 "",
 "r0,r1",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_bt_ei = {
 "bt.ei", EQFLAG_NODISAS,
 "",
 "r0,r1",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_b_di = {
 "b.di", EQFLAG_DISAS,
 "",
 "r0,r2",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_bt_di = {
 "bt.di", EQFLAG_NODISAS,
 "",
 "r0,r2",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sys = {
 "b.sys", EQFLAG_DISAS,
 "",
 "r0,r3",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_bt_sys = {
 "bt.sys", EQFLAG_NODISAS,
 "",
 "r0,r3",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_b_addci = {
 "b.addci", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.addci",
   NULL }
};

static const struct ba_insn_equiv ba2_b_addic = {
 "b.addic", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.addci",
   NULL }
};

static const struct ba_insn_equiv ba2_bw_addic = {
 "bw.addic", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.addci",
   NULL }
};

static const struct ba_insn_equiv ba2_b_divi = {
 "b.divi", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.divi",
   NULL }
};

static const struct ba_insn_equiv ba2_b_divui = {
 "b.divui", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.divui",
   NULL }
};

static const struct ba_insn_equiv ba2_b_muli = {
 "b.muli", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.muli",
   NULL }
};

static const struct ba_insn_equiv ba2_b_movhi = {
 "b.movhi", EQFLAG_NODISAS,
 "rA,I",
 "rA,r0,I<<16",
 { "bw.ori",
   "bw.addi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_movi = {
 "l.movi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bt.movi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_addi = {
 "l.addi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { //"bt.addi",
   "bn.addi",
   "bg.addi",
   "bw.addi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_xori = {
 "l.xori", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.xori",
   NULL }
};

static const struct ba_insn_equiv ba2_l_mov = {
 "l.mov", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_l_add = {
 "l.add", EQFLAG_NODISAS,
 NULL,
 NULL,
 { //"bt.add",
   "bn.add",
   NULL }
};

static const struct ba_insn_equiv ba2_l_j = {
 "l.j", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bt.j",
   "bn.j",
   "bg.j",
   "bw.j",
   NULL }
};

static const struct ba_insn_equiv ba2_l_jr = {
 "l.jr", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.jr",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sb = {
 "l.sb", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sb",
   "bg.sb",
   "bw.sb",
   NULL }
};

static const struct ba_insn_equiv ba2_l_lbz = {
 "l.lbz", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.lbz",
   "bg.lbz",
   "bw.lbz",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sh = {
 "l.sh", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sh",
   "bg.sh",
   "bw.sh",
   NULL }
};

static const struct ba_insn_equiv ba2_l_lhz = {
 "l.lhz", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.lhz",
   "bg.lhz",
   "bw.lhz",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sw = {
 "l.sw", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sw",
   "bg.sw",
   "bw.sw",
   NULL }
};

static const struct ba_insn_equiv ba2_l_lwz = {
 "l.lwz", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.lwz",
   "bg.lwz",
   "bw.lwz",
   NULL }
};

static const struct ba_insn_equiv ba2_l_lws = {
 "l.lws", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.lws",
   "bg.lws",
   "bw.lws",
   NULL }
};

static const struct ba_insn_equiv ba2_l_cmov = {
 "l.cmov", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.cmov",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sd = {
 "l.sd", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sd",
   "bg.sd",
   "bw.sd",
   NULL }
};

static const struct ba_insn_equiv ba2_l_ld = {
 "l.ld", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.ld",
   "bg.ld",
   "bw.ld",
   NULL }
};

static const struct ba_insn_equiv ba2_l_andi = {
 "l.andi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.andi",
   "bw.andi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_ori = {
 "l.ori", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.ori",
   "bw.ori",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfeqi = {
 "l.sfeqi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfeqi",
   "bw.sfeqi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfnei = {
 "l.sfnei", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfnei",
   "bw.sfnei",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfgesi = {
 "l.sfgesi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfgesi",
   "bw.sfgesi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfgeui = {
 "l.sfgeui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfgeui",
   "bw.sfgeui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfgtsi = {
 "l.sfgtsi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfgtsi",
   "bw.sfgtsi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfgtui = {
 "l.sfgtui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfgtui",
   "bw.sfgtui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sflesi = {
 "l.sflesi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sflesi",
   "bw.sflesi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfleui = {
 "l.sfleui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfleui",
   "bw.sfleui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfltsi = {
 "l.sfltsi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfltsi",
   "bw.sfltsi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfltui = {
 "l.sfltui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfltui",
   "bw.sfltui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfeq = {
 "l.sfeq", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfeq",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfne = {
 "l.sfne", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfne",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfges = {
 "l.sfges", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfges",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfgeu = {
 "l.sfgeu", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfgts = {
 "l.sfgts", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfgts",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfgtu = {
 "l.sfgtu", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sfgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfles = {
 "l.sfles", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfges",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sflts = {
 "l.sflts", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgts",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfleu = {
 "l.sfleu", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sfltu = {
 "l.sfltu", EQFLAG_NODISAS,
 "rA,rB",
 "rB,rA",
 { "bn.sfgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_l_extbz = {
 "l.extbz", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.extbz",
   NULL }
};

static const struct ba_insn_equiv ba2_l_extbs = {
 "l.extbs", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.extbs",
   NULL }
};

static const struct ba_insn_equiv ba2_l_exthz = {
 "l.exthz", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.exthz",
   NULL }
};

static const struct ba_insn_equiv ba2_l_exths = {
 "l.exths", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.exths",
   NULL }
};

static const struct ba_insn_equiv ba2_l_ff1 = {
 "l.ff1", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.ff1",
   NULL }
};

static const struct ba_insn_equiv ba2_l_clz = {
 "l.clz", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.clz",
   NULL }
};

static const struct ba_insn_equiv ba2_l_beqi = {
 "l.beqi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.beqi",
   "bg.beqi",
   "bw.beqi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bnei = {
 "l.bnei", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bnei",
   "bg.bnei",
   "bw.bnei",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bgesi = {
 "l.bgesi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bgesi",
   "bg.bgesi",
   "bw.bgesi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bgtsi = {
 "l.bgtsi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bgtsi",
   "bg.bgtsi",
   "bw.bgtsi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_blesi = {
 "l.blesi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.blesi",
   "bg.blesi",
   "bw.blesi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bltsi = {
 "l.bltsi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bltsi",
   "bg.bltsi",
   "bw.bltsi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bf = {
 "l.bf", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bf",
   "bg.bf",
   "bw.bf",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bnf = {
 "l.bnf", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bnf",
   "bg.bnf",
   "bw.bnf",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bo = {
 "l.bo", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bo",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bno = {
 "l.bno", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bno",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bc = {
 "l.bc", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bc",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bnc = {
 "l.bnc", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.bnc",
   NULL }
};

static const struct ba_insn_equiv ba2_l_entri = {
 "l.entri", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.entri",
   NULL }
};

static const struct ba_insn_equiv ba2_l_reti = {
 "l.reti", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.reti",
   NULL }
};

static const struct ba_insn_equiv ba2_l_rtnei = {
 "l.rtnei", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.rtnei",
   NULL }
};

static const struct ba_insn_equiv ba2_l_jal = {
 "l.jal", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.jal",
   "bg.jal",
   "bw.jal",
   NULL }
};

static const struct ba_insn_equiv ba2_l_jalr = {
 "l.jalr", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.jalr",
   NULL }
};

static const struct ba_insn_equiv ba2_l_mlwz = {
 "l.mlwz", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.mlwz",
   NULL }
};

static const struct ba_insn_equiv ba2_l_msw = {
 "l.msw", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.msw",
   NULL }
};

static const struct ba_insn_equiv ba2_l_and = {
 "l.and", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.and",
   NULL }
};

static const struct ba_insn_equiv ba2_l_or = {
 "l.or", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.or",
   NULL }
};

static const struct ba_insn_equiv ba2_l_xor = {
 "l.xor", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.xor",
   NULL }
};

static const struct ba_insn_equiv ba2_l_nand = {
 "l.nand", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.nand",
   NULL }
};

static const struct ba_insn_equiv ba2_l_addc = {
 "l.addc", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.addc",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sub = {
 "l.sub", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sub",
   NULL }
};

static const struct ba_insn_equiv ba2_l_subb = {
 "l.subb", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.subb",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sll = {
 "l.sll", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sll",
   NULL }
};

static const struct ba_insn_equiv ba2_l_srl = {
 "l.srl", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.srl",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sra = {
 "l.sra", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.sra",
   NULL }
};

static const struct ba_insn_equiv ba2_l_ror = {
 "l.ror", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.ror",
   NULL }
};

static const struct ba_insn_equiv ba2_l_mul = {
 "l.mul", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.mul",
   NULL }
};

static const struct ba_insn_equiv ba2_l_div = {
 "l.div", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.div",
   NULL }
};

static const struct ba_insn_equiv ba2_l_divu = {
 "l.divu", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.divu",
   NULL }
};

static const struct ba_insn_equiv ba2_l_mac = {
 "l.mac", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.mac",
   NULL }
};

//static const struct ba_insn_equiv ba2_l_mac2 = {
// "l.mac2", EQFLAG_NODISAS,
// NULL,
// NULL,
// { "bn.mac2",
//   NULL }
//};
//
//static const struct ba_insn_equiv ba2_l_mul2 = {
// "l.mul2", EQFLAG_NODISAS,
// NULL,
// NULL,
// { "bn.mul2",
//   NULL }
//};

static const struct ba_insn_equiv ba2_l_mulh = {
 "l.mulh", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.mulh",
   NULL }
};

static const struct ba_insn_equiv ba2_l_mod = {
 "l.mod", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.mod",
   NULL }
};

static const struct ba_insn_equiv ba2_l_modu = {
 "l.modu", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.modu",
   NULL }
};

static const struct ba_insn_equiv ba2_l_slli = {
 "l.slli", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.slli",
   NULL }
};

static const struct ba_insn_equiv ba2_l_srli = {
 "l.srli", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.srli",
   NULL }
};

static const struct ba_insn_equiv ba2_l_srai = {
 "l.srai", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.srai",
   NULL }
};

static const struct ba_insn_equiv ba2_l_rori = {
 "l.rori", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bn.rori",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bgeui = {
 "l.bgeui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bgeui",
   "bw.bgeui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bgtui = {
 "l.bgtui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bgtui",
   "bw.bgtui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bleui = {
 "l.bleui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bleui",
   "bw.bleui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bltui = {
 "l.bltui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bltui",
   "bw.bltui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_beq = {
 "l.beq", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.beq",
   "bw.beq",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bne = {
 "l.bne", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bne",
   "bw.bne",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bges = {
 "l.bges", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bges",
   "bw.bges",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bgts = {
 "l.bgts", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bgts",
   "bw.bgts",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bgeu = {
 "l.bgeu", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bgeu",
   "bw.bgeu",
   NULL }
};

static const struct ba_insn_equiv ba2_l_bgtu = {
 "l.bgtu", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bg.bgtu",
   "bw.bgtu",
   NULL }
};

static const struct ba_insn_equiv ba2_l_nop = {
 "l.nop", EQFLAG_NODISAS,
 "I",
 "r0,I",
 { "bt.addi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_mfspr = {
 "l.mfspr", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.mfspr",
   NULL }
};

static const struct ba_insn_equiv ba2_l_mtspr = {
 "l.mtspr", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.mtspr",
   NULL }
};

static const struct ba_insn_equiv ba2_l_rfe = {
 "l.rfe", EQFLAG_NODISAS,
 "",
 "r0,r0",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_l_trap = {
 "l.trap", EQFLAG_NODISAS,
 "I",
 "r0,I",
 { "bt.movi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_sys = {
 "l.sys", EQFLAG_NODISAS,
 "",
 "r0,r3",
 { "bt.mov",
   NULL }
};

static const struct ba_insn_equiv ba2_l_addci = {
 "l.addci", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.addci",
   NULL }
};

static const struct ba_insn_equiv ba2_l_addic = {
 "l.addic", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.addci",
   NULL }
};

static const struct ba_insn_equiv ba2_l_divi = {
 "l.divi", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.divi",
   NULL }
};

static const struct ba_insn_equiv ba2_l_divui = {
 "l.divui", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.divui",
   NULL }
};

static const struct ba_insn_equiv ba2_l_muli = {
 "l.muli", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "bw.muli",
   NULL }
};

static const struct ba_insn_equiv ba2_l_movhi = {
 "l.movhi", EQFLAG_NODISAS,
 "rA,I",
 "rA,r0,I<<16",
 { "bw.ori",
   "bw.addi",
   NULL }
};

static const struct ba_insn_equiv ba2_f_add_s = {
 "f.add.s" , EQFLAG_DISAS,
 NULL,
 NULL,
 { "fn.add.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_sub_s = {
 "f.sub.s", EQFLAG_DISAS,
 NULL,
 NULL,
 { "fn.sub.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_mul_s = {
 "f.mul.s", EQFLAG_DISAS,
 NULL,
 NULL,
 { "fn.mul.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_div_s = {
 "f.div.s", EQFLAG_DISAS,
 NULL,
 NULL,
 { "fn.div.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_ftoi_s = {
 "f.ftoi.s", EQFLAG_DISAS,
 NULL,
 NULL,
 { "fn.ftoi.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_itof_s = {
 "f.itof.s", EQFLAG_DISAS,
 NULL,
 NULL,
 { "fn.itof.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_beq_s = {
 "f.beq.s", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "fg.beq.s",
   "fw.beq.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_bne_s = {
 "f.bne.s", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "fg.bne.s",
   "fw.bne.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_bge_s = {
 "f.bge.s", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "fg.bge.s",
   "fw.bge.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_bgt_s = {
 "f.bgt.s", EQFLAG_DISAS | EQFLAG_LRELAX,
 NULL,
 NULL,
 { "fg.bgt.s",
   "fw.bgt.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_ble_s = {
 "f.ble.s", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "fg.bge.s",
   "fw.bge.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_blt_s = {
 "f.blt.s", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "fg.bgt.s",
   "fw.bgt.s",
   NULL }
};

static const struct ba_insn_equiv ba2_fg_ble_s = {
 "fg.ble.s", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "fg.bge.s",
   NULL }
};

static const struct ba_insn_equiv ba2_fg_blt_s = {
 "fg.blt.s", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "fg.bgt.s",
   NULL }
};

static const struct ba_insn_equiv ba2_fw_ble_s = {
 "fw.ble.s", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "fw.bge.s",
   NULL }
};

static const struct ba_insn_equiv ba2_fw_blt_s = {
 "fw.blt.s", EQFLAG_NODISAS,
 "rA,rB,C",
 "rB,rA,C",
 { "fw.bgt.s",
   NULL }
};

static const struct ba_insn_equiv ba2_f_abs_s = {
 "f.abs.s", EQFLAG_DISAS,
 "rA,rB",
 "rA,rB,0x7fffffff",
 { "bw.andi",
   NULL }
};

static const struct ba_insn_equiv ba2_fw_abs_s = {
 "fw.abs.s", EQFLAG_NODISAS,
 "rA,rB",
 "rA,rB,0x7fffffff",
 { "bw.andi",
   NULL }
};

static const struct ba_insn_equiv ba2_lf_add_s = {
 "lf.add.s", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "fn.add.s",
   NULL }
};

static const struct ba_insn_equiv ba2_lf_sub_s = {
 "lf.sub.s", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "fn.sub.s",
   NULL }
};

static const struct ba_insn_equiv ba2_lf_mul_s = {
 "lf.mul.s", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "fn.mul.s",
   NULL }
};

static const struct ba_insn_equiv ba2_lf_div_s = {
 "lf.div.s", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "fn.div.s",
   NULL }
};

static const struct ba_insn_equiv ba2_lf_ftoi_s = {
 "lf.ftoi.s", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "fn.ftoi.s",
   NULL }
};

static const struct ba_insn_equiv ba2_lf_itof_s = {
 "lf.itof.s", EQFLAG_NODISAS,
 NULL,
 NULL,
 { "fn.itof.s",
   NULL }
};

static const struct ba_insn_equiv ba2_b_xaadd = {
 "b.xaadd", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.xaadd",
   NULL }
};

static const struct ba_insn_equiv ba2_b_xcmpxchg = {
 "b.xcmpxchg", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.xcmpxchg",
   NULL }
};

static const struct ba_insn_equiv ba2_b_lwza = {
 "b.lwza", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.lwza",
   NULL }
};

static const struct ba_insn_equiv ba2_b_swa = {
 "b.swa", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.swa",
   NULL }
};

static const struct ba_insn_equiv ba2_b_abs = {
 "b.abs", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.abs",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sqr = {
 "b.sqr", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sqr",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sqra = {
 "b.sqra", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sqra",
   NULL }
};

static const struct ba_insn_equiv ba2_b_neg = {
 "b.neg", EQFLAG_DISAS,
 "rD,rB",
 "rD,r0,rB",
 { "bn.subs",
   NULL }
};

/*
static const struct ba_insn_equiv ba2_f_abs_s = {
 "f.abs.s", EQFLAG_DISAS,
 "rA,rB",
 "rA,rB,0x7fffffff",
 { "bw.andi",
   NULL }
};
*/
static const struct ba_insn_equiv ba2_b_max = {
 "b.max", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.max",
   NULL }
};

static const struct ba_insn_equiv ba2_b_min = {
 "b.min", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.min",
   NULL }
};

static const struct ba_insn_equiv ba2_b_lim = {
 "b.lim", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.lim",
   NULL }
};

static const struct ba_insn_equiv ba2_b_macsu = {
 "b.macsu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.macsu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_macuu = {
 "b.macuu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.macuu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smactt = {
 "b.smactt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.smactt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smacbb = {
 "b.smacbb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.smacbb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smactb = {
 "b.smactb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.smactb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umactt = {
 "b.umactt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.umactt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umacbb = {
 "b.umacbb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.umacbb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umactb = {
 "b.umactb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.umactb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_msu = {
 "b.msu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.msu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_msus = {
 "b.msus", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.msus",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smultt = {
 "b.smultt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smultt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smultb = {
 "b.smultb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smultb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smulbb = {
 "b.smulbb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smulbb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smulwb = {
 "b.smulwb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smulwb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smulwt = {
 "b.smulwt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smulwt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umultt = {
 "b.umultt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umultt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umultb = {
 "b.umultb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umultb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umulbb = {
 "b.umulbb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umulbb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umulwb = {
 "b.umulwb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umulwb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umulwt = {
 "b.umulwt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umulwt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mulsu = {
 "b.mulsu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.mulsu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mulhsu = {
 "b.mulhsu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.mulhsu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mulhlsu = {
 "b.mulhlsu", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.mulhlsu",
   NULL }
};

static const struct ba_insn_equiv ba2_b_sllis = {
 "b.sllis", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.sllis",
   NULL }
};

static const struct ba_insn_equiv ba2_b_slls = {
 "b.slls", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bn.slls",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mulas = {
 "b.mulas", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.mulas",
   NULL }
};

static const struct ba_insn_equiv ba2_b_muluas = {
 "b.muluas", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.muluas",
   NULL }
};

static const struct ba_insn_equiv ba2_b_mulras = {
 "b.mulras", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.mulras",
   NULL }
};

static const struct ba_insn_equiv ba2_b_muluras = {
 "b.muluras", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.muluras",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smadtt = {
 "b.smadtt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smadtt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smadtb = {
 "b.smadtb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smadtb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smadbb = {
 "b.smadbb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smadbb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smadwb = {
 "b.smadwb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smadwb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_smadwt = {
 "b.smadwt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.smadwt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umadtt = {
 "b.umadtt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umadtt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umadtb = {
 "b.umadtb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umadtb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umadbb = {
 "b.umadbb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umadbb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umadwb = {
 "b.umadwb", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umadwb",
   NULL }
};

static const struct ba_insn_equiv ba2_b_umadwt = {
 "b.umadwt", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.umadwt",
   NULL }
};

static const struct ba_insn_equiv ba2_b_copdss = {
 "b.copdss", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.copdss",
   NULL }
};

static const struct ba_insn_equiv ba2_b_copd = {
 "b.copd", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.copd",
   NULL }
};

static const struct ba_insn_equiv ba2_b_cop = {
 "b.cop", EQFLAG_DISAS,
 NULL,
 NULL,
 { "bw.cop",
   NULL }
};


static const struct ba_insn_equiv *ba2_equiv[] = {
 &ba2_b_movi,
 &ba2_b_addi,
 &ba2_b_xori,
 &ba2_b_mov,
 &ba2_b_add,
 &ba2_b_adds,
 &ba2_b_subs,
 &ba2_b_macs,
 &ba2_b_j,
 &ba2_b_sb,
 &ba2_b_lbz,
 &ba2_b_sh,
 &ba2_b_lhz,
 &ba2_b_sw,
 &ba2_b_lwz,
 &ba2_b_lws,
 &ba2_b_sd,
 &ba2_b_ld,
 &ba2_b_andi,
 &ba2_b_ori,
 &ba2_b_sfeqi,
 &ba2_b_sfnei,
 &ba2_b_sfgesi,
 &ba2_b_sfgeui,
 &ba2_b_sfgtsi,
 &ba2_b_sfgtui,
 &ba2_b_sflesi,
 &ba2_b_sfleui,
 &ba2_b_sfltsi,
 &ba2_b_sfltui,
 &ba2_b_sfeq,
 &ba2_b_sfne,
 &ba2_b_sfges,
 &ba2_b_sfgeu,
 &ba2_b_sfgts,
 &ba2_b_sfgtu,
 &ba2_b_sfles,
 &ba2_b_sfleu,
 &ba2_b_sflts,
 &ba2_b_sfltu,
 &ba2_bn_sfles,
 &ba2_bn_sfleu,
 &ba2_bn_sflts,
 &ba2_bn_sfltu,
 &ba2_b_extbz,
 &ba2_b_extbs,
 &ba2_b_exthz,
 &ba2_b_exths,
 &ba2_b_ff1,
 &ba2_b_clz,
 &ba2_b_bitrev,
 &ba2_b_swab,
 &ba2_b_beqi,
 &ba2_b_bnei,
 &ba2_b_bgesi,
 &ba2_b_bgtsi,
 &ba2_b_blesi,
 &ba2_b_bltsi,
 &ba2_b_bf,
 &ba2_b_bnf,
 &ba2_b_bo,
 &ba2_b_bno,
 &ba2_b_bc,
 &ba2_b_bnc,
 &ba2_b_cov,
 &ba2_bn_cov,
 &ba2_b_entri,
 &ba2_b_reti,
 &ba2_b_rtnei,
 &ba2_b_return,
 &ba2_b_jalr,
 &ba2_b_jr,
 &ba2_b_jal,
 &ba2_b_jma,
 &ba2_b_jmal,
 &ba2_b_lma,
 &ba2_b_sma,
 &ba2_b_casei,
 &ba2_b_casewi,
 &ba2_b_ja,
 &ba2_b_mlwz,
 &ba2_b_msw,
 &ba2_b_and,
 &ba2_b_nand,
 &ba2_b_not,
 &ba2_bn_not,
 &ba2_b_or,
 &ba2_b_xor,
 &ba2_b_sub,
 &ba2_b_sll,
 &ba2_b_srl,
 &ba2_b_sra,
 &ba2_b_ror,
 &ba2_b_cmov,
 &ba2_b_mul,
 &ba2_b_div,
 &ba2_b_divu,
 &ba2_b_mac,
 &ba2_b_addc,
 &ba2_b_subb,
 &ba2_b_flb,
// &ba2_b_mac2,
// &ba2_b_mul2,
 &ba2_b_mulhu,
 &ba2_b_mulh,
 &ba2_b_mod,
 &ba2_b_modu,
 &ba2_b_aadd,
 &ba2_b_cmpxchg,
 &ba2_b_slli,
 &ba2_b_srli,
 &ba2_b_srai,
 &ba2_b_rori,
 &ba2_b_bgeui,
 &ba2_b_bgtui,
 &ba2_b_bleui,
 &ba2_b_bltui,
 &ba2_b_beq,
 &ba2_b_bne,
 &ba2_b_bges,
 &ba2_b_bgts,
 &ba2_b_bgeu,
 &ba2_b_bgtu,
 &ba2_b_bles,
 &ba2_b_blts,
 &ba2_b_bleu,
 &ba2_b_bltu,
 &ba2_bg_bles,
 &ba2_bg_blts,
 &ba2_bg_bleu,
 &ba2_bg_bltu,
 &ba2_bw_bles,
 &ba2_bw_blts,
 &ba2_bw_bleu,
 &ba2_bw_bltu,
 &ba2_b_mfspr,
 &ba2_b_mtspr,
 &ba2_b_trap,
 &ba2_bt_trap,
 &ba2_b_nop,
 &ba2_bt_nop,
 &ba2_b_rfe,
 &ba2_bt_rfe,
 &ba2_b_ei,
 &ba2_bt_ei,
 &ba2_b_di,
 &ba2_bt_di,
 &ba2_b_sys,
 &ba2_bt_sys,
 &ba2_b_addci,
 &ba2_b_addic,
 &ba2_bw_addic,
 &ba2_b_divi,
 &ba2_b_divui,
 &ba2_b_muli,
 &ba2_b_movhi,
 &ba2_b_xaadd,
 &ba2_b_xcmpxchg,
 &ba2_f_add_s,
 &ba2_f_sub_s,
 &ba2_f_mul_s,
 &ba2_f_div_s,
 &ba2_f_ftoi_s,
 &ba2_f_itof_s,
 &ba2_f_beq_s,
 &ba2_f_bne_s,
 &ba2_f_bge_s,
 &ba2_f_bgt_s,
 &ba2_f_ble_s,
 &ba2_f_blt_s,
 &ba2_fg_ble_s,
 &ba2_fg_blt_s,
 &ba2_fw_ble_s,
 &ba2_fw_blt_s,
 &ba2_f_abs_s,
 &ba2_fw_abs_s,

 &ba2_l_movi,
 &ba2_l_addi,
 &ba2_l_xori,
 &ba2_l_mov,
 &ba2_l_add,
 &ba2_l_j,
 &ba2_l_sb,
 &ba2_l_lbz,
 &ba2_l_sh,
 &ba2_l_lhz,
 &ba2_l_sw,
 &ba2_l_lwz,
 &ba2_l_lws,
 &ba2_l_sd,
 &ba2_l_cmov,
 &ba2_l_ld,
 &ba2_l_andi,
 &ba2_l_ori,
 &ba2_l_sfeqi,
 &ba2_l_sfnei,
 &ba2_l_sfgesi,
 &ba2_l_sfgeui,
 &ba2_l_sfgtsi,
 &ba2_l_sfgtui,
 &ba2_l_sflesi,
 &ba2_l_sfleui,
 &ba2_l_sfltsi,
 &ba2_l_sfltui,
 &ba2_l_sfeq,
 &ba2_l_sfne,
 &ba2_l_sfges,
 &ba2_l_sfgeu,
 &ba2_l_sfgts,
 &ba2_l_sfgtu,
 &ba2_l_sfles,
 &ba2_l_sfleu,
 &ba2_l_sflts,
 &ba2_l_sfltu,
 &ba2_l_extbz,
 &ba2_l_extbs,
 &ba2_l_exthz,
 &ba2_l_exths,
 &ba2_l_ff1,
 &ba2_l_clz,
 &ba2_l_beqi,
 &ba2_l_bnei,
 &ba2_l_bgesi,
 &ba2_l_bgtsi,
 &ba2_l_blesi,
 &ba2_l_bltsi,
 &ba2_l_jr,
 &ba2_l_bf,
 &ba2_l_bnf,
 &ba2_l_bo,
 &ba2_l_bno,
 &ba2_l_bc,
 &ba2_l_bnc,
 &ba2_l_entri,
 &ba2_l_reti,
 &ba2_l_rtnei,
 &ba2_l_jal,
 &ba2_l_jalr,
 &ba2_l_mlwz,
 &ba2_l_msw,
 &ba2_l_and,
 &ba2_l_nand,
 &ba2_l_or,
 &ba2_l_xor,
 &ba2_l_addc,
 &ba2_l_sub,
 &ba2_l_subb,
 &ba2_l_sll,
 &ba2_l_srl,
 &ba2_l_sra,
 &ba2_l_ror,
 &ba2_l_mul,
 &ba2_l_div,
 &ba2_l_divu,
 &ba2_l_mac,
// &ba2_l_mac2,
// &ba2_l_mul2,
 &ba2_l_mulh,
 &ba2_l_mod,
 &ba2_l_modu,
 &ba2_l_slli,
 &ba2_l_srli,
 &ba2_l_srai,
 &ba2_l_rori,
 &ba2_l_bgeui,
 &ba2_l_bgtui,
 &ba2_l_bleui,
 &ba2_l_bltui,
 &ba2_l_beq,
 &ba2_l_bne,
 &ba2_l_bges,
 &ba2_l_bgts,
 &ba2_l_bgeu,
 &ba2_l_bgtu,
 &ba2_l_mfspr,
 &ba2_l_mtspr,
 &ba2_l_trap,
 &ba2_l_nop,
 &ba2_l_rfe,
 &ba2_l_sys,
 &ba2_l_addci,
 &ba2_l_addic,
 &ba2_l_divi,
 &ba2_l_divui,
 &ba2_l_muli,
 &ba2_l_movhi,
 &ba2_lf_add_s,
 &ba2_lf_sub_s,
 &ba2_lf_mul_s,
 &ba2_lf_div_s,
 &ba2_lf_ftoi_s,
 &ba2_lf_itof_s,
 &ba2_b_lwza,
 &ba2_b_swa,
 &ba2_b_abs,
 &ba2_b_sqr,
 &ba2_b_sqra,
 &ba2_b_neg,
 &ba2_b_max,
 &ba2_b_min,
 &ba2_b_lim,
 &ba2_b_macsu,
 &ba2_b_macuu,
 &ba2_b_smactt,
 &ba2_b_smacbb,
 &ba2_b_smactb,
 &ba2_b_umactt,
 &ba2_b_umacbb,
 &ba2_b_umactb,
 &ba2_b_msu,
 &ba2_b_msus,
 &ba2_b_smultt,
 &ba2_b_smultb,
 &ba2_b_smulbb,
 &ba2_b_smulwb,
 &ba2_b_smulwt,
 &ba2_b_umultt,
 &ba2_b_umultb,
 &ba2_b_umulbb,
 &ba2_b_umulwb,
 &ba2_b_umulwt,
 &ba2_b_mulsu,
 &ba2_b_mulhsu,
 &ba2_b_mulhlsu,
 &ba2_b_sllis,
 &ba2_b_slls,
 &ba2_b_mulas,
 &ba2_b_muluas,
 &ba2_b_mulras,
 &ba2_b_muluras,
 &ba2_b_smadtt,
 &ba2_b_smadtb,
 &ba2_b_smadbb,
 &ba2_b_smadwb,
 &ba2_b_smadwt,
 &ba2_b_umadtt,
 &ba2_b_umadtb,
 &ba2_b_umadbb,
 &ba2_b_umadwb,
 &ba2_b_umadwt,
 &ba2_b_copdss,
 &ba2_b_copd,
 &ba2_b_cop,

 NULL };

#if !defined(HAS_EXECUTION)
static int ba_ba2_l_to_reloc(char c, int modifier) {
	switch(c) {
		case 'C': return BFD_RELOC_2;

		case 'O':
		case 'N':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL8_S0;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF8_S0;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_8_GOTPC;
			case BA_L_MOD_GP_MINUS:
				return BFD_RELOC_BA_GP_MINUS_8;
			case BA_L_MOD_GP_MINUS_HI:
				// XXX: return BFD_RELOC_BA_GP_MINUS;
			case BA_L_MOD_GP_MINUS_LO:
				// XXX: return BFD_RELOC_BA_GP_MINUS;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_8_PCREL_S0;
			case BA_L_MOD_TLS_GD:
				return BFD_RELOC_BA_TLS_GD_8_S0;
			case BA_L_MOD_TLS_LD:
				return BFD_RELOC_BA_TLS_LD_8_S0;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_8_S0;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_8_S0;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_8_S0;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_8_S0;
			case BA_L_MOD_DIFF:
				return BFD_RELOC_OPENRISC_8_DIFF_LSB;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC8_S0;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL8_S0;
			case BA_L_MOD_HIW:
				return BFD_RELOC_BA_8_HIW;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_8_LOW_S0;
			default:
				return BFD_RELOC_8_LSB;
			}
		case 'M':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL8_S1;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF8_S1;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_8_GOTPC_S1;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_8_PCREL_S1;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_8_S1;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_8_S1;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_8_S1;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_8_S1;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC8_S1;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL8_S1;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_8_LOW_S1;
			default:
				return BFD_RELOC_8_S1;
			}
		case 'K':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL8_S2;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF8_S2;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_8_GOTPC_S2;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_8_PCREL_S2;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_8_S2;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_8_S2;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_8_S2;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_8_S2;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC8_S2;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL8_S2;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_8_LOW_S2;
			default:
				return BFD_RELOC_8_S2;
			}
		case 'J':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL8_S3;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF8_S3;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_8_GOTPC_S3;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_8_PCREL_S3;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_8_S3;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_8_S3;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_8_S3;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_8_S3;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC8_S3;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL8_S3;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_8_LOW_S3;
			default:
				return BFD_RELOC_8_S3;
			}
		case 'Y':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL16_S0;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF16_S0;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_16_GOTPC;
			case BA_L_MOD_GP_MINUS:
				return BFD_RELOC_BA_GP_MINUS_16;
			case BA_L_MOD_GP_MINUS_HI:
				// XXX: return BFD_RELOC_BA_GP_MINUS;
			case BA_L_MOD_GP_MINUS_LO:
				// XXX: return BFD_RELOC_BA_GP_MINUS;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_16_PCREL_S0;
			case BA_L_MOD_TLS_GD:
				return BFD_RELOC_BA_TLS_GD_16_S0;
			case BA_L_MOD_TLS_LD:
				return BFD_RELOC_BA_TLS_LD_16_S0;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_16_S0;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_16_S0;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_16_S0;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_16_S0;
			case BA_L_MOD_DIFF:
				return BFD_RELOC_OPENRISC_16_DIFF_LSB;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC16_S0;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL16_S0;
			case BA_L_MOD_HIW:
				return BFD_RELOC_BA_16_HIW;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_16_LOW_S0;
			default:
				return BFD_RELOC_16_LSB;
			}
		case 'X':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL16_S1;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF16_S1;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_16_GOTPC_S1;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_16_PCREL_S1;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_16_S1;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_16_S1;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_16_S1;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_16_S1;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC16_S1;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL16_S1;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_16_LOW_S1;
			default:
				return BFD_RELOC_16_S1;
			}
		case 'W':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL16_S2;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF16_S2;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_16_GOTPC_S2;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_16_PCREL_S2;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_16_S2;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_16_S2;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_16_S2;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_16_S2;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC16_S2;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL16_S2;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_16_LOW_S2;
			default:
				return BFD_RELOC_16_S2;
			}
		case 'V':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL16_S3;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF16_S3;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_16_GOTPC_S3;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_16_PCREL_S3;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_16_S3;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_16_S3;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_16_S3;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_16_S3;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC16_S3;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL16_S3;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_16_LOW_S3;
			default:
				return BFD_RELOC_16_S3;
			}
		case 'h':
		case 'g':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL32_S0;
			case BA_L_MOD_HI_S:
				return BFD_RELOC_HI32_S;
			case BA_L_MOD_LO_S:
				return BFD_RELOC_LO32_S;
			case BA_L_MOD_HI:
				return BFD_RELOC_HI32;
			case BA_L_MOD_LO:
				return BFD_RELOC_LO32;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF32_S0;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_32_GOTPC;
			case BA_L_MOD_GP_MINUS:
				return BFD_RELOC_BA_GP_MINUS_32;
			case BA_L_MOD_GP_MINUS_HI:
				//XXX: return BFD_RELOC_BA_GP_MINUS;
			case BA_L_MOD_GP_MINUS_LO:
				//XXX: return BFD_RELOC_BA_GP_MINUS;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_32_PCREL_S0;
			case BA_L_MOD_TLS_GD:
				return BFD_RELOC_BA_TLS_GD_32_S0;
			case BA_L_MOD_TLS_LD:
				return BFD_RELOC_BA_TLS_LD_32_S0;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_32_S0;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_32_S0;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_32_S0;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_32_S0;
			case BA_L_MOD_DIFF:
				return BFD_RELOC_OPENRISC_32_DIFF_LSB;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC32_S0;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL32_S0;
			case BA_L_MOD_HIW:
				return BFD_RELOC_BA_32_HIW;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_32_LOW_S0;
			default:
				return BFD_RELOC_32_LSB;
			}
		case 'i':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL32_S1;
			case BA_L_MOD_HI_S:
				return BFD_RELOC_HI31_S;
			case BA_L_MOD_LO_S:
				return BFD_RELOC_LO31_S;
			case BA_L_MOD_HI:
				return BFD_RELOC_HI31;
			case BA_L_MOD_LO:
				return BFD_RELOC_LO31;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF32_S1;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_32_GOTPC_S1;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_32_PCREL_S1;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_32_S1;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_32_S1;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_32_S1;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_32_S1;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC32_S1;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL32_S1;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_32_LOW_S1;
			default:
				return BFD_RELOC_32_S1;
			}
		case 'w':
		case 'a':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL32_S2;
			case BA_L_MOD_HI_S:
				return BFD_RELOC_HI30_S;
			case BA_L_MOD_LO_S:
				return BFD_RELOC_LO30_S;
			case BA_L_MOD_HI:
				return BFD_RELOC_HI30;
			case BA_L_MOD_LO:
				return BFD_RELOC_LO30;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF32_S2;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_32_GOTPC_S2;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_32_PCREL_S2;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_32_S2;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_32_S2;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_32_S2;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_32_S2;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC32_S2;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL32_S2;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_32_LOW_S2;
			default:
				return BFD_RELOC_32_S2;
			}
		case 'v':
			switch(modifier) {
			case BA_L_MOD_GPREL:
				return BFD_RELOC_GPREL32_S3;
			case BA_L_MOD_HI_S:
				return BFD_RELOC_HI29_S;
			case BA_L_MOD_LO_S:
				return BFD_RELOC_LO29_S;
			case BA_L_MOD_HI:
				return BFD_RELOC_HI29;
			case BA_L_MOD_LO:
				return BFD_RELOC_LO29;
			case BA_L_MOD_GOTOFF:
				return BFD_RELOC_BA_GOTOFF32_S3;
			case BA_L_MOD_GOTPC:
				return BFD_RELOC_BA_32_GOTPC_S3;
			case BA_L_MOD_PCREL:
				return BFD_RELOC_BA_32_PCREL_S3;
			case BA_L_MOD_TLS_LDO:
				return BFD_RELOC_BA_TLS_LDO_32_S3;
			case BA_L_MOD_TLS_IE_GOTOFF:
				return BFD_RELOC_BA_TLS_IE_GOT_32_S3;
			case BA_L_MOD_TLS_IE_ABS:
				return BFD_RELOC_BA_TLS_IE_ABS_32_S3;
			case BA_L_MOD_TLS_LE:
				return BFD_RELOC_BA_TLS_LE_32_S3;
			case BA_L_MOD_GOT_FDESC:
				return BFD_RELOC_BA_GOT_FDESC32_S3;
			case BA_L_MOD_GOT_FDESC_VAL:
				return BFD_RELOC_BA_GOT_FDESC_VAL32_S3;
			case BA_L_MOD_LOW:
				return BFD_RELOC_BA_32_LOW_S3;
			default:
				return BFD_RELOC_32_S3;
			}
		case 'P':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_8_PLT;
			default:
				return BFD_RELOC_BA_8_PCREL_LSB;
			}
		case 'T':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_10_PLT;
			default:
				return BFD_RELOC_BA_10_PCREL_LSB;
			}
		case 'U':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_12_PLT;
			default:
				return BFD_RELOC_12_PCREL;
			}
		case 'S':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_12_PLT_1;
			default:
				return BFD_RELOC_12_PCREL_1;
			}
		case 'Z':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_16_PLT;
			default:
				return BFD_RELOC_BA_16_PCREL_LSB;
			}
		case 's':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_18_PLT;
			default:
				return BFD_RELOC_18_PCREL;
			}
		case 't':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_24_PLT;
			default:
				return BFD_RELOC_BA_24_PCREL_LSB;
			}
		case 'u':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_28_PLT;
			default:
				return BFD_RELOC_28_PCREL;
			}
		case 'z':
			switch(modifier) {
			case BA_L_MOD_PLT:
				return BFD_RELOC_BA_32_PLT;
			case BA_L_MOD_GOTPC:
			case BA_L_MOD_GOT:
				return BFD_RELOC_BA_32_GOTPC_FULL;
			default:
				return BFD_RELOC_BA_32_PCREL_LSB;
			}
		default: return BFD_RELOC_NONE;
	}
}
#else
static int ba_ba2_l_to_reloc(char c, int modifier) {
	return 0;
}
#endif

const struct ba_isa ba_ba2 = {
	ba_ba2_letters,
	ba_ba2_l_to_reloc,
	ba_ba2_opcodes,
	ba2_equiv,
	NULL,
	NULL,
};
