/****************************************************************************
*
*                            Open Watcom Project
*
* Copyright (c) 2026      The Open Watcom Contributors. All Rights Reserved.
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
* Description:  CP/M-86 clock() implementation replacing BIOS clockdos.c.
*
****************************************************************************/


#include "variety.h"
#include <time.h>
#include "getctime.h"
#include "rtinit.h"

static unsigned long _init_sec = 0;

/*
 * Read seconds since BDOS epoch via __getctime(). Subtract _init_sec before
 * multiplying by CLOCKS_PER_SEC so tm_mday * 86400000UL never overflows 32-bit.
 */
static unsigned long _WCNEAR _cpm_clock_sec( void )
{
    struct tm ti;

    __getctime( &ti );
    return( ((unsigned long)ti.tm_mday * 86400UL)
          + ((unsigned long)ti.tm_hour * 3600UL)
          + ((unsigned long)ti.tm_min * 60UL)
          + (unsigned long)ti.tm_sec );
}

static void _WCNEAR __clock_init( void )
{
    _init_sec = _cpm_clock_sec();
}

AXIN( __clock_init, INIT_PRIORITY_LIBRARY )

_WCRTLINK clock_t clock( void )
{
    unsigned long now = _cpm_clock_sec();

    if( now < _init_sec )
        return( (clock_t)0 );
    return( (clock_t)((now - _init_sec) * (unsigned long)CLOCKS_PER_SEC) );
}
