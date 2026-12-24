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
* Description:  CP/M-86 near-heap arena (__brk/sbrk/nheap*) inside DGROUP.
*
****************************************************************************/


#include "variety.h"
#include "seterrno.h"
#include <stddef.h>
#include <stdlib.h>
#include <malloc.h>
#include "rtdata.h"
#include "heap.h"
#include "heapacc.h"

/* TODO(#36): arena size is a compile-time constant; OPTION NEARHEAP= not yet
   wired. Extend loadcpm86.c + cmdcpm86.c for linker-driven sizing. */
#if defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__)
#define CPM_NEAR_ARENA_BYTES    4096u
#else
#define CPM_NEAR_ARENA_BYTES    36352u
#endif

static char __near cpm_near_arena[CPM_NEAR_ARENA_BYTES];

void _WCNEAR __cpm_heap_init( void );

void _WCNEAR __cpm_heap_init( void )
{
    _RWD_curbrk   = (unsigned)(void __near *)&cpm_near_arena[0];
    _RWD_amblksiz = 16u;
}

_WCRTLINK void_nptr __brk( unsigned brk_value )
{
    unsigned arena_end;
    unsigned old;

    arena_end = (unsigned)(void __near *)&cpm_near_arena[0] + CPM_NEAR_ARENA_BYTES;
    old = _RWD_curbrk;
    if( brk_value > arena_end || brk_value < old ) {
        lib_set_errno( ENOMEM );
        return( (void_nptr)~0U );
    }
    _RWD_curbrk = brk_value;
    return( (void_nptr)old );
}

_WCRTLINK void_nptr sbrk( int increment )
{
    unsigned new_brk;

    if( increment == 0 ) {
        return( (void_nptr)_RWD_curbrk );
    }
    new_brk = _RWD_curbrk + (unsigned)increment;
    if( (increment > 0 && new_brk < _RWD_curbrk)
     || (increment < 0 && new_brk > _RWD_curbrk) ) {
        lib_set_errno( ENOMEM );
        return( (void_nptr)~0U );
    }
    return( __brk( new_brk ) );
}

#if defined( _M_I86 )
_WCRTLINK void _fheapgrow( void )
{
}
#endif

#if defined(__SMALL_DATA__)
_WCRTLINK void _heapgrow( void )
{
    _nheapgrow();
}
#else
_WCRTLINK void _heapgrow( void )
{
    _fheapgrow();
}
#endif

_WCRTLINK void _nheapgrow( void )
{
    unsigned arena_end;
    unsigned avail;

    _AccessNHeap();
    arena_end = (unsigned)(void __near *)&cpm_near_arena[0] + CPM_NEAR_ARENA_BYTES;
    if( _RWD_curbrk < arena_end ) {
        avail = arena_end - _RWD_curbrk;
        if( avail > sizeof( heapblk ) + sizeof( freelist ) + TAG_SIZE ) {
            __ExpandDGROUP( avail );
        }
    }
    _ReleaseNHeap();
}

_WCRTLINK int _nheapshrink( void )
{
    return( _HEAPOK );
}

#if defined(__SMALL_DATA__)
_WCRTLINK int _heapshrink( void )
{
    return( _nheapshrink() );
}
#endif
