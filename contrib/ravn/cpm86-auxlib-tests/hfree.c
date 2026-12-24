#include <malloc.h>
#include <stdio.h>

#define ALLOCATION_SIZE 65536UL
#define ALLOCATION_COUNT 20

int main( void )
{
    unsigned char __huge *block;
    int rounds;
    int zeroed;

    rounds = 0;
    zeroed = 1;
    while( rounds < ALLOCATION_COUNT ) {
        block = (unsigned char __huge *)halloc( 2L, 32768U );
        if( block == NULL )
            break;
        if( block[0] != 0 || block[ALLOCATION_SIZE - 1] != 0 )
            zeroed = 0;
        hfree( block );
        ++rounds;
    }

    printf( "rounds=%d zeroed=%d\n", rounds, zeroed );
    return( !( rounds == ALLOCATION_COUNT && zeroed ) );
}
