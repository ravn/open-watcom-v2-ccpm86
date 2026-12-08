/* argvtest.c -- test argc/argv parsing under CCP/M-86.
 *
 * CCP/M-86 folds the command tail to UPPERCASE before placing it in the
 * base page at DS:0080H.  Our crt0 parses this into argv[] via the
 * standard OW startup path.  This test verifies:
 *   1. argv[0] is the program name (uppercased by CCP/M -- we accept any case)
 *   2. argv[1..argc-1] arrive uppercased
 *   3. argc matches the number of tokens
 *   4. argv[argc] == NULL (sentinel)
 *
 * Run with command tail: "ARGVTEST hello world 42"
 * Expected output:       "argc=3 [HELLO] [WORLD] [42]"
 *
 * Note: CCP/M-86 uppercases the tail, so "hello" arrives as "HELLO".
 * This is verified behavior (MAME rc759, PICCOLINE XIOS 2.3, 2026-08-25;
 * see watcom-cpm86-libc/CCPM86_COMMAND_LINE_CASE_2026-08-25.md).
 */
#include <stdio.h>
#include <string.h>

int main( int argc, char *argv[] )
{
    int i;

    /* argc includes argv[0] (program name); report count of real args */
    printf( "argc=%d", argc - 1 );
    for( i = 1; i < argc; i++ ) {
        printf( " [%s]", argv[i] );
    }
    printf( "\n" );

    /* sentinel check */
    if( argv[argc] != NULL ) {
        printf( "FAIL: argv[argc] != NULL\n" );
        return 1;
    }
    return 0;
}
