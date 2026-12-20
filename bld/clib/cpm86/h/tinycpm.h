/****************************************************************************
*
*                            Open Watcom Project
*
* Copyright (c) 2002-2026 The Open Watcom Contributors. All Rights Reserved.
*
*  ========================================================================
*
*    This file contains Original Code and/or Modifications of Original
*    Code as defined in and that are subject to the Sybase Open Watcom
*    Public License version 1.0 (the 'License'). You may not use this file
*    except in compliance with the License. BY USING THIS FILE YOU AGREE TO
*    ALL TERMS AND CONDITIONS OF THE LICENSE. A copy of the License is
*    provided with the Original Code and Modifications, and is also
*    available at www.sybase.com/developer/opensource.
*
*    The Original Code and all software distributed under the License are
*    distributed on an 'AS IS' basis, WITHOUT WARRANTY OF ANY KIND, EITHER
*    EXPRESS OR IMPLIED, AND SYBASE AND ALL CONTRIBUTORS HEREBY DISCLAIM
*    ALL SUCH WARRANTIES, INCLUDING WITHOUT LIMITATION, ANY WARRANTIES OF
*    MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, QUIET ENJOYMENT OR
*    NON-INFRINGEMENT. Please see the License for the specific language
*    governing rights and limitations under the License.
*
*  ========================================================================
*
* Description:  CP/M-86 BDOS (INT 0E0h) inline assembly wrappers.
*
****************************************************************************/


#ifndef _TINYCPM_H_INCLUDED
#define _TINYCPM_H_INCLUDED

/* BDOS function numbers (CP/M-86 / Concurrent CP/M-86). */
#define BD_TERM         0
#define BD_CONIN        1
#define BD_CONOUT       2
#define BD_VERSION      12
#define BD_OPEN         15
#define BD_CLOSE        16
#define BD_SFIRST       17
#define BD_SNEXT        18
#define BD_DELETE       19
#define BD_MAKE         22
#define BD_RENAME       23
#define BD_SETDMA       26
#define BD_ATTRIB       30
#define BD_READRAND     33
#define BD_WRITERND     34
#define BD_FILESIZE     35
#define BD_SETDMASEG    51
#define BD_GETTIME      105
#define BD_MALLOC       128
#define BD_MFREE        130

/* Raw BDOS gateway: CL = function, DX = near offset/value, AL = status. */
extern unsigned char _cpm_bdos( unsigned char fn, unsigned param );
#pragma aux _cpm_bdos =         \
    "int 0E0h"                  \
    __parm   [__cl] [__dx]      \
    __value  [__al]             \
    __modify __exact [__ax __bx __cx __dx __es];

/* Far-FCB BDOS gateway: loads DS from far pointer segment for compact/large. */
extern unsigned char _cpm_fbdos( unsigned char fn, void __far *fcb );
#pragma aux _cpm_fbdos =        \
    "push ds"                   \
    "push es"                   \
    "pop  ds"                   \
    "int  0E0h"                 \
    "pop  ds"                   \
    __parm   [__cl] [__es __dx] \
    __value  [__al]             \
    __modify __exact [__ax __bx __cx __dx __es];

/* BDOS gateway returning BX (used by M_ALLOC fn 128). */
extern unsigned _cpm_bdos_bx( unsigned char fn, unsigned param );
#pragma aux _cpm_bdos_bx =      \
    "int 0E0h"                  \
    __parm   [__cl] [__dx]      \
    __value  [__bx]             \
    __modify __exact [__ax __bx __cx __dx __es];

extern unsigned char _cpm_conin( void );
#pragma aux _cpm_conin =        \
    "mov cl,1"                  \
    "int 0E0h"                  \
    __value  [__al]             \
    __modify __exact [__ax __bx __cx __dx __es];

extern void _cpm_conout( int c );
#pragma aux _cpm_conout =       \
    "mov cl,2"                  \
    "int 0E0h"                  \
    __parm   [__dx]             \
    __modify __exact [__ax __bx __cx __es];

extern void _cpm_reset( unsigned char code );
#pragma aux _cpm_reset =        \
    "xor dh,dh"                 \
    "xor cl,cl"                 \
    "int 0E0h"                  \
    __parm   [__dl]             \
    __modify __exact [__ax __cx __dx];

extern unsigned _cpm_getds( void );
#pragma aux _cpm_getds =        \
    "mov ax,ds"                 \
    __value  [__ax]             \
    __modify __exact [__ax];

#endif
