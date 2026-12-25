	.text
	.align 2
	.globl main
	.type main,@function
main:
	pea .LC0
	jsr puts
	addq.l #4,%sp
	clr.l %d0
	rts
	.size main,.-main
	.section .rodata
.LC0:	.string "hello from lcc-syntax asm"
	.data
Lx:	.long 1
