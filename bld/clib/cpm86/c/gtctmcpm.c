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
* Description:  CP/M-86 __getctime() implementation via BDOS T_GET (fn 105).
*
****************************************************************************/


#include "variety.h"
#include <time.h>
#include "getctime.h"
#include "tinycpm.h"

struct _cpm_tod {
    unsigned short  day;        /* 1-based from 1978-01-01 */
    unsigned char   hour;       /* BCD */
    unsigned char   min;        /* BCD */
};

static int _bcd2( unsigned char b )
{
    return( (b >> 4) * 10 + (b & 0x0F) );
}

int _WCNEAR __getctime( struct tm *ti )
{
    static struct _cpm_tod __near tod;
    unsigned char                 secbcd;

    if( (_cpm_bdos( BD_VERSION, 0 ) & 0xFF) < 0x30 ) {
        ti->tm_sec   = 0;
        ti->tm_min   = 0;
        ti->tm_hour  = 0;
        ti->tm_mday  = 1;
        ti->tm_mon   = 0;
        ti->tm_year  = 70;
        ti->tm_isdst = 0;
        return( 0 );
    }

    tod.day  = 0;
    tod.hour = 0;
    tod.min  = 0;
    secbcd = _cpm_bdos( BD_GETTIME, (unsigned)(size_t)&tod );

    ti->tm_sec   = _bcd2( secbcd );
    ti->tm_min   = _bcd2( tod.min );
    ti->tm_hour  = _bcd2( tod.hour );
    ti->tm_mday  = tod.day ? tod.day : 1;
    ti->tm_mon   = 0;
    ti->tm_year  = 78;
    ti->tm_isdst = 0;
    return( 0 );
}
