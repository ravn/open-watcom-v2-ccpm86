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
* Description:  CP/M-86 opendir/readdir/rewinddir/closedir via BDOS
*               F_SFIRST (17) and F_SNEXT (18).
*
****************************************************************************/


#include "variety.h"
#include "seterrno.h"
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <i86.h>
#include <dirent.h>
#include "tinycpm.h"

#define SECT            128

#define FCB_DRIVE       0
#define FCB_NAME        1
#define FCB_TYPE        9
#define FCB_EX          12
#define FCB_S2          14

static unsigned char __near cpm_dir_dma[SECT];

/*
 * DIR is typedef'd to struct dirent in <dirent.h>, so `de` MUST be first.
 * opendir() returns `&d->de` (same address as the allocated cpmdir_t), so
 * closedir() can free(dirp) directly while readdir() retains the search FCB.
 */
typedef struct {
    struct dirent de;
    unsigned char fcb[36];
    unsigned char first;
} cpmdir_t;

static void set_dir_dma( void )
{
    void __far *p = (void __far *)&cpm_dir_dma[0];

    _cpm_bdos( BD_SETDMASEG, _FP_SEG( p ) );
    _cpm_bdos( BD_SETDMA, _FP_OFF( p ) );
}

/*
 * Expand a DOS/Unix pattern into a CP/M 8.3 search FCB.
 * BDOS F_SFIRST/F_SNEXT only recognizes '?' per byte, never '*':
 *   "*.*"    -> "????????" "???"
 *   "*.DAT"  -> "????????" "DAT"
 *   "AB.C"   -> "AB      " "C  "
 * Empty path, ".", "./", "/", or bare "A:" enumerates all files ("???????????").
 */
static int pattern_to_fcb( const char *name, unsigned char *fcb )
{
    int         i;
    const char *p = name;

    memset( fcb, 0, 36 );
    memset( &fcb[FCB_NAME], ' ', 11 );

    if( p == NULL )
        p = "";
    if( p[0] == '.' && (p[1] == '\0' || p[1] == '/' || p[1] == '\\') )
        p = (p[1] == '\0') ? "" : p + 2;

    if( p[0] != '\0' && p[1] == ':' ) {
        char d = p[0];

        if( d >= 'a' && d <= 'z' )
            d = (char)(d - 0x20);
        if( d < 'A' || d > 'P' )
            return( -1 );
        fcb[FCB_DRIVE] = (unsigned char)(d - 'A' + 1);
        p += 2;
    }

    if( p[0] == '\0' || ((p[0] == '/' || p[0] == '\\') && p[1] == '\0') ) {
        memset( &fcb[FCB_NAME], '?', 11 );
        return( 0 );
    }

    i = 0;
    while( *p != '\0' && *p != '.' ) {
        char c = *p++;

        if( c == '*' ) {
            while( i < 8 )
                fcb[FCB_NAME + i++] = '?';
            while( *p != '\0' && *p != '.' )
                p++;
            break;
        }
        if( c >= 'a' && c <= 'z' )
            c = (char)(c - 0x20);
        if( i < 8 )
            fcb[FCB_NAME + i] = (unsigned char)c;
        i++;
    }

    if( *p == '.' ) {
        p++;
        i = 0;
        while( *p != '\0' ) {
            char c = *p++;

            if( c == '*' ) {
                while( i < 3 )
                    fcb[FCB_TYPE + i++] = '?';
                break;
            }
            if( c >= 'a' && c <= 'z' )
                c = (char)(c - 0x20);
            if( i < 3 )
                fcb[FCB_TYPE + i] = (unsigned char)c;
            i++;
        }
    }
    return( 0 );
}

_WCRTLINK DIR *opendir( const char *dirname )
{
    cpmdir_t *d = (cpmdir_t *)malloc( sizeof( cpmdir_t ) );

    if( d == NULL ) {
        lib_set_errno( ENOMEM );
        return( NULL );
    }
    if( pattern_to_fcb( dirname, d->fcb ) < 0 ) {
        free( d );
        lib_set_errno( ENOENT );
        return( NULL );
    }
    d->first = 1;
    d->de.d_first = 0;
    d->de.d_openpath = NULL;
    d->de.d_name[0] = '\0';
    return( &d->de );
}

/*
 * Single global BDOS cursor limitation: F_SFIRST/F_SNEXT shares one OS
 * search state, so directory scans must not be interleaved with other scans
 * or directory-modifying BDOS calls. Multi-extent files appear once because
 * only extent 0 (EX == 0 && S2 == 0) is reported.
 */
_WCRTLINK struct dirent *readdir( DIR *dirp )
{
    cpmdir_t      *d = (cpmdir_t *)dirp;
    unsigned char *ent;
    unsigned char  al;
    int            i;
    int            k;

    if( d == NULL ) {
        lib_set_errno( EBADF );
        return( NULL );
    }

    set_dir_dma();
    for( ;; ) {
        al = _cpm_fbdos( (unsigned char)(d->first ? BD_SFIRST : BD_SNEXT),
                         (void __far *)&d->fcb[0] );
        d->first = 0;
        if( al == 0xFF )
            return( NULL );

        ent = &cpm_dir_dma[(al & 3) * 32];
        /* Emit each multi-extent file only once (canonical extent 0). */
        if( ent[FCB_EX] != 0 || ent[FCB_S2] != 0 )
            continue;

        k = 0;
        for( i = 0; i < 8; i++ ) {
            char c = (char)(ent[FCB_NAME + i] & 0x7F);

            if( c == ' ' )
                break;
            d->de.d_name[k++] = c;
        }
        for( i = 0; i < 3; i++ ) {
            char c = (char)(ent[FCB_TYPE + i] & 0x7F);

            if( c == ' ' )
                break;
            if( i == 0 )
                d->de.d_name[k++] = '.';
            d->de.d_name[k++] = c;
        }
        d->de.d_name[k] = '\0';

        d->de.d_attr = 0;
        if( ent[FCB_TYPE + 0] & 0x80 )
            d->de.d_attr = (char)(d->de.d_attr | _A_RDONLY);
        if( ent[FCB_TYPE + 1] & 0x80 )
            d->de.d_attr = (char)(d->de.d_attr | _A_SYSTEM);
        if( ent[FCB_TYPE + 2] & 0x80 )
            d->de.d_attr = (char)(d->de.d_attr | _A_ARCH);
        d->de.d_time = 0;
        d->de.d_date = 0;
        d->de.d_size = 0;
        d->de.d_ino  = 0;
        return( &d->de );
    }
}

_WCRTLINK void rewinddir( DIR *dirp )
{
    if( dirp != NULL )
        ((cpmdir_t *)dirp)->first = 1;
}

_WCRTLINK int closedir( DIR *dirp )
{
    if( dirp == NULL ) {
        lib_set_errno( EBADF );
        return( -1 );
    }
    free( dirp );
    return( 0 );
}
