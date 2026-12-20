#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <string.h>

int main( void )
{
    static const unsigned char input[] = {
        'A', '\r', '\n', 'B', '\n', 'C', '\r', 'D'
    };
    static const unsigned char lines[] = { 'A', '\n', 'B', '\n' };
    static const unsigned char text_output[] = {
        'A', '\r', '\n', 'B', '\r', '\n'
    };
    static const unsigned char text_input[] = {
        'A', '\n', 'B', '\n', 'C', '\r', 'D'
    };
    unsigned char buffer[16];
    unsigned char boundary_prefix[127];
    unsigned char boundary_buffer[129];
    int fd;
    int count;
    int text_write_ok;
    int binary_write_ok;
    int text_read_ok;
    int binary_read_ok;
    int stdio_ok;
    int boundary_write_ok;
    int boundary_read_ok;
    int close_ok;
    FILE *stream;

    text_write_ok = 0;
    fd = open( "TEXTOUT.DAT",
               O_WRONLY | O_CREAT | O_TRUNC | O_TEXT, 0 );
    if( fd >= 0 ) {
        text_write_ok = write( fd, lines, sizeof( lines ) )
                      == sizeof( lines );
        close( fd );
    }
    fd = open( "TEXTOUT.DAT", O_RDONLY | O_BINARY );
    if( fd >= 0 ) {
        count = read( fd, buffer, sizeof( text_output ) );
        text_write_ok = text_write_ok
                     && count == sizeof( text_output )
                     && memcmp( buffer, text_output,
                                sizeof( text_output ) ) == 0;
        close( fd );
    } else {
        text_write_ok = 0;
    }

    binary_write_ok = 0;
    fd = open( "BINOUT.DAT",
               O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0 );
    if( fd >= 0 ) {
        binary_write_ok = write( fd, lines, sizeof( lines ) )
                        == sizeof( lines );
        close( fd );
    }
    fd = open( "BINOUT.DAT", O_RDONLY | O_BINARY );
    if( fd >= 0 ) {
        count = read( fd, buffer, sizeof( lines ) );
        binary_write_ok = binary_write_ok
                       && count == sizeof( lines )
                       && memcmp( buffer, lines, sizeof( lines ) ) == 0;
        close( fd );
    } else {
        binary_write_ok = 0;
    }

    fd = open( "RAWIN.DAT",
               O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0 );
    if( fd >= 0 ) {
        write( fd, input, sizeof( input ) );
        close( fd );
    }

    text_read_ok = 0;
    fd = open( "RAWIN.DAT", O_RDONLY | O_TEXT );
    if( fd >= 0 ) {
        count = read( fd, buffer, sizeof( input ) );
        text_read_ok = count == sizeof( text_input )
                    && memcmp( buffer, text_input,
                               sizeof( text_input ) ) == 0;
        close( fd );
    }

    binary_read_ok = 0;
    fd = open( "RAWIN.DAT", O_RDONLY | O_BINARY );
    if( fd >= 0 ) {
        count = read( fd, buffer, sizeof( input ) );
        binary_read_ok = count == sizeof( input )
                      && memcmp( buffer, input, sizeof( input ) ) == 0;
        close( fd );
    }

    stdio_ok = 0;
    stream = fopen( "STDIOOUT.DAT", "w" );
    if( stream != NULL ) {
        stdio_ok = fputs( "A\nB\n", stream ) >= 0;
        close_ok = fclose( stream ) == 0;
        stdio_ok = stdio_ok && close_ok;
    }
    fd = open( "STDIOOUT.DAT", O_RDONLY | O_BINARY );
    if( fd >= 0 ) {
        count = read( fd, buffer, sizeof( text_output ) );
        stdio_ok = stdio_ok
                && count == sizeof( text_output )
                && memcmp( buffer, text_output,
                           sizeof( text_output ) ) == 0;
        close( fd );
    } else {
        stdio_ok = 0;
    }

    memset( boundary_prefix, 'X', sizeof( boundary_prefix ) );
    boundary_write_ok = 0;
    fd = open( "BOUNDOUT.DAT",
               O_WRONLY | O_CREAT | O_TRUNC | O_TEXT, 0 );
    if( fd >= 0 ) {
        boundary_write_ok = write( fd, boundary_prefix,
                                   sizeof( boundary_prefix ) )
                          == sizeof( boundary_prefix )
                         && write( fd, "\n", 1 ) == 1;
        close( fd );
    }
    fd = open( "BOUNDOUT.DAT", O_RDONLY | O_BINARY );
    if( fd >= 0 ) {
        count = read( fd, boundary_buffer, sizeof( boundary_buffer ) );
        boundary_write_ok = boundary_write_ok
                         && count == sizeof( boundary_buffer )
                         && boundary_buffer[127] == '\r'
                         && boundary_buffer[128] == '\n';
        close( fd );
    } else {
        boundary_write_ok = 0;
    }

    boundary_read_ok = 0;
    fd = open( "BOUNDOUT.DAT", O_RDONLY | O_TEXT );
    if( fd >= 0 ) {
        count = read( fd, boundary_buffer, sizeof( boundary_prefix ) );
        boundary_read_ok = count == sizeof( boundary_prefix )
                        && boundary_buffer[0] == 'X'
                        && boundary_buffer[126] == 'X';
        count = read( fd, &boundary_buffer[127], 1 );
        boundary_read_ok = boundary_read_ok
                        && count == 1
                        && boundary_buffer[127] == '\n';
        close( fd );
    }

    printf( "text_write=%d binary_write=%d text_read=%d "
            "binary_read=%d stdio=%d boundary_write=%d boundary_read=%d\n",
            text_write_ok, binary_write_ok, text_read_ok, binary_read_ok,
            stdio_ok, boundary_write_ok, boundary_read_ok );
    return( !( text_write_ok && binary_write_ok
            && text_read_ok && binary_read_ok && stdio_ok
            && boundary_write_ok && boundary_read_ok ) );
}
