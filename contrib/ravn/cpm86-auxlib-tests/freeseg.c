#include <malloc.h>
#include <stdio.h>

#define SHRINK_ROUNDS 12

int main( void )
{
    void __far *block;
    int rounds;
    int shrink_status;
    int allocated;

    rounds = 0;
    allocated = 1;
    shrink_status = _HEAPOK;
    while( rounds < SHRINK_ROUNDS ) {
        block = _fmalloc( 60000U );
        if( block == NULL ) {
            allocated = 0;
            break;
        }
        _ffree( block );
        shrink_status = _fheapshrink();
        if( shrink_status != _HEAPOK )
            break;
        ++rounds;
    }

    printf( "rounds=%d allocated=%d shrink=%d\n",
            rounds, allocated, shrink_status );
    return( !( rounds == SHRINK_ROUNDS && allocated ) );
}
