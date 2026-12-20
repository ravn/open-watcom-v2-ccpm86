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
* Description:  CP/M-86 far-heap OS primitives (__AllocSeg/__GrowSeg/__FreeSeg).
*
****************************************************************************/


#include "dll.h"
#include "variety.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <i86.h>
#include "heap.h"
#include "tinycpm.h"

#define FIRST_FRL(s)        ((freelist __based(s) *)(BHEAP(s) + 1))

/* Base-page Extra group fields (DS-relative offsets 0x000C..0x0010). */
#define CPM86_BP_EXTRA_LEN  ((unsigned char __near *)0x000cU)
#define CPM86_BP_EXTRA_SEG  ((unsigned __near *)0x000fU)

static unsigned __cpm86_fh_base_seg = 0;
static unsigned __cpm86_fh_total_paras = 0;
static unsigned __cpm86_fh_used_paras = 0;

/* Sentinel in FAR_END (fhend.asm), placed after all FAR_DATA / FAR_BSS. */
extern unsigned char __far __cpm86_fh_data_end_marker;

struct __cpm86_mpb {
    unsigned start;
    unsigned min;
    unsigned max;
    unsigned pdadr;
    unsigned flags;
};

struct __cpm86_mfpb {
    unsigned start;
    unsigned pdadr;
};

static int      __cpm86_fh_dynamic = 0;
static unsigned __cpm86_fh_last_paras = 0;
static int      __cpm86_fh_fn128_seen = 0;

static unsigned __cpm86_fh_marker_paras( void )
{
    void __far *p = (void __far *)&__cpm86_fh_data_end_marker;
    unsigned    seg = _FP_SEG( p );
    unsigned    off = _FP_OFF( p );

    if( seg < __cpm86_fh_base_seg )
        return( 0 );
    return( (seg - __cpm86_fh_base_seg) + ((off + 1u + 15u) >> 4) );
}

static void __cpm86_fh_init( void )
{
    unsigned char __near *le;
    unsigned long         last_off;
    unsigned              data_paras;

    __cpm86_fh_base_seg = *CPM86_BP_EXTRA_SEG;
    data_paras = __cpm86_fh_marker_paras();

    le = CPM86_BP_EXTRA_LEN;
    last_off = (unsigned long)le[0]
             | ((unsigned long)le[1] << 8)
             | ((unsigned long)le[2] << 16);
    __cpm86_fh_total_paras = (unsigned)((last_off + 1) >> 4);
    __cpm86_fh_used_paras = data_paras < __cpm86_fh_total_paras
                          ? data_paras
                          : __cpm86_fh_total_paras;
}

static __segment __cpm86_fh_bdos_alloc( unsigned int amount )
{
    static struct __cpm86_mpb __near mpb;
    unsigned min_paras;
    unsigned bx;

    min_paras = (unsigned)((amount + sizeof( heapblk ) + 2 * TAG_SIZE + 15) >> 4);
    if( min_paras == 0 )
        min_paras = 1;
    if( min_paras >= PARAS_IN_64K )
        return( _NULLSEG );

    mpb.start = 0;
    mpb.min   = min_paras;
    mpb.max   = PARAS_IN_64K - 1;
    mpb.pdadr = 0;
    mpb.flags = 0;

    bx = _cpm_bdos_bx( BD_MALLOC, (unsigned)(void __near *)&mpb );
    if( bx == 0xFFFF ) {
        __cpm86_fh_fn128_seen = 1;
        return( _NULLSEG );
    }
    if( mpb.start == 0 )
        return( _NULLSEG );
    if( mpb.max >= PARAS_IN_64K )
        mpb.max = PARAS_IN_64K - 1;
    __cpm86_fh_last_paras = mpb.max;
    return( (__segment)mpb.start );
}

__segment __AllocSeg( unsigned int amount )
{
    unsigned    chunk_paras;
    unsigned    heaplen;
    __segment   seg;

    if( !__heap_enabled )
        return( _NULLSEG );

    chunk_paras = 0;
    if( __cpm86_fh_dynamic >= 0 ) {
        seg = __cpm86_fh_bdos_alloc( amount );
        if( seg != _NULLSEG ) {
            __cpm86_fh_dynamic = 1;
            chunk_paras = __cpm86_fh_last_paras;
        } else if( __cpm86_fh_fn128_seen ) {
            __cpm86_fh_dynamic = 1;
        } else if( __cpm86_fh_dynamic == 0 ) {
            __cpm86_fh_dynamic = -1;
        }
    }

    if( chunk_paras == 0 ) {
        if( __cpm86_fh_dynamic == 1 )
            return( _NULLSEG );
        if( __cpm86_fh_base_seg == 0 )
            __cpm86_fh_init();
        if( __cpm86_fh_used_paras >= __cpm86_fh_total_paras )
            return( _NULLSEG );

        chunk_paras = __cpm86_fh_total_paras - __cpm86_fh_used_paras;
        if( chunk_paras > PARAS_IN_64K )
            chunk_paras = PARAS_IN_64K;

        seg = (__segment)(__cpm86_fh_base_seg + __cpm86_fh_used_paras);
        __cpm86_fh_used_paras += chunk_paras;
    }

    heaplen = chunk_paras << 4;
    BHEAP( seg )->len = heaplen;
    BHEAP( seg )->prev.segm = _NULLSEG;
    BHEAP( seg )->next.segm = _NULLSEG;
    BHEAP( seg )->rover.offs = sizeof( heapblk );
    BHEAP( seg )->b4rover = 0;
    BHEAP( seg )->numalloc = 0;
    BHEAP( seg )->numfree = 1;
    BHEAP( seg )->freehead.len = 0;
    BHEAP( seg )->freehead.prev.offs = sizeof( heapblk );
    BHEAP( seg )->freehead.next.offs = sizeof( heapblk );
    BHEAP( seg )->largest_blk = heaplen - sizeof( heapblk ) - 2 * TAG_SIZE;
    FIRST_FRL( seg )->len = heaplen - sizeof( heapblk ) - 2 * TAG_SIZE;
    FIRST_FRL( seg )->prev.offs = offsetof( heapblk, freehead );
    FIRST_FRL( seg )->next.offs = offsetof( heapblk, freehead );
    SET_HEAP_END( seg, heaplen - 2 * TAG_SIZE );
    return( seg );
}

int __GrowSeg( __segment seg, unsigned int amount )
{
    (void)seg;
    (void)amount;
    return( 0 );
}

int __FreeSeg( __segment seg )
{
    static struct __cpm86_mfpb __near mfpb;

    /* The loader-owned Extra group is not an M_ALLOC segment. */
    if( __cpm86_fh_dynamic != 1 )
        return( -1 );

    mfpb.start = (unsigned)seg;
    mfpb.pdadr = 0;
    if( _cpm_bdos( BD_MFREE, (unsigned)(void __near *)&mfpb ) != 0 )
        return( -1 );
    return( 0 );
}

static int only_one_bit( size_t x )
{
    if( x == 0 )
        return( 0 );
    return( (x & (x - 1)) == 0 );
}

/*
 * Allocate a >64K huge block from BDOS M_ALLOC (fn 128) or Extra-group tail,
 * overriding OW's DOS haloc.c (which calls TinyAllocBlock / INT 21h).
 */
_WCRTLINK void_hptr halloc( long numb, size_t size )
{
    static struct __cpm86_mpb __near mpb;
    unsigned long amount;
    unsigned      num_of_paras;
    unsigned      rem;
    unsigned      seg;
    void_hptr     start;
    char _WCHUGE *hp;

    if( numb <= 0 )
        return( NULL );
    amount = (unsigned long)numb * (unsigned long)size;
    if( amount == 0 || amount >= 0x100000UL )
        return( NULL );
    if( amount > 0x10000UL && !only_one_bit( size ) )
        return( NULL );

    num_of_paras = (unsigned)((amount + 15UL) >> 4);
    seg = 0;

    if( __cpm86_fh_dynamic >= 0 ) {
        unsigned bx;

        mpb.start = 0;
        mpb.min   = num_of_paras;
        mpb.max   = num_of_paras;
        mpb.pdadr = 0;
        mpb.flags = 0;
        bx = _cpm_bdos_bx( BD_MALLOC, (unsigned)(void __near *)&mpb );
        if( bx != 0xFFFF && mpb.start != 0 ) {
            __cpm86_fh_dynamic = 1;
            seg = mpb.start;
        } else if( bx == 0xFFFF ) {
            __cpm86_fh_fn128_seen = 1;
            __cpm86_fh_dynamic = 1;
        } else if( __cpm86_fh_dynamic == 0 ) {
            __cpm86_fh_dynamic = -1;
        }
    }

    if( seg == 0 ) {
        if( __cpm86_fh_dynamic == 1 )
            return( NULL );
        if( __cpm86_fh_base_seg == 0 )
            __cpm86_fh_init();
        if( num_of_paras > __cpm86_fh_total_paras - __cpm86_fh_used_paras )
            return( NULL );
        seg = __cpm86_fh_base_seg + __cpm86_fh_used_paras;
        __cpm86_fh_used_paras += num_of_paras;
    }

    start = (void_hptr)_MK_FP( seg, 0 );
    hp = (char _WCHUGE *)start;
    rem = num_of_paras;
    while( rem > 0 ) {
        unsigned chunk = rem < 0x0800u ? (rem << 4) : 0x8000u;

        _fmemset( (void __far *)hp, 0, chunk );
        if( rem < 0x0800u )
            break;
        hp += chunk;
        rem -= 0x0800u;
    }
    return( start );
}

_WCRTLINK void hfree( void_hptr p )
{
    if( p != NULL )
        __FreeSeg( _FP_SEG( p ) );
}
