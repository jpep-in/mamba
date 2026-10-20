| Copyright (C) 2026  Jonathan Pepin
| SPDX-License-Identifier: GPL-3.0-or-later
|
| SHA-256 compression of one 64-byte block (FIPS 180-4, 6.2.2), for the
| 68000 and later, called by libsmb2's sha224-256.c (patch 0004).
|
| Why assembly: with signing in effect, libsmb2 checks the HMAC-SHA256 of
| every reply, READ data included. Compiled by GCC at -Os, the hash ran at
| 25.5 KB/s on an SE/30, which bounded the reading throughput
| (docs/en/notes/sm-11-read-throughput.md). Here the rotations are SWAP plus
| a shift of at most 7 bits, or a single shift, valid on the 68000; the
| eight working variables stay in registers, and one round per loop turn
| keeps the loop within the 256-byte instruction cache of the 68030.
|
| Calling convention: C, from GCC (Retro68), arguments on the stack:
|   void mamba_sha256_block(uint32_t H[8], const uint8_t block[64]);
| D0-D1/A0-A1 are scratch; D2-D7 and A3-A6, used here, are saved. The block
| holds big-endian words at an even address (word access suffices on the
| 68000). Stack frame: the message schedule W[0..63] (256 bytes), below
| a copy of the H pointer during the rounds.

	.text
	.even
	.globl	mamba_sha256_block

| One round. Arguments: the registers holding a..h (a to f in data
| registers for the logical operations, g and h in address registers).
| The new a goes into h's register and d receives d + T1; the loop then
| moves the variables down. D0 and D7 are temporaries, A4 accumulates T1
| then T1 + T2. A0 points at W[t], A1 at K[t], both advanced.
.macro	ROUND a, b, c, d, e, f, g, h
	move.l	\h,%a4
	adda.l	(%a1)+,%a4		| h + K[t]
	adda.l	(%a0)+,%a4		| + W[t]
	move.l	\e,%d0
	move.l	%d0,%d7
	ror.l	#6,%d7			| ROTR 6
	swap	%d0
	rol.l	#5,%d0			| ROTR 11
	eor.l	%d0,%d7
	move.l	\e,%d0
	rol.l	#7,%d0			| ROTR 25
	eor.l	%d0,%d7			| Sigma1(e)
	adda.l	%d7,%a4
	move.l	\f,%d0
	move.l	\g,%d7
	eor.l	%d7,%d0
	and.l	\e,%d0
	eor.l	%d7,%d0			| Ch(e,f,g) = g ^ (e & (f ^ g))
	adda.l	%d0,%a4			| T1
	move.l	%a4,%d0
	add.l	%d0,\d			| d + T1, the next e
	move.l	\a,%d0
	move.l	%d0,%d7
	ror.l	#2,%d7			| ROTR 2
	swap	%d0
	rol.l	#3,%d0			| ROTR 13
	eor.l	%d0,%d7
	move.l	\a,%d0
	swap	%d0
	ror.l	#6,%d0			| ROTR 22
	eor.l	%d0,%d7			| Sigma0(a)
	adda.l	%d7,%a4
	move.l	\a,%d0
	move.l	%d0,%d7
	and.l	\b,%d0			| a & b
	or.l	\b,%d7			| a | b
	and.l	\c,%d7
	or.l	%d0,%d7			| Maj(a,b,c) = (a & b) | (c & (a | b))
	adda.l	%d7,%a4			| T1 + T2, the next a
	move.l	%a4,\h
.endm

mamba_sha256_block:
	movem.l	%d2-%d7/%a3-%a6,-(%sp)
	lea	-256(%sp),%sp
	move.l	256+40+4(%sp),%a3	| H
	move.l	256+40+8(%sp),%a1	| block
	move.l	%sp,%a0			| W

	moveq	#15,%d0			| W[0..15]: the block's words
1:	move.l	(%a1)+,(%a0)+
	dbra	%d0,1b

	moveq	#47,%d7			| W[16..63]
2:	move.l	-8(%a0),%d0		| W[t-2]
	move.l	%d0,%d1
	swap	%d1
	ror.l	#1,%d1			| ROTR 17
	move.l	%d1,%d2
	ror.l	#2,%d2			| ROTR 19
	eor.l	%d2,%d1
	lsr.l	#8,%d0
	lsr.l	#2,%d0			| SHR 10
	eor.l	%d0,%d1			| sigma1
	add.l	-28(%a0),%d1		| + W[t-7]
	add.l	-64(%a0),%d1		| + W[t-16]
	move.l	-60(%a0),%d0		| W[t-15]
	move.l	%d0,%d2
	ror.l	#7,%d2			| ROTR 7
	move.l	%d0,%d3
	swap	%d3
	ror.l	#2,%d3			| ROTR 18
	eor.l	%d3,%d2
	lsr.l	#3,%d0			| SHR 3
	eor.l	%d0,%d2			| sigma0
	add.l	%d2,%d1
	move.l	%d1,(%a0)+
	dbra	%d7,2b

	move.l	%a3,-(%sp)		| H, taken back at the end
	movem.l	(%a3),%d1-%d6		| a..f in D1-D6
	move.l	24(%a3),%a5		| g
	move.l	28(%a3),%a6		| h
	lea	4(%sp),%a0		| W[0], past the copy of H
	lea	K(%pc),%a1		| K[0]
	lea	256(%a0),%a3		| end of W
4:	ROUND	%d1, %d2, %d3, %d4, %d5, %d6, %a5, %a6
	move.l	%a6,%d0			| the next a
	movea.l	%a5,%a6			| h = g
	movea.l	%d6,%a5			| g = f
	move.l	%d5,%d6			| f = e
	move.l	%d4,%d5			| e = d + T1
	move.l	%d3,%d4			| d = c
	move.l	%d2,%d3			| c = b
	move.l	%d1,%d2			| b = a
	move.l	%d0,%d1			| a = T1 + T2
	cmpa.l	%a3,%a0
	bne	4b

	move.l	(%sp)+,%a3		| H += a..h
	add.l	%d1,(%a3)+
	add.l	%d2,(%a3)+
	add.l	%d3,(%a3)+
	add.l	%d4,(%a3)+
	add.l	%d5,(%a3)+
	add.l	%d6,(%a3)+
	move.l	%a5,%d0
	add.l	%d0,(%a3)+
	move.l	%a6,%d0
	add.l	%d0,(%a3)+

	lea	256(%sp),%sp
	movem.l	(%sp)+,%d2-%d7/%a3-%a6
	rts

	.even
K:	.long	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5
	.long	0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5
	.long	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3
	.long	0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174
	.long	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc
	.long	0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da
	.long	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7
	.long	0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967
	.long	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13
	.long	0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85
	.long	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3
	.long	0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070
	.long	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5
	.long	0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3
	.long	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208
	.long	0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
