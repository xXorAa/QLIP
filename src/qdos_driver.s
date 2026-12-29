.sect .text
        .extern _qlip_driver_open
        .extern _qlip_driver_close
        .extern _qlip_driver_io
        .extern _qlip_driver_connect
        .extern _qlip_driver_gethostbyname
        .extern _qlip_devslots
/* Preserve D4-D7/A3-A6. I/O callbacks must also preserve the channel
 * pointer A0: SMSQ/E accesses channel state after return and on ERR.NC.
 * Control calls preserve A1/A2 for QDOS retries. */
_qlip_driver_open:
        movem.l d4-d7/a3-a6,-(sp)
        jsr Lopen_core
        movem.l (sp)+,d4-d7/a3-a6
        rts
Lopen_core:
        move.l a0,a1
        moveq #0,d4
        move.w (a1)+,d4
        cmp.w #4,d4
        blt Lopen_notme
        cmp.w #79,d4
        bgt Lopen_notme
        moveq #0,d5
        move.l (a1),d6
        and.l #0xdfdfdfff,d6
        cmp.l #0x5443505f,d6
        bne Ltry_udp
        moveq #1,d5
        bra Lprefix_ok
Ltry_udp:
        cmp.l #0x5544505f,d6
        bne Ltry_sck
        moveq #2,d5
        bra Lprefix_ok
Ltry_sck:
        cmp.l #0x53434b5f,d6
        bne Lopen_notme
        moveq #3,d5
Lprefix_ok:
        cmp.l #3,d5
        beq LSck_open
        cmp.l #1,d3
        bhi Lopen_unsupported
        bra Lopen_reserve
LSck_open:
        cmp.w #4,d4
        bne Lopen_notme
        tst.l d3
        bne Lopen_unsupported
Lopen_reserve:
        lea _qlip_devslots,a2
        moveq #3,d6
Lfind_slot:
        tst.l (a2)
        beq Lreserve_slot
        lea 1252(a2),a2
        dbra d6,Lfind_slot
        moveq #-9,d0              
        rts
Lreserve_slot:
        move.l d3,d7
        movem.l a1/a2/d4/d5,-(sp)
        moveq #28,d1             
        move.w 0xc0,a4
        jsr (a4)
        movem.l (sp)+,a1/a2/d4/d5
        tst.l d0
        bne Lopen_return
        move.l a2,24(a0)
        move.l #1,(a2)
        move.l d5,4(a2)
        clr.l 88(a2)
        tst.l d7
        bne Lopen_state_ready
        move.l #6,88(a2)           /* anonymous socket, awaiting IP_CONNECT */
Lopen_state_ready:
        clr.w 92(a2)
        clr.w 94(a2)
        clr.w 96(a2)
        move.w #-1,98(a2)
        lea 8(a2),a4
        move.w d4,d6
        subq.w #1,d6
Lcopy_name:
        move.b (a1)+,(a4)+
        dbra d6,Lcopy_name
        clr.b (a4)
        lea 8(a2),a4
        and.b #223,(a4)
        and.b #223,1(a4)
        and.b #223,2(a4)
        moveq #0,d0
Lopen_return:
        rts
Lopen_unsupported:
        moveq #-19,d0
        rts
Lopen_notme:
        moveq #-7,d0             
        rts
_qlip_driver_close:
        movem.l d4-d7/a3-a6,-(sp)
        jsr Lclose_core
        movem.l (sp)+,d4-d7/a3-a6
        rts
Lclose_core:
        move.l 24(a0),a1
        clr.l (a1)              
        move.w 0xc2,a4
        jsr (a4)
        rts
_qlip_driver_io:
        movem.l d4-d7/a3-a6,-(sp)
        jsr Lio_core
        movem.l (sp)+,d4-d7/a3-a6
        rts
Lio_core:
        move.l 24(a0),a4        
        cmp.b #0,d0
        beq Lpending
        cmp.b #1,d0
        beq Lread_one
        cmp.b #5,d0
        beq Lwrite_one
        cmp.b #3,d0
        beq Lread_str
        cmp.b #7,d0
        beq Lwrite_str
        cmp.b #0x53,d0           
        beq Lip_recv
        cmp.b #0x51,d0           
        beq Lip_send
        cmp.b #0x59,d0
        beq Lip_connect
        cmp.b #0x5e,d0
        beq Lip_gethostbyname
        moveq #-19,d0           
        rts
Lip_connect:
        movem.l d1-d3/a0-a2,-(sp)
        move.l d3,-(sp)
        move.l d1,-(sp)
        move.l a2,-(sp)
        move.l 24(a0),-(sp)
        jsr _qlip_driver_connect
        lea 16(sp),sp
        movem.l (sp)+,d1-d3/a0-a2
        tst.l d0
        rts
Lip_gethostbyname:
        movem.l d1-d3/a0-a2,-(sp)
        move.l a2,-(sp)
        move.l a1,-(sp)
        move.l 24(a0),-(sp)
        jsr _qlip_driver_gethostbyname
        lea 12(sp),sp
        movem.l (sp)+,d1-d3/a0-a2
        tst.l d0
        rts
Lpending:
        move.w 94(a4),d0
        sub.w 96(a4),d0
        bgt Lok
        moveq #-1,d0
        rts
Lread_one:
        move.w 96(a4),d4
        cmp.w 94(a4),d4
        bge Lno_data
        lea 676(a4),a3
        move.b 0(a3,d4.w),d1
        addq.w #1,96(a4)
        moveq #0,d0
        rts
Lwrite_one:
        cmp.l #2,88(a4)
        bne Lno_data
        move.w 92(a4),d4
        cmp.w #576,d4
        bge Lno_data
        lea 100(a4),a3
        move.b d1,0(a3,d4.w)
        addq.w #1,92(a4)
Lok:
        moveq #0,d0
        rts
Lno_data:
        cmp.l #3,88(a4)
        beq Leof
        cmp.l #4,88(a4)
        beq Leof
        moveq #-1,d0
        rts
Leof:
        moveq #-10,d0
        rts
Lip_send:
        tst.l d1
        bne Lip_badparam
        tst.l d2
        bmi Lip_badparam
        moveq #1,d7
        moveq #0,d1
        bra Lwrite_str_loop
Lip_recv:
        tst.l d1
        bne Lip_badparam
        tst.l d2
        bmi Lip_badparam
        moveq #1,d7
        moveq #0,d1
        bra Lread_str_loop
Lip_badparam:
        moveq #-15,d0
        rts
Lwrite_str:
        /* QDOS IO.SSTRG uses a WORD length in D2. QLTerm leaves
         * the high word unchanged, as the historical ABI permits. */
        moveq #0,d4
        move.w d2,d4
        move.l d4,d2
        moveq #0,d7
        moveq #0,d1
Lwrite_str_loop:
        cmp.l #2,88(a4)
        bne Lno_data
        cmp.l d2,d1
        bge Lok
        move.w 92(a4),d4
        cmp.w #576,d4
        bge Lwrite_full
        lea 100(a4),a3
        move.b (a1)+,0(a3,d4.w)
        addq.w #1,92(a4)
        addq.l #1,d1
        bra Lwrite_str_loop
Lwrite_full:
        tst.l d7
        beq Lno_data
        tst.l d1
        bne Lok
        bra Lno_data
Lread_str:
        /* QDOS IO.FSTRG likewise takes a WORD length. */
        moveq #0,d4
        move.w d2,d4
        move.l d4,d2
        moveq #0,d7
        moveq #0,d1
Lread_str_loop:
        cmp.l d2,d1
        bge Lok
        move.w 96(a4),d4
        cmp.w 94(a4),d4
        bge Lread_empty
        lea 676(a4),a3
        move.b 0(a3,d4.w),(a1)+
        addq.w #1,96(a4)
        addq.l #1,d1
        bra Lread_str_loop
Lread_empty:
        tst.l d7
        beq Lno_data
        tst.l d1
        bne Lok
        cmp.l #3,88(a4)
        beq Lok
        bra Lno_data
