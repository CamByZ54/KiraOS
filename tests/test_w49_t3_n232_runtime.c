/*
 * KiraOS v0.1.0-alpha — Wave 49 Team 3 N232 Runtime Unit & Adversarial QA
 * Pure ISO C11 | Zero heap allocations | Zero static .bss | -Wvla
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "kira_compat_capsule.h"
#include "../src/common/kira_ed25519.c"
#include "../src/runtime/core/kira_compat_capsule.c"

static int g_pass = 0;
static int g_fail = 0;

static void chk(int cond, const char *msg)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        fprintf(stderr, "[FAIL] %s\n", msg);
    }
}

int main(void)
{
    char out[128] = {0};

    chk(kira_w49_n232_selftest() == 0, "n232 selftest passes");

    /* Valid DOS/Win32 paths canonicalize cleanly */
    chk(kira_w49_dos_canonicalize_path("games\\dxvk\\shader.bin", 21U, out, sizeof(out)) == 0 &&
        strcmp(out, "games/dxvk/shader.bin") == 0,
        "valid backslash path canonicalizes to forward slash");

    /* Red-team vectors from RFC_WAVE48 Section 5 */
    chk(kira_w49_dos_canonicalize_path("COM\xC2\xB9.txt", 9U, out, sizeof(out)) == -EILSEQ,
        "reject COM superscript-1 UTF-8 homoglyph");
    chk(kira_w49_dos_canonicalize_path("lpt\xC2\xB2.log", 9U, out, sizeof(out)) == -EILSEQ,
        "reject lpt superscript-2 UTF-8 homoglyph");
    chk(kira_w49_dos_canonicalize_path("LPT2 .log", 9U, out, sizeof(out)) == -EACCES,
        "reject LPT2 with trailing space before extension");
    chk(kira_w49_dos_canonicalize_path("CON...", 6U, out, sizeof(out)) == -EACCES,
        "reject CON with trailing dots");
    chk(kira_w49_dos_canonicalize_path("aux.txt", 7U, out, sizeof(out)) == -EACCES,
        "reject lowercase aux.txt");
    chk(kira_w49_dos_canonicalize_path("PROGRA~1\\..\\..\\etc\\passwd", 25U, out, sizeof(out)) == -EACCES,
        "reject PROGRA~1 backslash dotdot traversal");
    chk(kira_w49_dos_canonicalize_path("dir\\bad\0file", 12U, out, sizeof(out)) == -EILSEQ,
        "reject embedded NUL byte");

    /* Bounds & tiny buffer */
    chk(kira_w49_dos_canonicalize_path("abcd", 4U, out, 4U) == -ENAMETOOLONG,
        "reject buffer too small for NUL terminator");
    chk(kira_w49_dos_canonicalize_path(NULL, 4U, out, sizeof(out)) == -EINVAL,
        "reject NULL input");

    /* 3-byte DOS extended error classifier */
    {
        kira_w49_dos_err_t e_acc = kira_w49_dos_errno_classify(-EACCES);
        kira_w49_dos_err_t e_no = kira_w49_dos_errno_classify(-ENOENT);
        kira_w49_dos_err_t e_ex = kira_w49_dos_errno_classify(-EEXIST);
        chk(e_acc.dos_ext_err == 5U && e_acc.err_class == 3U, "EACCES -> DOS err 5");
        chk(e_no.dos_ext_err == 2U && e_no.err_class == 8U, "ENOENT -> DOS err 2");
        chk(e_ex.dos_ext_err == 80U && e_ex.err_class == 12U, "EEXIST -> DOS err 80");
    }

    printf("test_w49_t3_n232_runtime: PASS=%d FAIL=%d\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
