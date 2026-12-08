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
* Description:  CP/M-86 file status operations (access/stat/chmod/utime).
*
****************************************************************************/


#include "variety.h"
#include "seterrno.h"
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <io.h>
#include <sys/stat.h>
#include <utime.h>
#include "tinycpm.h"

#define SECT        128
#define FCB_TYPE    9
#define FCB_LRBC    32
#define FCB_R0      33

extern unsigned char __near          __cpm_bdos_fcb[36];
extern int _WCNEAR                   __cpm_os_has_lrbc( void );
extern void _WCNEAR                  __cpm_set_dma( void );
extern int _WCNEAR                   __cpm_name_to_fcb( const char *name, unsigned char __far *fcb );
extern unsigned char __far * _WCNEAR __cpm_dma_ptr( void );

static int stat_probe( const char *name, unsigned char *ent )
{
    unsigned char __far *dma;
    unsigned char        al;
    int                  i;

    if( name == NULL || __cpm_name_to_fcb( name, __cpm_bdos_fcb ) < 0 )
        return( -1 );
    __cpm_set_dma();
    al = _cpm_fbdos( BD_SFIRST, (void __far *)&__cpm_bdos_fcb[0] );
    if( al == 0xFF )
        return( 0 );
    dma = __cpm_dma_ptr() + (al & 3) * 32;
    for( i = 0; i < 32; i++ )
        ent[i] = dma[i];
    return( 1 );
}

_WCRTLINK int access( const char *name, int mode )
{
    unsigned char ent[32];

    if( stat_probe( name, ent ) != 1 ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }
    if( (mode & W_OK) && (ent[FCB_TYPE] & 0x80) ) {
        lib_set_errno( EACCES );
        return( -1 );
    }
    return( 0 );
}

_WCRTLINK int chmod( const char *name, mode_t pmode )
{
    if( name == NULL || __cpm_name_to_fcb( name, __cpm_bdos_fcb ) < 0 ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }
    if( pmode & S_IWRITE )
        __cpm_bdos_fcb[FCB_TYPE] &= 0x7F;
    else
        __cpm_bdos_fcb[FCB_TYPE] |= 0x80;
    if( _cpm_fbdos( BD_ATTRIB, (void __far *)&__cpm_bdos_fcb[0] ) == 0xFF ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }
    return( 0 );
}

_WCRTLINK int stat( const char *name, struct stat *buf )
{
    unsigned char ent[32];
    long          records;
    mode_t        perm;

    if( stat_probe( name, ent ) != 1 ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }

    __cpm_name_to_fcb( name, __cpm_bdos_fcb );
    _cpm_fbdos( BD_FILESIZE, (void __far *)&__cpm_bdos_fcb[0] );
    records = (long)__cpm_bdos_fcb[FCB_R0 + 0]
            | ((long)__cpm_bdos_fcb[FCB_R0 + 1] << 8)
            | ((long)__cpm_bdos_fcb[FCB_R0 + 2] << 16);

    memset( buf, 0, sizeof( *buf ) );
    buf->st_size = records * SECT;
    if( records > 0 && __cpm_os_has_lrbc() ) {
        __cpm_name_to_fcb( name, __cpm_bdos_fcb );
        __cpm_bdos_fcb[FCB_LRBC] = 0xFF;
        if( _cpm_fbdos( BD_OPEN, (void __far *)&__cpm_bdos_fcb[0] ) != 0xFF ) {
            unsigned char lrbc = __cpm_bdos_fcb[FCB_LRBC];
            _cpm_fbdos( BD_CLOSE, (void __far *)&__cpm_bdos_fcb[0] );
            if( lrbc != 0xFF )
                buf->st_size = (records - 1) * SECT + (lrbc == 0 ? SECT : lrbc);
        }
    }

    perm = S_IREAD;
    if( !(ent[FCB_TYPE] & 0x80) )
        perm |= S_IWRITE;
    if( (ent[FCB_TYPE + 0] & 0x7F) == 'C'
     && (ent[FCB_TYPE + 1] & 0x7F) == 'M'
     && (ent[FCB_TYPE + 2] & 0x7F) == 'D' )
        perm |= S_IEXEC;
    buf->st_mode = (mode_t)(S_IFREG | perm | (perm >> 3) | (perm >> 6));
    buf->st_nlink = 1;
    buf->st_dev = buf->st_rdev = 0;
    return( 0 );
}

_WCRTLINK int utime( const char *name, const struct utimbuf *times )
{
    unsigned char ent[32];

    (void)times;
    if( stat_probe( name, ent ) != 1 ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }
    return( 0 );
}
