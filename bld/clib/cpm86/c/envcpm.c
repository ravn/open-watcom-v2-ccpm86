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
* Description:  CP/M-86 stubs/implementations for env, pid, cwd, signals.
*
****************************************************************************/


#include "variety.h"
#include "seterrno.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include <process.h>
#include <direct.h>
#include <signal.h>
#include "clibsupp.h"
#include "iomode.h"
#include "getcpdos.h"
#include "getltdos.h"
#include "tinycpm.h"

_WCRTDATA char      ** _WCDATA environ = NULL;
_WCRTDATA wchar_t   ** _WCDATA _wenviron = NULL;

_WCRTLINK char *getenv( const char *name )
{
    (void)name;
    return( NULL );
}

_WCRTLINK pid_t getpid( void )
{
    return( 1 );
}

_WCRTLINK char *getcwd( char *buf, size_t size )
{
    if( buf == NULL ) {
        if( size == 0 )
            size = 2;
        buf = malloc( size );
        if( buf == NULL ) {
            lib_set_errno( ENOMEM );
            return( NULL );
        }
    } else if( size == 0 ) {
        lib_set_errno( EINVAL );
        return( NULL );
    }
    buf[0] = '\0';
    return( buf );
}

_WCRTLINK __sig_func signal( int sig, __sig_func func )
{
    (void)sig;
    (void)func;
    return( (__sig_func)0 );
}

_WCRTLINK int __clib_set_binary( int handle )
{
    unsigned iomode_flags;

    __ChkTTYIOMode( handle );
    iomode_flags = __GetIOMode( handle );
    iomode_flags |= _BINARY;
    __SetIOMode( handle, iomode_flags );
    return( 0 );
}

_WCRTLINK int putch( int c )
{
    _cpm_conout( (unsigned char)c );
    return( c );
}

unsigned short dos_get_code_page( void )
{
    return( 0 );
}

unsigned short __far *dos_get_dbcs_lead_table( void )
{
    return( NULL );
}

_WCRTLINK int getche( void )
{
    int c = (int)_cpm_conin();

    if( c == '\r' )
        _cpm_conout( '\n' );
    return( c );
}

_WCRTLINK char *_fullpath( char *buf, const char *path, size_t size )
{
    size_t len;

    if( path == NULL )
        path = "";
    len = strlen( path ) + 1;
    if( buf == NULL ) {
        size_t alloc_sz = len > size ? len : size;

        buf = malloc( alloc_sz );
        if( buf == NULL ) {
            lib_set_errno( ENOMEM );
            return( NULL );
        }
    } else if( len > size ) {
        lib_set_errno( ERANGE );
        return( NULL );
    }
    memcpy( buf, path, len );
    return( buf );
}
