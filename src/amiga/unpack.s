| Loader for programs crunched by ADF Manager. By TjLaZer 2026.
| 68000, position independent, any Kickstart. Assemble: m68k-linux-gnu-as -m68000 --register-prefix-optional
|
| Hunks of a crunched program:  0 this loader   1 packed data   2 room for the relocation list   3.. the original hunks, empty
| It unpacks into hunks 3.., relocates them, frees 1 and 2, and jumps to hunk 3 with every register and the stack as it found them.
	.text
start:	lea	-12(sp),sp		| room for the address to jump to and a return address
	movem.l	d0-d7/a0-a6,-(sp)
	lea	start-4(pc),a5
	bsr	next
	lea	4(a5),a0		| packed data
	bsr	next
	move.l	a5,a3			| relocation hunk
	lea	table(pc),a6
unhunk:	move.b	(a6)+,d6		| 0 empty hunk, 1 packed hunk, 2 end
	cmp.b	#2,d6
	beq.s	reloc
	bsr	next
	tst.b	d6
	beq.s	unhunk
	lea	4(a5),a1
	bsr.s	unpack
	bra.s	unhunk

reloc:	lea	4(a3),a1
	bsr.s	unpack
	lea	4(a3),a0
	move.l	a3,a5
	lea	table(pc),a6
rhunk:	cmp.b	#2,(a6)+
	beq	done
	bsr	next
group:	moveq	#0,d3			| number of the hunk pointed to, counted from 1; 0 ends
	move.b	(a0)+,d3
	lsl.w	#8,d3
	move.b	(a0)+,d3
	tst.w	d3
	beq.s	rhunk
	move.l	a3,a2
find:	move.l	(a2),d4
	lsl.l	#2,d4
	move.l	d4,a2
	subq.w	#1,d3
	bne.s	find
	addq.l	#4,d4			| where that hunk is now
	bsr.s	long
	move.l	d5,d3			| how many
	lea	4(a5),a1
rnext:	moveq	#0,d5
	move.b	(a0)+,d5
	beq.s	rbig
	add.l	d5,d5
	bra.s	radd
rbig:	bsr.s	long
radd:	add.l	d5,a1
	add.l	d4,(a1)
	subq.l	#1,d3
	bne.s	rnext
	bra.s	group

long:	moveq	#3,d7
long1:	lsl.l	#8,d5
	move.b	(a0)+,d5
	dbf	d7,long1
	rts

next:	move.l	(a5),d5			| a5: this hunk's link -> next hunk's link
	lsl.l	#2,d5
	move.l	d5,a5
	rts

| Unpack a0 to a1. Bits come from a byte in d0 with a marker bit below them.
unpack:	moveq	#-128,d0
	moveq	#-1,d2
lit:	bsr.s	gamma
lit1:	move.b	(a0)+,(a1)+
	subq.l	#1,d1
	bne.s	lit1
	add.b	d0,d0
	bne.s	bit1
	move.b	(a0)+,d0
	addx.b	d0,d0
bit1:	bcs.s	newoff
	bsr.s	gamma
copy:	lea	(a1,d2.l),a2
copy1:	move.b	(a2)+,(a1)+
	subq.l	#1,d1
	bne.s	copy1
	add.b	d0,d0
	bne.s	bit2
	move.b	(a0)+,d0
	addx.b	d0,d0
bit2:	bcc.s	lit
newoff:	bsr.s	gamma
	cmp.w	#257,d1
	beq.s	unend
	subq.l	#1,d1
	lsl.l	#8,d1
	moveq	#0,d2
	move.b	(a0)+,d2
	add.l	d1,d2
	not.l	d2			| -(offset)
	bsr.s	gamma
	addq.l	#1,d1
	bra.s	copy
unend:	rts

gamma:	moveq	#1,d1
gam1:	add.b	d0,d0
	bne.s	gam2
	move.b	(a0)+,d0
	addx.b	d0,d0
gam2:	bcs.s	unend
	add.b	d0,d0
	bne.s	gam3
	move.b	(a0)+,d0
	addx.b	d0,d0
gam3:	addx.l	d1,d1
	bra.s	gam1

done:	move.l	4.w,a6
	lea	start-4(pc),a4
	move.l	(a4),d5
	lsl.l	#2,d5
	move.l	(a3),(a4)		| unlink hunks 1 and 2
	move.l	d5,a1
	move.l	-(a1),d0
	jsr	-210(a6)		| FreeMem
	move.l	a3,a1
	move.l	-(a1),d0
	jsr	-210(a6)
	cmp.w	#37,20(a6)
	bcs.s	old
	jsr	-636(a6)		| CacheClearU, for 68020 and up
old:	move.l	(a4),d5
	lsl.l	#2,d5
	addq.l	#4,d5
	move.l	d5,68(sp)
| Programs that detach from the CLI pick themselves up from cli_Module, so while the program runs
| that has to be its own first hunk. The shell may remember this loader instead, so everything is
| put back when the program returns.
	bsr.s	cli
	beq.s	go
	move.l	a4,d1
	lsr.l	#2,d1
	cmp.l	60(a1),d1		| did this CLI load us?
	bne.s	go
	move.l	(a4),60(a1)
	clr.l	(a4)
	move.l	d5,60(sp)
	lea	back(pc),a0
	move.l	a0,64(sp)
	move.l	76(sp),68(sp)		| programs find their stack size above the return address
	movem.l	(sp)+,d0-d7/a0-a6
	rts
go:	movem.l	(sp)+,d0-d7/a0-a6
	addq.l	#8,sp
	rts

back:	addq.l	#4,sp
	movem.l	d0-d1/a0-a1/a6,-(sp)
	move.l	4.w,a6
	bsr.s	cli
	beq.s	gone
	lea	start-4(pc),a0
	move.l	60(a1),(a0)		| 0 when it has detached
	move.l	a0,d0
	lsr.l	#2,d0
	move.l	d0,60(a1)
gone:	movem.l	(sp)+,d0-d1/a0-a1/a6
	rts

cli:	sub.l	a1,a1			| a1: our CLI structure, or zero set when there is none
	jsr	-294(a6)		| FindTask
	move.l	d0,a1
	moveq	#0,d0
	cmp.b	#13,8(a1)		| a process?
	bne.s	nocli
	move.l	172(a1),d0
	lsl.l	#2,d0
	move.l	d0,a1
nocli:	tst.l	d0
	rts
	.even
table:
