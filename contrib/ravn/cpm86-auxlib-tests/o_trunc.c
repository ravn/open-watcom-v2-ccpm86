#include <fcntl.h>
#include <io.h>
#include <stdio.h>

int main( void )
{
    static const char seed[] = "seed";
    int fd;
    int missing_ok;
    int existing_ok;
    int created_ok;

    fd = open( "EXIST.DAT",
               O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0 );
    if( fd < 0 )
        return( 1 );
    if( write( fd, seed, sizeof( seed ) - 1 ) != sizeof( seed ) - 1 ) {
        close( fd );
        return( 1 );
    }
    close( fd );

    fd = open( "MISSING.DAT", O_RDWR | O_TRUNC | O_BINARY, 0 );
    missing_ok = fd < 0;
    if( fd >= 0 )
        close( fd );

    fd = open( "MISSING.DAT", O_RDONLY | O_BINARY );
    if( fd >= 0 ) {
        missing_ok = 0;
        close( fd );
    }

    fd = open( "EXIST.DAT", O_RDWR | O_TRUNC | O_BINARY, 0 );
    existing_ok = fd >= 0 && lseek( fd, 0L, SEEK_END ) == 0L;
    if( fd >= 0 )
        close( fd );

    fd = open( "CREATED.DAT",
               O_RDWR | O_CREAT | O_TRUNC | O_BINARY, 0 );
    created_ok = fd >= 0 && lseek( fd, 0L, SEEK_END ) == 0L;
    if( fd >= 0 )
        close( fd );

    printf( "missing=%d existing=%d created=%d\n",
            missing_ok, existing_ok, created_ok );
    return( !( missing_ok && existing_ok && created_ok ) );
}
