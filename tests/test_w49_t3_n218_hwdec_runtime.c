/*
 * KiraOS v0.1.0-alpha — Wave 49 Team 3 N218 HWDec Unit & Adversarial QA
 * Pure ISO C11 | Zero heap allocations | Zero static .bss | -Wvla
 */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "kira_metal_vk.h"
#include "../src/runtime/apple/kira_metal_vk.c"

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
    kira_w49_hwdec_ctx_t ctx;
    kira_w49_dmabuf_plane_t planes[2];

    chk(kira_w49_hwdec_selftest() == 0, "n218 hwdec selftest passes");

    /* Single-shot probe: VAAPI preferred when render node + VAAPI present */
    memset(&ctx, 0, sizeof(ctx));
    chk(kira_w49_hwdec_probe(&ctx, 1U, 1U, 1U, 0U) == 0 &&
        ctx.backend == KIRA_W49_HWDEC_VAAPI && ctx.sticky_sw_fallback == 0U,
        "probe selects VAAPI first when render node present");

    /* Second probe is a no-op (single-shot) */
    chk(kira_w49_hwdec_probe(&ctx, 0U, 0U, 0U, 1U) == 0 &&
        ctx.backend == KIRA_W49_HWDEC_VAAPI,
        "probe is single-shot and does not re-probe");

    /* DEVICE_LOST latches sticky SW immediately on first fault */
    chk(kira_w49_hwdec_on_fault(&ctx, 1U) == 1 &&
        ctx.backend == KIRA_W49_HWDEC_SW_FALLBACK &&
        ctx.sticky_sw_fallback == 1U,
        "DEVICE_LOST immediately latches sticky SW fallback");

    /* VideoToolbox probe on Apple host */
    memset(&ctx, 0, sizeof(ctx));
    chk(kira_w49_hwdec_probe(&ctx, 0U, 0U, 0U, 1U) == 0 &&
        ctx.backend == KIRA_W49_HWDEC_VIDEOTOOLBOX,
        "probe selects VideoToolbox when supported");

    /* P010 requires stride >= width * 2 */
    memset(planes, 0, sizeof(planes));
    planes[0].offset = 0ULL;
    planes[0].stride = 1920U; /* too small for P010 1920px (needs 3840B) */
    planes[0].height = 1080U;
    chk(kira_w49_hwdec_validate_dmabuf(KIRA_W49_HWDEC_FMT_P010, 1920U, 1080U,
                                       planes, 1U, 16ULL * 1024ULL * 1024ULL) == -EINVAL,
        "reject P010 under-strided plane");

    /* 64-bit offset + stride*height overflow */
    planes[0].stride = 3840U;
    planes[0].offset = UINT64_MAX - 100ULL;
    chk(kira_w49_hwdec_validate_dmabuf(KIRA_W49_HWDEC_FMT_P010, 1920U, 1080U,
                                       planes, 1U, UINT64_MAX) == -EOVERFLOW,
        "reject 64-bit dma-buf plane offset overflow");

    /* Out of backing_size bounds */
    planes[0].offset = 0ULL;
    chk(kira_w49_hwdec_validate_dmabuf(KIRA_W49_HWDEC_FMT_P010, 1920U, 1080U,
                                       planes, 1U, 3840ULL * 1080ULL - 1ULL) == -ERANGE,
        "reject dma-buf plane exceeding backing size");

    /* Valid P010 2-plane dma-buf */
    planes[0].offset = 0ULL;
    planes[0].stride = 3840U;
    planes[0].height = 1080U;
    planes[1].offset = 3840ULL * 1080ULL;
    planes[1].stride = 3840U;
    planes[1].height = 540U;
    chk(kira_w49_hwdec_validate_dmabuf(KIRA_W49_HWDEC_FMT_P010, 1920U, 1080U,
                                       planes, 2U, 3840ULL * 1620ULL) == 0,
        "accept valid 2-plane P010 dma-buf");

    printf("test_w49_t3_n218_hwdec_runtime: PASS=%d FAIL=%d\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
