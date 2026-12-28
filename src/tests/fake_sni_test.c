/* Offline check for --fake-with-sni. Builds the Firefox ClientHello fake and
   parses it back with the engine's own SNI reader. No driver, no network.
   Windows: gcc -I src/engine src/tests/fake_sni_test.c -o build/fake_sni_test.exe
   Linux CI: gcc -DLOVELL_PORTABLE -I src/engine src/tests/fake_sni_test.c */
#ifndef LOVELL_PORTABLE
#define _CRT_RAND_S
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifdef LOVELL_PORTABLE
static int rand_s(unsigned *r) { *r = (unsigned)rand(); return 0; }
#endif

/* Capture what fakepackets.c would register instead of sending it. */
static const unsigned char *captured;
static size_t captured_size;
static int fake_add(const unsigned char *data, size_t size) {
    captured = data; captured_size = size; return 0;
}
#include "fake_clienthello.h"

int blackwhitelist_check_hostname(const char *host, size_t len) { (void)host; return len > 0; }
#include "discord_scope.h"

static unsigned checks;
#define TEST(c) do { checks++; if (!(c)) { printf("line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void) {
    const char *names[] = {"www.google.com", "a.io", "discord.com", "cdn.discordapp.com"};
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); i++) {
        TEST(fake_load_from_sni(names[i]) == 0);
        char *host = NULL; unsigned len = 0;
        TEST(get_discord_sni((const char *)captured, (unsigned)captured_size, &host, &len));
        TEST(len == strlen(names[i]) && !memcmp(host, names[i], len));
        TEST((size_t)((captured[3] << 8) | captured[4]) + 5 == captured_size);   /* TLS record length */
        TEST((size_t)((captured[7] << 8) | captured[8]) + 9 == captured_size);   /* handshake length */
        TEST(captured_size < 1420);
        free((void *)captured);
    }
    TEST(!discord_question(NULL, 0));
    TEST(fake_load_from_sni(NULL));
    TEST(fake_load_from_sni("x"));
    TEST(fake_load_from_sni("Bad Name.com"));
    TEST(fake_load_from_sni("no-dot"));
    printf("All %u fake ClientHello checks passed.\n", checks);
    return 0;
}
