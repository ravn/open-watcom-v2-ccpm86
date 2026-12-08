;*****************************************************************************
;*
;*                            Open Watcom Project
;*
;* Copyright (c) 2002-2026 The Open Watcom Contributors. All Rights Reserved.
;*
;*  ========================================================================
;*
;*    This file contains Original Code and/or Modifications of Original
;*    Code as defined in and that are subject to the Sybase Open Watcom
;*    Public License version 1.0 (the 'License'). You may not use this file
;*    except in compliance with the License. BY USING THIS FILE YOU AGREE TO
;*    ALL TERMS AND CONDITIONS OF THE LICENSE. A copy of the License is
;*    provided with the Original Code and Modifications, and is also
;*    available at www.sybase.com/developer/opensource.
;*
;*    The Original Code and all software distributed under the License are
;*    distributed on an 'AS IS' basis, WITHOUT WARRANTY OF ANY KIND, EITHER
;*    EXPRESS OR IMPLIED, AND SYBASE AND ALL CONTRIBUTORS HEREBY DISCLAIM
;*    ALL SUCH WARRANTIES, INCLUDING WITHOUT LIMITATION, ANY WARRANTIES OF
;*    MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, QUIET ENJOYMENT OR
;*    NON-INFRINGEMENT. Please see the License for the specific language
;*    governing rights and limitations under the License.
;*
;*  ========================================================================
;*
;* Description:  CP/M-86 16-bit startup code (small, medium, compact, large).
;*
;*****************************************************************************

include langenv.inc
include mdef.inc
include xinit.inc

        name    cstart

        assume  nothing

DGROUP  group   BEGDATA,CONST,CONST2,_DATA,DATA,XIB,XI,XIE,YIB,YI,YIE,_BSS,STACK

; BEGTEXT holds the entry point _cstart_ at offset 0 (CP/M-86 .CMD enters at
; CS:0000 with DS=ES=data group and a 96-byte scratch stack). It immediately
; transfers to _TEXT so near calls to __InitRtns, __FiniRtns, and __CMain stay
; inside _TEXT regardless of code model.
BEGTEXT segment word public 'CODE'
        assume  cs:BEGTEXT, ds:DGROUP, ss:DGROUP
        public  _cstart_
        public  ___begtext
_cstart_:
if _MODEL and _BIG_CODE
        jmp     far ptr _cstart_body
else
        jmp     near ptr _cstart_body
endif
___begtext label byte
        nop
        nop
        nop
        nop
BEGTEXT ends

BEGDATA segment word public 'BEGDATA'
        db      100h dup(0)             ; CP/M-86 Base Page DS:0000..00FF
BEGDATA ends

CONST   segment word public 'DATA'
CONST   ends

CONST2  segment word public 'DATA'
CONST2  ends

_DATA   segment word public 'DATA'
        extrn   "C",_STACKLOW           : word
        extrn   "C",_STACKTOP           : word
        extrn   "C",__FPE_handler       : dword
        extrn   "C",_LpCmdLine          : dword
        extrn   "C",_LpPgmName          : dword
        extrn   __DOSseg__              : byte

        public  __nullarea
__nullarea      dw      16 dup(0101h)   ; null-pointer check area (outside Base Page)

; TODO(#39): CP/M-86 Base Page carries no argv[0]; CCP/M-86 environment at
; DS:2Ch may contain the program name but is not yet extracted.
_pgmname        db      0
_cmdline_buf    db      128 dup(0)      ; NUL-terminated copy of DS:0081h tail

        public  "C",_HShift
_HShift         db      12              ; huge-pointer normalization shift (real-mode)
_DATA   ends

DATA    segment word public 'DATA'
DATA    ends

_BSS    segment word public 'BSS'
        extrn   _edata                  : byte
        extrn   _end                    : byte
_BSS    ends

STACK_SIZE      equ     800h            ; 2 KB stack

STACK   segment para stack 'STACK'
        db      (STACK_SIZE) dup(?)
stktop  label   word
STACK   ends

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP, ss:DGROUP

        extrn   __CMain                 : near
        extrn   __InitRtns              : near
        extrn   __FiniRtns              : near
        extrn   __cpm_heap_init_        : near

        dw      ___begtext
        dw      __DOSseg__

_cstart_body proc near
        mov     ax, ds
        mov     es, ax
        mov     ss, ax
        mov     sp, offset DGROUP:stktop

        mov     bx, offset DGROUP:_end
        add     bx, 0Fh
        and     bl, 0F0h
        mov     _STACKLOW, bx
        mov     word ptr _STACKTOP, offset DGROUP:stktop

        ; Zero-fill BSS (loader allocates G-Min, writes only G-Length)
        cld
        mov     di, offset DGROUP:_edata
        mov     cx, offset DGROUP:_end
        sub     cx, di
        xor     al, al
        rep     stosb

        ; Copy CP/M-86 command tail (DS:0080h = length, DS:0081h.. = text)
        mov     cl, byte ptr ds:[80h]
        xor     ch, ch
        cmp     cx, 127
        jbe     tail_ok
        mov     cx, 127
tail_ok:
        mov     si, 81h
        mov     di, offset DGROUP:_cmdline_buf
        mov     word ptr _LpCmdLine+0, di
        mov     word ptr _LpCmdLine+2, ds
        rep     movsb
        xor     al, al
        stosb

        mov     ax, offset DGROUP:_pgmname
        mov     word ptr _LpPgmName+0, ax
        mov     word ptr _LpPgmName+2, ds

        mov     ax, offset __null_FPE_rtn
        mov     word ptr __FPE_handler, ax
        mov     word ptr __FPE_handler+2, cs

        call    __cpm_heap_init_

        xor     bp, bp
if _MODEL and _BIG_CODE
        push    bp
        mov     bp, sp
endif
        mov     ax, 0FFh
        call    __InitRtns
        jmp     __CMain
_cstart_body endp

        public  "C",__exit
__exit  proc    near
        push    ax
        xor     ax, ax
        mov     dx, FINI_PRIORITY_EXIT-1
        call    __FiniRtns
        pop     ax
        mov     dh, 0
        mov     dl, al
        mov     cl, 0                   ; BDOS P_TERM
        int     0E0h
__exit  endp

; __do_exit_with_msg_( char __far *msg : DX:AX, int rc : BX )
        public  __do_exit_with_msg_
__do_exit_with_msg_ proc near
        mov     sp, offset DGROUP:stktop
        push    bx
        push    ds
        mov     si, ax
        mov     ds, dx
msg_loop:
        lodsb
        test    al, al
        jz      msg_nl
        mov     dl, al
        mov     cl, 2                   ; BDOS C_WRITE
        push    si
        int     0E0h
        pop     si
        jmp     msg_loop
msg_nl:
        pop     ds
        mov     dl, 0Dh
        mov     cl, 2
        int     0E0h
        mov     dl, 0Ah
        mov     cl, 2
        int     0E0h
        pop     ax
        jmp     __exit
__do_exit_with_msg_ endp

__null_FPE_rtn proc far
        ret
__null_FPE_rtn endp

        public  __GETDS
__GETDS proc    near
        push    ax
        mov     ax, DGROUP
        mov     ds, ax
        pop     ax
        ret
__GETDS endp

_TEXT   ends
        end     _cstart_
