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
* Description:  CP/M-86 BDOS FCB file and console I/O layer.
*
****************************************************************************/


#include "variety.h"
#include "seterrno.h"
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <io.h>
#include <fcntl.h>
#include <i86.h>
#include "iomode.h"
#include "qread.h"
#include "qwrite.h"
#include "lseek.h"
#include "close.h"
#include "tinycpm.h"

#define SECT            128
#define CPM_EOF         0x1A

#define FCB_DRIVE       0
#define FCB_NAME        1
#define FCB_TYPE        9
#define FCB_CR          32
#define FCB_LRBC        32
#define FCB_R0          33

/* Handles 0..4 are reserved by iomode.c (stdin/stdout/stderr/stdaux/stdprn). */
#define DISK_FIRST_FD   5
#define DISK_MAX        15

typedef struct {
    unsigned char   fcb[36];
    long            pos;
    long            len;
    unsigned char   used;
    unsigned char   text;
    unsigned char   readable;
    unsigned char   writable;
    unsigned char   append;
    unsigned char   wrote;
    unsigned char   ateof;
    unsigned char   is_con;
    unsigned char   open_lrbc;
    unsigned char   text_lf_pending;
} dfile_t;

static dfile_t __near       dfiles[DISK_MAX];
static unsigned char __near cpm_dma[SECT];
static dfile_t             *cache_fp = NULL;
static long                 cache_rec = 0;

unsigned char __near        __cpm_bdos_fcb[36];

/* Internal helpers shared with filecpm.c and public probe. */
int           os_reports_lrbc( void );
int _WCNEAR   __cpm_os_has_lrbc( void );
void _WCNEAR  __cpm_set_dma( void );
int _WCNEAR   __cpm_name_to_fcb( const char *name, unsigned char __far *fcb );
unsigned char __far * _WCNEAR __cpm_dma_ptr( void );
_WCRTLINK int _dos_commit( int handle );

int _WCNEAR __cpm_os_has_lrbc( void )
{
    static signed char cached = -1;
    if( cached < 0 )
        cached = (signed char)((_cpm_bdos( BD_VERSION, 0 ) & 0xFF) >= 0x30);
    return( cached );
}

int os_reports_lrbc( void )
{
    return( __cpm_os_has_lrbc() );
}

void _WCNEAR __cpm_set_dma( void )
{
    _cpm_bdos( BD_SETDMASEG, _FP_SEG( (void __far *)&cpm_dma[0] ) );
    _cpm_bdos( BD_SETDMA, (unsigned)(void __near *)&cpm_dma[0] );
}

unsigned char __far * _WCNEAR __cpm_dma_ptr( void )
{
    return( (unsigned char __far *)&cpm_dma[0] );
}

static void fcb_set_record( unsigned char __far *fcb, long rec )
{
    fcb[FCB_R0 + 0] = (unsigned char)(rec & 0xFF);
    fcb[FCB_R0 + 1] = (unsigned char)((rec >> 8) & 0xFF);
    fcb[FCB_R0 + 2] = (unsigned char)((rec >> 16) & 0xFF);
}

int _WCNEAR __cpm_name_to_fcb( const char *name, unsigned char __far *fcb )
{
    int         i;
    const char *p;

    p = name;
    for( i = 0; i < 36; i++ )
        fcb[i] = 0;
    for( i = FCB_NAME; i < FCB_NAME + 11; i++ )
        fcb[i] = ' ';

    if( p[0] != '\0' && p[1] == ':' ) {
        char d = p[0];
        if( d >= 'a' && d <= 'z' )
            d = (char)(d - 0x20);
        if( d < 'A' || d > 'P' )
            return( -1 );
        fcb[FCB_DRIVE] = (unsigned char)(d - 'A' + 1);
        p += 2;
    }

    i = 0;
    while( *p != '\0' && *p != '.' ) {
        char c = *p++;
        if( c >= 'a' && c <= 'z' )
            c = (char)(c - 0x20);
        if( i < 8 )
            fcb[FCB_NAME + i] = (unsigned char)c;
        i++;
    }
    if( i == 0 )
        return( -1 );

    if( *p == '.' ) {
        p++;
        i = 0;
        while( *p != '\0' ) {
            char c = *p++;
            if( c >= 'a' && c <= 'z' )
                c = (char)(c - 0x20);
            if( i < 3 )
                fcb[FCB_TYPE + i] = (unsigned char)c;
            i++;
        }
    }
    return( 0 );
}

static dfile_t *fd_to_file( int handle )
{
    int i = handle - DISK_FIRST_FD;
    if( i < 0 || i >= DISK_MAX || !dfiles[i].used )
        return( NULL );
    return( &dfiles[i] );
}

static dfile_t *find_open_writer( const dfile_t *fp )
{
    int i;
    for( i = 0; i < DISK_MAX; i++ ) {
        dfile_t *o = &dfiles[i];
        if( o == fp || !o->used || o->is_con || !o->wrote )
            continue;
        if( memcmp( &o->fcb[FCB_DRIVE], &fp->fcb[FCB_DRIVE], 1 + 11 ) == 0 )
            return( o );
    }
    return( NULL );
}

static int load_record( dfile_t *fp, long rec )
{
    unsigned char rc;

    if( cache_fp == fp && cache_rec == rec )
        return( 0 );

    if( !fp->wrote ) {
        dfile_t *w = find_open_writer( fp );
        if( w != NULL ) {
            if( cache_fp == w && cache_rec == rec )
                return( 0 );
            fcb_set_record( w->fcb, rec );
            __cpm_set_dma();
            rc = _cpm_fbdos( BD_READRAND, (void __far *)&w->fcb[0] );
            if( rc == 1 || rc == 4 ) {
                memset( cpm_dma, CPM_EOF, SECT );
                cache_fp = NULL;
                return( 1 );
            }
            if( rc != 0 ) {
                cache_fp = NULL;
                return( -1 );
            }
            cache_fp = w;
            cache_rec = rec;
            return( 0 );
        }
    }

    fcb_set_record( fp->fcb, rec );
    __cpm_set_dma();
    rc = _cpm_fbdos( BD_READRAND, (void __far *)&fp->fcb[0] );
    if( rc == 1 || rc == 4 ) {
        memset( cpm_dma, CPM_EOF, SECT );
        cache_fp = NULL;
        return( 1 );
    }
    if( rc != 0 ) {
        cache_fp = NULL;
        return( -1 );
    }
    cache_fp = fp;
    cache_rec = rec;
    return( 0 );
}

static long text_eof( dfile_t *fp )
{
    long records;
    long last;
    unsigned last_bytes;
    int  i;

    __cpm_set_dma();
    _cpm_fbdos( BD_FILESIZE, (void __far *)&fp->fcb[0] );
    records = (long)fp->fcb[FCB_R0 + 0]
            | ((long)fp->fcb[FCB_R0 + 1] << 8)
            | ((long)fp->fcb[FCB_R0 + 2] << 16);
    if( records == 0 )
        return( 0 );
    last = records - 1;
    if( load_record( fp, last ) != 0 )
        return( records * SECT );
    last_bytes = SECT;
    /* LRBC excludes zero-filled bytes past the final record data. */
    if( __cpm_os_has_lrbc() && fp->open_lrbc != 0xFF )
        last_bytes = fp->open_lrbc == 0 ? SECT : fp->open_lrbc;
    for( i = (int)last_bytes; i > 0; i-- ) {
        if( cpm_dma[i - 1] != CPM_EOF )
            break;
    }
    return( last * SECT + i );
}

static long disk_len( dfile_t *fp )
{
    long records;

    if( fp->text )
        return( text_eof( fp ) );
    __cpm_set_dma();
    _cpm_fbdos( BD_FILESIZE, (void __far *)&fp->fcb[0] );
    records = (long)fp->fcb[FCB_R0 + 0]
            | ((long)fp->fcb[FCB_R0 + 1] << 8)
            | ((long)fp->fcb[FCB_R0 + 2] << 16);
    if( records == 0 )
        return( 0 );
    if( __cpm_os_has_lrbc() && fp->open_lrbc != 0xFF ) {
        long lrbc = fp->open_lrbc;
        return( (records - 1) * SECT + (lrbc == 0 ? SECT : lrbc) );
    }
    return( records * SECT );
}

static unsigned iomode_flags_of( int mode )
{
    int      acc = mode & (O_RDONLY | O_WRONLY | O_RDWR);
    unsigned f = 0;

    if( acc == O_RDONLY || acc == O_RDWR )
        f |= _READ;
    if( acc == O_WRONLY || acc == O_RDWR )
        f |= _WRITE;
    if( mode & O_BINARY )
        f |= _BINARY;
    if( mode & O_APPEND )
        f |= _APPEND;
    return( f );
}

static int is_console_name( const char *name )
{
    static const char *const devs[] = { "CON", "CONIN$", "CONOUT$" };
    int d;

    for( d = 0; d < 3; d++ ) {
        const char *a = name;
        const char *b = devs[d];
        for( ;; ) {
            int ca = *a;
            int cb = *b;
            if( ca >= 'a' && ca <= 'z' )
                ca -= 'a' - 'A';
            if( ca != cb )
                break;
            if( ca == 0 )
                return( 1 );
            a++;
            b++;
        }
    }
    return( 0 );
}

_WCRTLINK int _sopen( const char *name, int mode, int shflag, ... )
{
    int      i;
    int      acc;
    dfile_t *fp;

    (void)shflag;
    if( name == NULL ) {
        lib_set_errno( EINVAL );
        return( -1 );
    }
    for( i = 0; i < DISK_MAX; i++ ) {
        if( !dfiles[i].used )
            break;
    }
    if( i >= DISK_MAX ) {
        lib_set_errno( EMFILE );
        return( -1 );
    }
    fp = &dfiles[i];
    fp->text_lf_pending = 0;

    if( is_console_name( name ) ) {
        acc = mode & (O_RDONLY | O_WRONLY | O_RDWR);
        fp->is_con    = 1;
        fp->readable  = (unsigned char)(acc == O_RDONLY || acc == O_RDWR);
        fp->writable  = (unsigned char)(acc == O_WRONLY || acc == O_RDWR);
        fp->append    = 0;
        fp->text      = 1;
        fp->wrote     = 0;
        fp->pos       = 0;
        fp->len       = 0;
        fp->ateof     = 0;
        fp->open_lrbc = 0xFF;
        fp->used      = 1;
        __SetIOMode( DISK_FIRST_FD + i, iomode_flags_of( mode ) | _ISTTY );
        return( DISK_FIRST_FD + i );
    }

    if( __cpm_name_to_fcb( name, fp->fcb ) < 0 ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }

    fp->is_con    = 0;
    acc = mode & (O_RDONLY | O_WRONLY | O_RDWR);
    fp->readable  = (unsigned char)(acc == O_RDONLY || acc == O_RDWR);
    fp->writable  = (unsigned char)(acc == O_WRONLY || acc == O_RDWR);
    fp->append    = (unsigned char)((mode & O_APPEND) != 0);
    fp->text      = (unsigned char)((mode & O_BINARY) == 0);
    fp->wrote     = 0;
    fp->pos       = 0;
    fp->len       = 0;
    fp->ateof     = 0;
    fp->open_lrbc = 0xFF;

    if( __cpm_os_has_lrbc() )
        fp->fcb[FCB_LRBC] = 0xFF;

    if( mode & O_TRUNC ) {
        if( (mode & O_CREAT) && (mode & O_EXCL) ) {
            if( _cpm_fbdos( BD_SFIRST, (void __far *)&fp->fcb[0] ) != 0xFF ) {
                lib_set_errno( EEXIST );
                return( -1 );
            }
        } else if( !(mode & O_CREAT)
          && _cpm_fbdos( BD_SFIRST, (void __far *)&fp->fcb[0] ) == 0xFF ) {
            lib_set_errno( ENOENT );
            return( -1 );
        }
        _cpm_fbdos( BD_DELETE, (void __far *)&fp->fcb[0] );
        if( _cpm_fbdos( BD_MAKE, (void __far *)&fp->fcb[0] ) == 0xFF ) {
            lib_set_errno( ENOSPC );
            return( -1 );
        }
    } else if( _cpm_fbdos( BD_OPEN, (void __far *)&fp->fcb[0] ) == 0xFF ) {
        if( !(mode & O_CREAT) ) {
            lib_set_errno( ENOENT );
            return( -1 );
        }
        if( _cpm_fbdos( BD_MAKE, (void __far *)&fp->fcb[0] ) == 0xFF ) {
            lib_set_errno( ENOSPC );
            return( -1 );
        }
    } else {
        if( (mode & O_CREAT) && (mode & O_EXCL) ) {
            lib_set_errno( EEXIST );
            return( -1 );
        }
        fp->open_lrbc = fp->fcb[FCB_LRBC];
        fp->fcb[FCB_CR] = 0;
        fp->len = disk_len( fp );
    }

    fp->used = 1;
    if( mode & O_APPEND )
        fp->pos = fp->len;
    __SetIOMode( DISK_FIRST_FD + i, iomode_flags_of( mode ) );
    return( DISK_FIRST_FD + i );
}

_WCRTLINK int open( const char *name, int mode, ... )
{
    int     pmode;
    va_list args;

    va_start( args, mode );
    pmode = va_arg( args, int );
    va_end( args );
    return( _sopen( name, mode, 0, pmode ) );
}

static unsigned con_read( unsigned char *out, unsigned len )
{
    unsigned n = 0;
    while( n < len ) {
        unsigned char ch = _cpm_conin();
        if( ch == CPM_EOF )
            break;
        if( ch == '\r' ) {
            _cpm_conout( '\n' );
            out[n++] = '\n';
            break;
        }
        out[n++] = ch;
    }
    return( n );
}

int _WCNEAR __qread( int handle, void *buffer, unsigned len )
{
    dfile_t       *fp;
    unsigned char *out;
    unsigned       total;

    out = (unsigned char *)buffer;
    total = 0;
    if( handle == STDIN_FILENO )
        return( (int)con_read( out, len ) );
    if( handle < DISK_FIRST_FD )
        return( 0 );

    fp = fd_to_file( handle );
    if( fp == NULL || !fp->readable )
        return( 0 );
    if( fp->is_con )
        return( (int)con_read( out, len ) );
    fp->ateof = 0;

    while( total < len ) {
        long     rec = fp->pos >> 7;
        unsigned off = (unsigned)(fp->pos & 127);
        unsigned avail = SECT - off;
        unsigned n = len - total;
        unsigned k;

        if( fp->pos >= fp->len ) {
            if( !fp->wrote ) {
                dfile_t *w = find_open_writer( fp );
                long     dl;
                if( w != NULL )
                    dl = w->len;
                else
                    dl = disk_len( fp );
                if( dl > fp->len )
                    fp->len = dl;
            }
            if( fp->pos >= fp->len ) {
                fp->ateof = 1;
                break;
            }
        }
        if( fp->len - fp->pos < (long)avail )
            avail = (unsigned)(fp->len - fp->pos);

        if( load_record( fp, rec ) != 0 ) {
            fp->ateof = 1;
            break;
        }
        if( n > avail )
            n = avail;
        if( fp->text ) {
            for( k = 0; k < n; k++ ) {
                if( cpm_dma[off + k] == CPM_EOF ) {
                    fp->ateof = 1;
                    break;
                }
            }
            n = k;
        }
        if( n == 0 )
            break;
        memcpy( out + total, &cpm_dma[off], n );
        total += n;
        fp->pos += n;
        if( fp->ateof )
            break;
    }
    return( (int)total );
}

static void con_write( const unsigned char *in, unsigned len )
{
    static int prev = -1;
    unsigned   i;

    for( i = 0; i < len; i++ ) {
        unsigned char c = in[i];
        if( c == '\n' && prev != '\r' )
            _cpm_conout( '\r' );
        _cpm_conout( c );
        prev = c;
    }
}

static int store_record( dfile_t *fp, long rec )
{
    fcb_set_record( fp->fcb, rec );
    __cpm_set_dma();
    if( _cpm_fbdos( BD_WRITERND, (void __far *)&fp->fcb[0] ) != 0 )
        return( -1 );
    cache_fp = fp;
    cache_rec = rec;
    return( 0 );
}

int _WCNEAR __qwrite( int handle, const void *buffer, unsigned len )
{
    const unsigned char *in;
    dfile_t             *fp;
    unsigned             total;

    in = (const unsigned char *)buffer;
    total = 0;
    if( handle == STDOUT_FILENO || handle == STDERR_FILENO ) {
        con_write( in, len );
        return( (int)len );
    }

    fp = fd_to_file( handle );
    if( fp == NULL || !fp->writable ) {
        lib_set_errno( EBADF );
        return( -1 );
    }
    if( fp->is_con ) {
        con_write( in, len );
        return( (int)len );
    }

    if( fp->append )
        fp->pos = fp->len;
    fp->wrote = 1;

    while( total < len ) {
        long     rec = fp->pos >> 7;
        unsigned off = (unsigned)(fp->pos & 127);
        unsigned avail = SECT - off;
        unsigned n = len - total;

        if( n > avail )
            n = avail;
        if( load_record( fp, rec ) < 0 )
            break;
        memcpy( &cpm_dma[off], in + total, n );
        if( store_record( fp, rec ) != 0 )
            break;
        total += n;
        fp->pos += n;
        if( fp->pos > fp->len )
            fp->len = fp->pos;
    }
    if( total == 0 && len != 0 ) {
        lib_set_errno( ENOSPC );
        return( -1 );
    }
    return( (int)total );
}

_WCRTLINK int read( int handle, void *buffer, unsigned len )
{
    dfile_t       *fp;
    unsigned char *out;
    unsigned       total;

    fp = fd_to_file( handle );
    if( fp == NULL || fp->is_con || !fp->text )
        return( __qread( handle, buffer, len ) );

    out = (unsigned char *)buffer;
    total = 0;
    while( total < len ) {
        unsigned char ch;
        int           rc;

        rc = __qread( handle, &ch, 1 );
        if( rc < 0 )
            return( total == 0 ? rc : (int)total );
        if( rc == 0 )
            break;
        if( ch == '\r' ) {
            unsigned char next;

            rc = __qread( handle, &next, 1 );
            if( rc == 1 ) {
                if( next == '\n' ) {
                    ch = '\n';
                } else {
                    fp->pos--;
                    fp->ateof = 0;
                }
            }
        }
        out[total++] = ch;
    }
    return( (int)total );
}

_WCRTLINK int write( int handle, const void *buffer, unsigned len )
{
    dfile_t             *fp;
    const unsigned char *in;
    unsigned char        translated[SECT];
    unsigned              total;

    fp = fd_to_file( handle );
    if( fp == NULL || fp->is_con || !fp->text )
        return( __qwrite( handle, buffer, len ) );

    in = (const unsigned char *)buffer;
    total = 0;
    while( total < len ) {
        unsigned      input_len = 0;
        unsigned      output_len = 0;
        unsigned char pending = fp->text_lf_pending;
        int           written;

        while( total + input_len < len ) {
            unsigned char ch = in[total + input_len];

            if( ch == '\n' && !pending ) {
                if( output_len + 2 > SECT )
                    break;
                translated[output_len++] = '\r';
            }
            if( pending )
                pending = 0;
            translated[output_len++] = ch;
            input_len++;
            if( output_len == SECT )
                break;
        }

        written = __qwrite( handle, translated, output_len );
        if( written < 0 )
            return( total == 0 ? written : (int)total );
        if( (unsigned)written == output_len ) {
            total += input_len;
            fp->text_lf_pending = 0;
            continue;
        }

        {
            unsigned      consumed = 0;
            unsigned      output_done = 0;
            unsigned char pending_cr = 0;
            pending = fp->text_lf_pending;

            while( consumed < input_len ) {
                unsigned char ch = in[total + consumed];

                if( ch == '\n' && !pending ) {
                    if( output_done >= (unsigned)written )
                        break;
                    output_done++;
                    if( output_done >= (unsigned)written ) {
                        pending_cr = 1;
                        break;
                    }
                    output_done++;
                } else {
                    if( output_done >= (unsigned)written )
                        break;
                    output_done++;
                }
                consumed++;
                pending = 0;
            }
            total += consumed;
            fp->text_lf_pending = pending_cr;
        }
        break;
    }
    return( (int)total );
}

long _WCNEAR __lseek( int handle, long offset, int origin )
{
    dfile_t *fp;
    long     base;

    fp = fd_to_file( handle );
    if( fp == NULL ) {
        lib_set_errno( EBADF );
        return( -1L );
    }
    switch( origin ) {
    case SEEK_SET:
        base = 0;
        break;
    case SEEK_CUR:
        base = fp->pos;
        break;
    case SEEK_END:
        base = fp->len;
        break;
    default:
        return( lib_set_EINVAL() );
    }
    if( base + offset < 0 ) {
        return( lib_set_EINVAL() );
    }
    fp->pos = base + offset;
    fp->ateof = 0;
    return( fp->pos );
}

int _WCNEAR __close( int handle )
{
    dfile_t *fp;

    if( handle < DISK_FIRST_FD ) {
        __SetIOMode( handle, 0 );
        return( 0 );
    }
    fp = fd_to_file( handle );
    if( fp == NULL ) {
        lib_set_errno( EBADF );
        return( -1 );
    }
    if( !fp->is_con ) {
        if( fp->writable ) {    /* always close writable FCBs (fp->wrote==0 for empty files) */
            _cpm_fbdos( BD_CLOSE, (void __far *)&fp->fcb[0] );
        }
        if( fp->wrote && !fp->text && __cpm_os_has_lrbc() ) {
            unsigned char lrbc = (unsigned char)(fp->len & 0x7F);
            if( lrbc != 0 ) {
                fp->fcb[6]        |= 0x80;
                fp->fcb[FCB_LRBC]  = lrbc;
                _cpm_fbdos( BD_ATTRIB, (void __far *)&fp->fcb[0] );
                fp->fcb[6]        &= 0x7F;
            }
        }
    }
    if( cache_fp == fp )
        cache_fp = NULL;
    fp->used = 0;
    __SetIOMode( handle, 0 );
    return( 0 );
}

_WCRTLINK int isatty( int handle )
{
    dfile_t *fp;

    if( handle >= 0 && handle <= 2 )
        return( 1 );
    fp = fd_to_file( handle );
    if( fp != NULL && fp->is_con )
        return( 1 );
    return( 0 );
}

_WCRTLINK int dup( int handle )
{
    dfile_t *fp;
    int      i;

    if( handle < 0 || handle > 2 ) {
        lib_set_errno( EBADF );
        return( -1 );
    }
    for( i = 0; i < DISK_MAX; i++ ) {
        if( !dfiles[i].used )
            break;
    }
    if( i >= DISK_MAX ) {
        lib_set_errno( EMFILE );
        return( -1 );
    }
    fp = &dfiles[i];
    fp->is_con    = 1;
    fp->readable  = (unsigned char)(handle == STDIN_FILENO);
    fp->writable  = (unsigned char)(handle != STDIN_FILENO);
    fp->append    = 0;
    fp->text      = 1;
    fp->wrote     = 0;
    fp->pos       = 0;
    fp->len       = 0;
    fp->ateof     = 0;
    fp->open_lrbc = 0xFF;
    fp->used      = 1;
    __SetIOMode( DISK_FIRST_FD + i, __GetIOMode( handle ) );
    return( DISK_FIRST_FD + i );
}

_WCRTLINK int unlink( const char *name )
{
    if( name == NULL || __cpm_name_to_fcb( name, __cpm_bdos_fcb ) < 0 ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }
    if( _cpm_fbdos( BD_DELETE, (void __far *)&__cpm_bdos_fcb[0] ) == 0xFF ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }
    return( 0 );
}

_WCRTLINK int remove( const char *name )
{
    return( unlink( name ) );
}

_WCRTLINK int rename( const char *oldname, const char *newname )
{
    unsigned char nfcb[36];
    int           i;

    if( oldname == NULL || newname == NULL
     || __cpm_name_to_fcb( oldname, __cpm_bdos_fcb ) < 0
     || __cpm_name_to_fcb( newname, nfcb ) < 0 ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }
    for( i = 0; i < 16; i++ )
        __cpm_bdos_fcb[16 + i] = nfcb[i];
    __cpm_bdos_fcb[16] = 0;
    if( _cpm_fbdos( BD_RENAME, (void __far *)&__cpm_bdos_fcb[0] ) == 0xFF ) {
        lib_set_errno( ENOENT );
        return( -1 );
    }
    return( 0 );
}

_WCRTLINK int _dos_commit( int handle )
{
    (void)handle;
    return( 0 );
}

_WCRTLINK int _eof( int handle )
{
    dfile_t *fp;

    if( handle >= 0 && handle < DISK_FIRST_FD )
        return( 0 );
    fp = fd_to_file( handle );
    if( fp == NULL ) {
        lib_set_errno( EBADF );
        return( -1 );
    }
    return( fp->pos >= fp->len ? 1 : 0 );
}
