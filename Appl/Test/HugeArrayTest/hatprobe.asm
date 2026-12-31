COMMENT @%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%

PROJECT:	PC GEOS
MODULE:		HugeArray Test
FILE:		hatprobe.asm

DESCRIPTION:
	Call HugeArrayUnlock with known register values. C code cannot
	check that the routine preserves the registers and the flags.

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%@

include geos.def
include heap.def
include geode.def
include resource.def
include ec.def
include lmem.def
include chunkarr.def
include vm.def
include hugearr.def

; Register values before the call, the same as in hatint.h
HAT_REG_AX	equ	0x1a2b
HAT_REG_BX	equ	0x2b3c
HAT_REG_CX	equ	0x3c4d
HAT_REG_DX	equ	0x4d5e
HAT_REG_SI	equ	0x5e6f
HAT_REG_DI	equ	0x6f70
HAT_REG_BP	equ	0x7081

; Registers after the call, in the order of the pushes below
HATRegs	struct
    HR_es	word
    HR_ds	word
    HR_bp	word
    HR_di	word
    HR_si	word
    HR_dx	word
    HR_cx	word
    HR_bx	word
    HR_ax	word
    HR_flags	word
HATRegs	ends

global	HATUNLOCKPROBE:far

HATProbeCode	segment	resource

	SetGeosConvention

COMMENT @%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
		HATUnlockProbe
%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%

C DECLARATION:	extern void _far _pascal
		HATUnlockProbe(word blockSeg, word esSeg, word flagsIn,
			       HATRegs *regsP);

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%@
HATUNLOCKPROBE	proc	far	blockSeg:word, esSeg:word, flagsIn:word,
				regsP:fptr.HATRegs
		uses	si, di, ds, es
		.enter

		push	bp			; frame pointer for later
		push	flagsIn
		mov	ds, blockSeg
		mov	es, esSeg
		mov	ax, HAT_REG_AX
		mov	bx, HAT_REG_BX
		mov	cx, HAT_REG_CX
		mov	dx, HAT_REG_DX
		mov	si, HAT_REG_SI
		mov	di, HAT_REG_DI
		mov	bp, HAT_REG_BP
		popf
		call	HugeArrayUnlock

		pushf
		push	ax
		push	bx
		push	cx
		push	dx
		push	si
		push	di
		push	bp
		push	ds
		push	es
		cld

		mov	si, sp
		segmov	ds, ss			; ds:si = HATRegs on the stack
		mov	bp, ds:[si][size HATRegs]	; bp = frame pointer
		les	di, regsP
		mov	cx, (size HATRegs)/2
		rep	movsw
		add	sp, (size HATRegs) + 2	; registers and frame pointer

		.leave
		ret
HATUNLOCKPROBE	endp

	SetDefaultConvention

HATProbeCode	ends
