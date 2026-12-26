	.syntax unified
	.arm
	.text
	b start
	.space 0xB2 - 4
	.byte 0x96
	.org 0xC0
start:
	ldr sp, =0x03007F00
	ldr r0, =ram_source              @ the canvas routines write to variables in their code
	ldr r1, =ram_start
	ldr r2, =ram_end
2:	ldr r3, [r0], #4
	str r3, [r1], #4
	cmp r1, r2
	blo 2b
	ldr r0, =run_cases
	mov lr, pc
	bx r0
1:	b 1b
	.ltorg
