	.syntax unified
	.arm
	.text
	b start
	.space 0xB2 - 4
	.byte 0x96
	.org 0xC0
start:
	ldr sp, =0x03007F00
	ldr r0, =run_cases
	mov lr, pc
	bx r0
1:	b 1b
	.ltorg
