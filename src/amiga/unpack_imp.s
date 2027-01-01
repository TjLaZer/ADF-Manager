| Loader for programs crunched by ADF Manager with the Imploder's method. By TjLaZer 2026.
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

| Unpack a0 to a1, and leave a0 behind the packed piece. A piece is an IMP! file without its checksum, or 0, its length and the bytes.
| The Imploder's way: from the end to the beginning. d3 holds bits with a marker below them, a2 the tables of the piece.
| Follows the decruncher in Franck Charlet's imploder (BSD licence, see LICENSES).
	.macro	bit
	add.b	d3,d3
	bne.s	.Lb\@
	move.b	-(a3),d3
	addx.b	d3,d3
.Lb\@:
	.endm
unpack:	movem.l	d0-d6/a1-a6,-(sp)
	cmp.l	#0x494d5021,(a0)+
	bne	plain
	move.l	a0,a5
	move.l	(a0)+,d0		| size of the data
	move.l	(a0)+,d1		| where the packed bytes end
	subq.l	#4,a5
	lea	(a1,d0.l),a4
	lea	(a5,d1.l),a3
	move.l	a3,a2
	move.l	(a2)+,8(a5)		| the first 12 bytes were kept here
	move.l	(a2)+,4(a5)
	move.l	(a2)+,(a5)
	move.l	(a2)+,d2		| literals to begin with
	move.w	(a2)+,d3
	bmi.s	even
	subq.l	#1,a3
even:	lea	28(a2),a0
	move.l	a0,-(sp)
lits:	tst.l	d2
	beq.s	nolit
lit1:	move.b	-(a3),-(a4)
	subq.l	#1,d2
	bne.s	lit1
nolit:	cmp.l	a1,a4
	bls	unend
	moveq	#0,d4			| length of the match
	moveq	#0,d0			| column of the tables
len1:	bit
	bcc.s	len2
	addq.w	#1,d0
	cmp.w	#4,d0
	bne.s	len1
	moveq	#3,d0
	bit
	bcs.s	lenb
	moveq	#3,d1
	bsr	bits
	addq.w	#6,d5
	move.w	d5,d4
	bra.s	many
lenb:	move.b	-(a3),d4
	bra.s	many
len2:	move.w	d0,d4
	addq.w	#2,d4
many:	bit				| how many literals come after it
	bcs.s	many2
	bit
	addx.l	d2,d2
	bra.s	dist
many2:	bit
	bcs.s	many3
	move.b	lbits(pc,d0.w),d1
	bsr.s	bits
	addq.l	#2,d5
	bra.s	many4
many3:	move.b	lbits+4(pc,d0.w),d1
	bsr.s	bits
	moveq	#0,d2
	move.b	lbase(pc,d0.w),d2
many4:	add.l	d5,d2
dist:	sub.l	a5,a5
	bit
	bcc.s	dist3
	move.w	d0,d6
	add.w	d6,d6
	addq.w	#4,d0
	bit
	bcc.s	dist2
	addq.w	#8,d6
	addq.w	#4,d0
dist2:	move.w	(a2,d6.w),a5
dist3:	move.b	16(a2,d0.w),d1
	bsr.s	bits
	add.l	d5,a5
	lea	1(a4,a5.l),a5
copy:	move.b	-(a5),-(a4)
	subq.w	#1,d4
	bne.s	copy
	bra	lits
bits:	moveq	#0,d5			| d1 bits to d5
bits1:	bit
	addx.l	d5,d5
	subq.b	#1,d1
	bne.s	bits1
	rts
lbase:	.byte	6,10,10,18
lbits:	.byte	2,3,3,4,4,5,7,14
plain:	move.l	(a0)+,d0
	move.l	d0,d1
	beq.s	plain2
plain1:	move.b	(a0)+,(a1)+
	subq.l	#1,d1
	bne.s	plain1
plain2:	btst	#0,d0
	beq.s	unend1
	addq.l	#1,a0
	bra.s	unend1
unend:	move.l	(sp)+,a0
unend1:	movem.l	(sp)+,d0-d6/a1-a6
	rts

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
