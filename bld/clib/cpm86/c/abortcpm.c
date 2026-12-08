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
* Description:  CP/M-86 portable ANSI signal(), raise(), and abort().
*
****************************************************************************/


#include "variety.h"
#include "seterrno.h"
#include <stdlib.h>
#include <signal.h>
#include "tinycpm.h"

static __sig_func _sig_table[_SIGMAX + 1] = {
    SIG_IGN,        /* unused   */
    SIG_DFL,        /* SIGABRT  */
    SIG_DFL,        /* SIGFPE   */
    SIG_DFL,        /* SIGILL   */
    SIG_DFL,        /* SIGINT   */
    SIG_DFL,        /* SIGSEGV  */
    SIG_DFL,        /* SIGTERM  */
    SIG_DFL,        /* SIGBREAK */
    SIG_IGN,        /* SIGUSR1  */
    SIG_IGN,        /* SIGUSR2  */
    SIG_IGN,        /* SIGUSR3  */
    SIG_DFL,        /* SIGIDIVZ */
    SIG_DFL         /* SIGIOVFL */
};

_WCRTLINK __sig_func signal( int sig, __sig_func func )
{
    __sig_func prev;

    if( sig < _SIGMIN || sig > _SIGMAX ) {
        lib_set_errno( EINVAL );
        return( SIG_ERR );
    }
    prev = _sig_table[sig];
    _sig_table[sig] = func;
    return( prev );
}

_WCRTLINK int raise( int sig )
{
    __sig_func func;

    if( sig < _SIGMIN || sig > _SIGMAX )
        return( -1 );

    func = _sig_table[sig];
    if( sig == SIGABRT && func == SIG_DFL ) {
        _cpm_reset( 1 );
        for( ;; )
            ;
    }
    if( func != SIG_IGN && func != SIG_DFL && func != SIG_ERR ) {
        /* ANSI C requires resetting to SIG_DFL before invoking custom handler. */
        _sig_table[sig] = SIG_DFL;
        (*func)( sig );
    }
    return( 0 );
}

_WCRTLINK _WCNORETURN void abort( void )
{
    raise( SIGABRT );
    _cpm_reset( 1 );
    for( ;; )
        ;
}
