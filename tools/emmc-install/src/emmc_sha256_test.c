#include "emmc_sha256.h"
#include <stdio.h>
#include <string.h>
static int fails;
static void check(const char *msg, const char *want)
{
    Sha256 c; uint8_t d[32]; char h[65];
    sha256_init(&c); sha256_update(&c, msg, strlen(msg)); sha256_final(&c, d); sha256_hex(d, h);
    if (strcmp(h, want) != 0) { printf("FAIL %s: got %s want %s\n", msg[0] ? msg : "(empty)", h, want); fails++; }
}
int main(void)
{
    check("", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    check("abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    check("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    {   /* one million 'a' via incremental updates */
        Sha256 c; uint8_t d[32]; char h[65]; char a[1000]; memset(a, 'a', sizeof a);
        sha256_init(&c);
        for (int i = 0; i < 1000; i++) sha256_update(&c, a, sizeof a);
        sha256_final(&c, d); sha256_hex(d, h);
        if (strcmp(h, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") != 0) { printf("FAIL 1M a: %s\n", h); fails++; }
    }
    if (fails) { printf("test_sha256: %d FAILED\n", fails); return 1; }
    printf("test_sha256: OK\n"); return 0;
}
