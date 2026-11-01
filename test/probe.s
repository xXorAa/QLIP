	.sect	.text
	.sect	.rom
	.sect	.data
	.sect	.bss

;gcc2_compiled
	.sect	.text
	.align 2
	.extern	 _probe
_probe:
	move.l a2,-(sp)
	move.l 8(sp),a2
	bsr __mt_free
	move.b (a2),d1
	ext.w d1
	move.w d1,a0
	add.l a0,d0
	move.l (sp)+,a2
	rts
