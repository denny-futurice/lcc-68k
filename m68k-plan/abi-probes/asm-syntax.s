	.text
	.align 2
	.globl f
	.type f,@function
f:
	movem.l #0x3f00,-(%sp)
	move.l 28(%sp),%d0
	move.b 27(%sp),%d1
	extb.l %d1
	add.l %d1,%d0
	lea g,%a0
	move.l (%a0),%d2
	move.l %d2,(g+4)
	move.l 8(%a0,%d0.l*4),%d3
	cmp.l #100,%d0
	jlt .L1
	jra .L2
.L1:
	muls.l %d1,%d0
	divs.l %d1,%d0
	divsl.l %d1,%d2:%d3
	jbsr h
	move.l %a0,%d0
.L2:
	fmove.x 4(%sp),%fp0
	fadd.d #0x4008000000000000,%fp0
	fcmp.x %fp1,%fp0
	fjngt .L3
	fmove.l %fp0,%d0
.L3:
	fmovem.x #0xc,-(%sp)
	fmovem.x (%sp)+,#0x30
	movem.l (%sp)+,#0x00fc
	rts
	.size f,.-f
	.data
	.align 2
g:	.long 1, h
	.word 2
	.byte 3
	.ascii "ab\0"
	.single 1.5
	.double 2.5
	.extend 3.5
	.skip 3
	.comm cc,8,2
	.lcomm lc,4
	.section .rodata
.LC0:	.string "hi\n"
	.bss
	.space 8
