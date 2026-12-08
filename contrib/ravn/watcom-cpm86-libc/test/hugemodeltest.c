/* hugemodeltest.c -- smoke-test for the huge memory model.
 *
 * Huge model (-mh) is like large but adds automatic segment normalization
 * for far pointers.  We exercise:
 *   1. printf works (crt0 + console seam)
 *   2. malloc/free work (near heap via sbrkcpm)
 *   3. Basic arithmetic
 *
 * Expected output: "huge: ok malloc=1 arith=4"
 */
#include <stdio.h>
#include <stdlib.h>

int main( void )
{
    int *p = (int *)malloc( sizeof( int ) );
    int mal_ok = 0;
    if( p != NULL ) {
        *p = 99;
        mal_ok = (*p == 99);
        free( p );
    }
    printf( "huge: ok malloc=%d arith=%d\n", mal_ok, 2 + 2 );
    return 0;
}
