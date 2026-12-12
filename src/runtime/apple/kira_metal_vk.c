#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "kira_metal_vk.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#define KIRA_METAL_SHADER_STAGE_ALL_MASK \
    ((uint32_t)(KIRA_SHADER_STAGE_VERTEX | KIRA_SHADER_STAGE_FRAGMENT | \
                KIRA_SHADER_STAGE_COMPUTE | KIRA_SHADER_STAGE_GEOMETRY | \
                KIRA_SHADER_STAGE_TESS_CTRL | KIRA_SHADER_STAGE_TESS_EVAL | \
                KIRA_SHADER_STAGE_MESH))

static uint16_t rd_u16_le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t rd_u64_le(const uint8_t *p) {
    return (uint64_t)rd_u32_le(p) | ((uint64_t)rd_u32_le(p + 4U) << 32);
}

static void wr_u16_le(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void wr_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static void wr_u64_le(uint8_t *p, uint64_t v) {
    wr_u32_le(p, (uint32_t)(v & 0xFFFFFFFFULL));
    wr_u32_le(p + 4U, (uint32_t)(v >> 32));
}

static bool range_ok(uint64_t off, uint64_t sz, uint64_t limit) {
    return off <= limit && sz <= (limit - off);
}

int kira_metal_mtlb_parse(const uint8_t *buf,
                          size_t buf_len,
                          kira_metal_mtlb_t *out_lib) {
    kira_metal_mtlb_header_t *h;
    const uint8_t *fn_sec;
    uint64_t fn_rem;
    uint32_t fn_count;
    size_t pos;
    int err = KIRA_METAL_OK;

    if (buf == NULL || out_lib == NULL) {
        return KIRA_METAL_ERR_ARGS;
    }
    if (buf_len < KIRA_METAL_MTLB_HEADER_SIZE) {
        return KIRA_METAL_ERR_TRUNCATED;
    }
    if (rd_u32_le(buf) != KIRA_METAL_MTLB_MAGIC) {
        return KIRA_METAL_ERR_MAGIC;
    }

    memset(out_lib, 0, sizeof(*out_lib));
    h = &out_lib->header;
    h->ver_major         = rd_u16_le(buf + 0x04U);
    h->ver_minor         = rd_u16_le(buf + 0x06U);
    h->flags             = rd_u16_le(buf + 0x08U);
    h->os_type           = buf[0x0AU];
    h->os_ver_major      = buf[0x0BU];
    h->file_size         = rd_u64_le(buf + 0x10U);
    h->fn_list_offset    = rd_u64_le(buf + 0x18U);
    h->fn_list_size      = rd_u64_le(buf + 0x20U);
    h->public_md_offset  = rd_u64_le(buf + 0x28U);
    h->public_md_size    = rd_u64_le(buf + 0x30U);
    h->private_md_offset = rd_u64_le(buf + 0x38U);
    h->private_md_size   = rd_u64_le(buf + 0x40U);
    h->bitcode_offset    = rd_u64_le(buf + 0x48U);
    h->bitcode_size      = rd_u64_le(buf + 0x50U);

    if (h->file_size < KIRA_METAL_MTLB_HEADER_SIZE || h->file_size > (uint64_t)buf_len) {
        err = KIRA_METAL_ERR_BOUNDS;
        goto fail;
    }
    if (!range_ok(h->fn_list_offset, h->fn_list_size, h->file_size) ||
        !range_ok(h->public_md_offset, h->public_md_size, h->file_size) ||
        !range_ok(h->private_md_offset, h->private_md_size, h->file_size) ||
        !range_ok(h->bitcode_offset, h->bitcode_size, h->file_size)) {
        err = KIRA_METAL_ERR_OVERFLOW;
        goto fail;
    }
    if (h->fn_list_size < 4U) {
        err = KIRA_METAL_ERR_TRUNCATED;
        goto fail;
    }

    fn_sec   = buf + (size_t)h->fn_list_offset;
    fn_rem   = h->fn_list_size;
    fn_count = rd_u32_le(fn_sec);
    if (fn_count > KIRA_METAL_MAX_FUNCTIONS) {
        err = KIRA_METAL_ERR_TOO_MANY;
        goto fail;
    }

    pos = 4U;
    for (uint32_t i = 0U; i < fn_count; i++) {
        kira_metal_fn_entry_t *fn = &out_lib->functions[i];
        uint32_t rec_size;
        size_t rec_end;
        size_t cur;
        bool has_name = false;
        bool has_type = false;

        if (fn_rem - (uint64_t)pos < 4ULL) {
            err = KIRA_METAL_ERR_TRUNCATED;
            goto fail;
        }
        rec_size = rd_u32_le(fn_sec + pos);
        if (rec_size < 8U || (uint64_t)rec_size > fn_rem - (uint64_t)pos) {
            err = KIRA_METAL_ERR_BOUNDS;
            goto fail;
        }
        rec_end = pos + (size_t)rec_size;
        cur = pos + 4U;

        while (rec_end - cur >= 4U) {
            uint32_t tag = rd_u32_le(fn_sec + cur);
            uint16_t tlen;
            cur += 4U;

            /* "ENDT" terminates a function record */
            if (tag == 0x54444E45U) {
                break;
            }
            if (rec_end - cur < 2U) {
                err = KIRA_METAL_ERR_TRUNCATED;
                goto fail;
            }
            tlen = rd_u16_le(fn_sec + cur);
            cur += 2U;
            if ((size_t)tlen > rec_end - cur) {
                err = KIRA_METAL_ERR_BOUNDS;
                goto fail;
            }

            if (tag == 0x454D414EU) { /* "NAME" */
                size_t copy_len;
                if (tlen == 0U || tlen > KIRA_METAL_FN_NAME_MAX) {
                    err = KIRA_METAL_ERR_BAD_RECORD;
                    goto fail;
                }
                copy_len = (size_t)tlen;
                if (fn_sec[cur + copy_len - 1U] == '\0') {
                    copy_len--;
                }
                if (copy_len == 0U || copy_len >= KIRA_METAL_FN_NAME_MAX ||
                    memchr(fn_sec + cur, '\0', copy_len) != NULL) {
                    err = KIRA_METAL_ERR_BAD_RECORD;
                    goto fail;
                }
                memcpy(fn->name, fn_sec + cur, copy_len);
                fn->name[copy_len] = '\0';
                has_name = true;
            } else if (tag == 0x45505954U) { /* "TYPE" */
                uint8_t ftype;
                if (tlen != 1U) {
                    err = KIRA_METAL_ERR_BAD_RECORD;
                    goto fail;
                }
                ftype = fn_sec[cur];
                if (ftype > (uint8_t)KIRA_METAL_FN_OBJECT) {
                    err = KIRA_METAL_ERR_BAD_RECORD;
                    goto fail;
                }
                fn->type = (kira_metal_fn_type_t)ftype;
                has_type = true;
            } else if (tag == 0x48534148U) { /* "HASH" */
                if (tlen != 32U) {
                    err = KIRA_METAL_ERR_BAD_RECORD;
                    goto fail;
                }
                memcpy(fn->air_hash, fn_sec + cur, 32U);
                fn->has_hash = true;
            } else if (tag == 0x5A53444DU) { /* "MDSZ" */
                if (tlen != 8U) {
                    err = KIRA_METAL_ERR_BAD_RECORD;
                    goto fail;
                }
                fn->bitcode_size = rd_u64_le(fn_sec + cur);
            } else if (tag == 0x5446464FU) { /* "OFFT" */
                if (tlen != 24U) {
                    err = KIRA_METAL_ERR_BAD_RECORD;
                    goto fail;
                }
                fn->public_md_off  = rd_u64_le(fn_sec + cur + 0U);
                fn->private_md_off = rd_u64_le(fn_sec + cur + 8U);
                fn->bitcode_off    = rd_u64_le(fn_sec + cur + 16U);
            }
            cur += (size_t)tlen;
        }

        if (!has_name || !has_type) {
            err = KIRA_METAL_ERR_BAD_RECORD;
            goto fail;
        }
        if (fn->public_md_off > h->public_md_size ||
            fn->private_md_off > h->private_md_size ||
            fn->bitcode_off > h->bitcode_size ||
            (fn->bitcode_size > 0U &&
             !range_ok(fn->bitcode_off, fn->bitcode_size, h->bitcode_size))) {
            err = KIRA_METAL_ERR_OVERFLOW;
            goto fail;
        }
        pos = rec_end;
    }

    out_lib->fn_count = fn_count;
    return KIRA_METAL_OK;

fail:
    memset(out_lib, 0, sizeof(*out_lib));
    return err;
}

int kira_metal_vk_map_descriptors(const kira_metal_binding_t *in_bindings,
                                  size_t count,
                                  kira_metal_vk_layout_t *out_layout) {
    int err = KIRA_METAL_OK;

    if (out_layout == NULL || (count > 0U && in_bindings == NULL)) {
        return KIRA_METAL_ERR_ARGS;
    }
    if (count > KIRA_METAL_MAX_LAYOUT_BINDINGS) {
        return KIRA_METAL_ERR_TOO_MANY;
    }

    memset(out_layout, 0, sizeof(*out_layout));
    out_layout->api = KIRA_SHADER_API_METAL_VK;

    for (size_t i = 0U; i < count; i++) {
        const kira_metal_binding_t *in = &in_bindings[i];
        kira_metal_vk_binding_t *out = &out_layout->bindings[i];
        uint32_t vk_set;
        uint32_t max_idx;
        kira_metal_vk_desc_type_t dtype;

        if (in->array_count == 0U || in->stage_mask == 0U ||
            (in->stage_mask & ~KIRA_METAL_SHADER_STAGE_ALL_MASK) != 0U) {
            err = KIRA_METAL_ERR_BAD_BINDING;
            goto fail;
        }

        switch (in->kind) {
            case KIRA_METAL_RES_BUFFER:
                vk_set  = KIRA_METAL_VK_SET_BUFFERS;
                max_idx = KIRA_METAL_MAX_BUFFERS;
                dtype   = in->read_write ? KIRA_METAL_VK_DESC_STORAGE_BUFFER
                                         : KIRA_METAL_VK_DESC_UNIFORM_BUFFER;
                break;
            case KIRA_METAL_RES_TEXTURE:
                vk_set  = KIRA_METAL_VK_SET_TEXTURES;
                max_idx = KIRA_METAL_MAX_TEXTURES;
                dtype   = in->read_write ? KIRA_METAL_VK_DESC_STORAGE_IMAGE
                                         : KIRA_METAL_VK_DESC_SAMPLED_IMAGE;
                break;
            case KIRA_METAL_RES_SAMPLER:
                vk_set  = KIRA_METAL_VK_SET_SAMPLERS;
                max_idx = KIRA_METAL_MAX_SAMPLERS;
                dtype   = KIRA_METAL_VK_DESC_SAMPLER;
                break;
            case KIRA_METAL_RES_ARG_BUFFER:
                vk_set  = KIRA_METAL_VK_SET_ARG_BUFFERS;
                max_idx = KIRA_METAL_MAX_ARG_BUFFERS;
                dtype   = KIRA_METAL_VK_DESC_STORAGE_BUFFER;
                break;
            default:
                err = KIRA_METAL_ERR_BAD_BINDING;
                goto fail;
        }

        if (in->metal_index >= max_idx ||
            in->array_count > max_idx - in->metal_index) {
            err = KIRA_METAL_ERR_BAD_BINDING;
            goto fail;
        }

        /* Reject duplicate (set, binding) */
        for (size_t j = 0U; j < i; j++) {
            if (out_layout->bindings[j].vk_set == vk_set &&
                out_layout->bindings[j].vk_binding == in->metal_index) {
                err = KIRA_METAL_ERR_DUP_BINDING;
                goto fail;
            }
        }

        out->vk_set           = vk_set;
        out->vk_binding       = in->metal_index;
        out->vk_desc_type     = dtype;
        out->stage_mask       = in->stage_mask;
        out->descriptor_count = in->array_count;
        out_layout->set_counts[vk_set]++;
    }

    out_layout->binding_count = (uint32_t)count;
    return KIRA_METAL_OK;

fail:
    memset(out_layout, 0, sizeof(*out_layout));
    return err;
}

static uint64_t map_stage_bits(uint32_t metal_stages) {
    uint64_t out = KIRA_VK_STAGE2_NONE;
    if ((metal_stages & KIRA_METAL_STAGE_VERTEX) != 0U) {
        out |= KIRA_VK_STAGE2_VERTEX_SHADER;
    }
    if ((metal_stages & KIRA_METAL_STAGE_FRAGMENT) != 0U) {
        out |= KIRA_VK_STAGE2_FRAGMENT_SHADER | KIRA_VK_STAGE2_COLOR_ATTACH;
    }
    if ((metal_stages & KIRA_METAL_STAGE_COMPUTE) != 0U) {
        out |= KIRA_VK_STAGE2_COMPUTE_SHADER;
    }
    if ((metal_stages & KIRA_METAL_STAGE_BLIT) != 0U) {
        out |= KIRA_VK_STAGE2_COPY;
    }
    if ((metal_stages & KIRA_METAL_STAGE_ACCEL_STRUCT) != 0U) {
        out |= KIRA_VK_STAGE2_ACCEL_BUILD;
    }
    return out;
}

static uint64_t map_access_bits(uint32_t metal_access) {
    uint64_t out = KIRA_VK_ACCESS2_NONE;
    if ((metal_access & KIRA_METAL_ACCESS_READ) != 0U) {
        out |= KIRA_VK_ACCESS2_SHADER_READ;
    }
    if ((metal_access & KIRA_METAL_ACCESS_WRITE) != 0U) {
        out |= KIRA_VK_ACCESS2_SHADER_WRITE;
    }
    if ((metal_access & KIRA_METAL_ACCESS_SAMPLED) != 0U) {
        out |= KIRA_VK_ACCESS2_SAMPLED_READ;
    }
    if ((metal_access & KIRA_METAL_ACCESS_RENDER_TGT) != 0U) {
        out |= KIRA_VK_ACCESS2_COLOR_WRITE;
    }
    if ((metal_access & KIRA_METAL_ACCESS_TRANSFER_RD) != 0U) {
        out |= KIRA_VK_ACCESS2_TRANSFER_READ;
    }
    if ((metal_access & KIRA_METAL_ACCESS_TRANSFER_WR) != 0U) {
        out |= KIRA_VK_ACCESS2_TRANSFER_WRITE;
    }
    return out;
}

int kira_metal_vk_translate_barrier(uint32_t src_metal_stages,
                                    uint32_t src_metal_access,
                                    uint32_t dst_metal_stages,
                                    uint32_t dst_metal_access,
                                    kira_metal_vk_barrier_t *out_barrier) {
    if (out_barrier == NULL) {
        return KIRA_METAL_ERR_ARGS;
    }
    if (src_metal_stages == 0U || dst_metal_stages == 0U ||
        (src_metal_stages & ~KIRA_METAL_STAGE_ALL_MASK) != 0U ||
        (dst_metal_stages & ~KIRA_METAL_STAGE_ALL_MASK) != 0U ||
        (src_metal_access & ~KIRA_METAL_ACCESS_ALL_MASK) != 0U ||
        (dst_metal_access & ~KIRA_METAL_ACCESS_ALL_MASK) != 0U) {
        return KIRA_METAL_ERR_BAD_BARRIER;
    }

    out_barrier->src_stage_mask  = map_stage_bits(src_metal_stages);
    out_barrier->src_access_mask = map_access_bits(src_metal_access);
    out_barrier->dst_stage_mask  = map_stage_bits(dst_metal_stages);
    out_barrier->dst_access_mask = map_access_bits(dst_metal_access);
    return KIRA_METAL_OK;
}

static char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

static bool str_contains_ci(const char *haystack, const char *needle) {
    size_t hlen, nlen;
    if (haystack == NULL || needle == NULL) {
        return false;
    }
    hlen = strlen(haystack);
    nlen = strlen(needle);
    if (nlen == 0U || nlen > hlen) {
        return false;
    }
    for (size_t i = 0U; i <= hlen - nlen; i++) {
        size_t j = 0U;
        while (j < nlen && ascii_lower(haystack[i + j]) == ascii_lower(needle[j])) {
            j++;
        }
        if (j == nlen) {
            return true;
        }
    }
    return false;
}

bool kira_metal_vk_is_software_renderer(uint32_t vendor_id, const char *driver_name) {
    if (vendor_id == KIRA_GPU_VENDOR_LLVMPIPE) {
        return true;
    }
    if (driver_name == NULL) {
        return false;
    }
    return str_contains_ci(driver_name, "llvmpipe") ||
           str_contains_ci(driver_name, "lavapipe") ||
           str_contains_ci(driver_name, "softpipe") ||
           str_contains_ci(driver_name, "swiftshader");
}

static uint64_t fnv1a_update(uint64_t h, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0U; i < len; i++) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static uint64_t rotl64(uint64_t x, unsigned r) {
    r &= 63U;
    return (r == 0U) ? x : ((x << r) | (x >> (64U - r)));
}

static void mix_l2_word(uint64_t st[4], uint64_t w) {
    st[0] += w;
    st[1] ^= rotl64(st[0], 13U) ^ 0x9E3779B97F4A7C15ULL;
    st[2] += st[1];
    st[3] ^= rotl64(st[2], 29U) ^ 0xBF58476D1CE4E5B9ULL;
    st[0] ^= rotl64(st[3], 43U);
    st[1] += st[0];
    st[2] ^= rotl64(st[1], 17U);
    st[3] += st[2];
}

int kira_metal_vk_derive_cache_key(const kira_metal_fn_entry_t *fn,
                                   const kira_metal_vk_layout_t *layout,
                                   uint32_t vendor_id,
                                   uint32_t driver_version,
                                   const char *driver_name,
                                   kira_metal_vk_cache_key_t *out_key) {
    uint64_t l1 = 14695981039346656037ULL; /* FNV-1a 64-bit offset basis */
    uint64_t st[4] = {
        0x6A09E667F3BCC908ULL,
        0xBB67AE8584CAA73BULL,
        0x3C6EF372FE94F82BULL,
        0xA54FF53A5F1D36F1ULL
    };
    uint32_t api_tag = (uint32_t)KIRA_SHADER_API_METAL_VK;
    uint32_t fn_type;
    size_t nlen;
    size_t dlen;

    if (fn == NULL || layout == NULL || out_key == NULL) {
        return KIRA_METAL_ERR_ARGS;
    }
    if (layout->binding_count > KIRA_METAL_MAX_LAYOUT_BINDINGS) {
        return KIRA_METAL_ERR_BOUNDS;
    }

    nlen = strnlen(fn->name, sizeof(fn->name));
    if (nlen == sizeof(fn->name)) {
        return KIRA_METAL_ERR_ARGS;
    }
    fn_type = (uint32_t)fn->type;
    dlen = (driver_name != NULL) ? strlen(driver_name) : 0U;

    /* L1 FNV-1a: API + function name + type + AIR hash + layout bindings */
    l1 = fnv1a_update(l1, &api_tag, sizeof(api_tag));
    l1 = fnv1a_update(l1, fn->name, nlen);
    l1 = fnv1a_update(l1, &fn_type, sizeof(fn_type));
    l1 = fnv1a_update(l1, fn->air_hash, sizeof(fn->air_hash));
    l1 = fnv1a_update(l1, &layout->binding_count, sizeof(layout->binding_count));
    for (uint32_t i = 0U; i < layout->binding_count; i++) {
        uint32_t packed[4] = {
            layout->bindings[i].vk_set,
            layout->bindings[i].vk_binding,
            (uint32_t)layout->bindings[i].vk_desc_type,
            layout->bindings[i].descriptor_count
        };
        l1 = fnv1a_update(l1, packed, sizeof(packed));
    }

    /* L2 256-bit SHA-like ARX compression: L1 + AIR hash + GPU/driver identity */
    mix_l2_word(st, l1);
    mix_l2_word(st, ((uint64_t)vendor_id << 32) | (uint64_t)driver_version);
    for (size_t i = 0U; i < 4U; i++) {
        mix_l2_word(st, rd_u64_le(fn->air_hash + i * 8U));
    }
    if (dlen > 0U) {
        uint64_t dh = fnv1a_update(14695981039346656037ULL, driver_name, dlen);
        mix_l2_word(st, dh);
    }
    /* Final avalanche rounds */
    for (unsigned r = 0U; r < 4U; r++) {
        mix_l2_word(st, (uint64_t)api_tag ^ ((uint64_t)r << 48));
    }

    memset(out_key, 0, sizeof(*out_key));
    out_key->api = KIRA_SHADER_API_METAL_VK;
    out_key->l1_fnv1a = l1;
    memcpy(out_key->l2_digest, st, sizeof(st));
    out_key->llvmpipe_gl_fallback = kira_metal_vk_is_software_renderer(vendor_id, driver_name);
    return KIRA_METAL_OK;
}

int kira_metal_vk_selftest(void) {
    uint8_t mtlb[256];
    kira_metal_mtlb_t *lib = calloc(1U, sizeof(*lib));
    kira_metal_vk_layout_t *layout = calloc(1U, sizeof(*layout));
    kira_metal_binding_t bindings[4];
    kira_metal_vk_barrier_t barrier;
    kira_metal_vk_cache_key_t k_sw, k_hw;
    size_t p;
    int rc = KIRA_METAL_OK;

    if (lib == NULL || layout == NULL) {
        free(lib);
        free(layout);
        return -1;
    }

    memset(mtlb, 0, sizeof(mtlb));
    wr_u32_le(mtlb + 0x00U, KIRA_METAL_MTLB_MAGIC);
    wr_u16_le(mtlb + 0x04U, 2U);    /* ver_major */
    wr_u16_le(mtlb + 0x06U, 4U);    /* ver_minor */
    wr_u64_le(mtlb + 0x10U, 192U);  /* file_size */
    wr_u64_le(mtlb + 0x18U, 88U);   /* fn_list_offset */
    wr_u64_le(mtlb + 0x20U, 56U);   /* fn_list_size */
    wr_u64_le(mtlb + 0x48U, 144U);  /* bitcode_offset */
    wr_u64_le(mtlb + 0x50U, 48U);   /* bitcode_size */

    p = 88U;
    wr_u32_le(mtlb + p, 1U); /* fn_count = 1 */
    p += 4U;
    wr_u32_le(mtlb + p, 44U); /* record size */
    p += 4U;
    wr_u32_le(mtlb + p, 0x454D414EU); p += 4U; /* "NAME" */
    wr_u16_le(mtlb + p, 9U); p += 2U;
    memcpy(mtlb + p, "fragMain", 9U); p += 9U;
    wr_u32_le(mtlb + p, 0x45505954U); p += 4U; /* "TYPE" */
    wr_u16_le(mtlb + p, 1U); p += 2U;
    mtlb[p++] = (uint8_t)KIRA_METAL_FN_FRAGMENT;
    wr_u32_le(mtlb + p, 0x5A53444DU); p += 4U; /* "MDSZ" */
    wr_u16_le(mtlb + p, 8U); p += 2U;
    wr_u64_le(mtlb + p, 32U); p += 8U;
    wr_u32_le(mtlb + p, 0x54444E45U);          /* "ENDT" */

    if (kira_metal_mtlb_parse(mtlb, sizeof(mtlb), lib) != KIRA_METAL_OK ||
        lib->fn_count != 1U || strcmp(lib->functions[0].name, "fragMain") != 0 ||
        lib->functions[0].type != KIRA_METAL_FN_FRAGMENT) {
        rc = -1;
        goto done;
    }

    bindings[0] = (kira_metal_binding_t){ KIRA_METAL_RES_BUFFER, 0U, KIRA_SHADER_STAGE_FRAGMENT, 1U, false };
    bindings[1] = (kira_metal_binding_t){ KIRA_METAL_RES_TEXTURE, 2U, KIRA_SHADER_STAGE_FRAGMENT, 1U, false };
    bindings[2] = (kira_metal_binding_t){ KIRA_METAL_RES_SAMPLER, 1U, KIRA_SHADER_STAGE_FRAGMENT, 1U, false };
    bindings[3] = (kira_metal_binding_t){ KIRA_METAL_RES_ARG_BUFFER, 0U, KIRA_SHADER_STAGE_FRAGMENT, 1U, true };
    if (kira_metal_vk_map_descriptors(bindings, 4U, layout) != KIRA_METAL_OK ||
        layout->api != KIRA_SHADER_API_METAL_VK ||
        layout->set_counts[0] != 1U || layout->set_counts[1] != 1U ||
        layout->set_counts[2] != 1U || layout->set_counts[3] != 1U) {
        rc = -2;
        goto done;
    }

    if (kira_metal_vk_translate_barrier(KIRA_METAL_STAGE_COMPUTE, KIRA_METAL_ACCESS_WRITE,
                                        KIRA_METAL_STAGE_FRAGMENT, KIRA_METAL_ACCESS_SAMPLED,
                                        &barrier) != KIRA_METAL_OK ||
        barrier.src_stage_mask != KIRA_VK_STAGE2_COMPUTE_SHADER ||
        barrier.dst_access_mask != KIRA_VK_ACCESS2_SAMPLED_READ) {
        rc = -3;
        goto done;
    }

    if (kira_metal_vk_derive_cache_key(&lib->functions[0], layout,
                                       KIRA_GPU_VENDOR_LLVMPIPE, 1U, "llvmpipe (LLVM 15)",
                                       &k_sw) != KIRA_METAL_OK ||
        !k_sw.llvmpipe_gl_fallback || k_sw.api != KIRA_SHADER_API_METAL_VK) {
        rc = -4;
        goto done;
    }
    if (kira_metal_vk_derive_cache_key(&lib->functions[0], layout,
                                       0x1002U, 2401U, "RADV NAVI31",
                                       &k_hw) != KIRA_METAL_OK ||
        k_hw.llvmpipe_gl_fallback || k_hw.l1_fnv1a != k_sw.l1_fnv1a ||
        k_hw.l2_digest[0] == k_sw.l2_digest[0]) {
        rc = -5;
        goto done;
    }
done:
    free(lib);
    free(layout);
    return rc;
}

/* ============================================================================
 * Kira-Metal4-ShaderCache
 * Content-addressed precompiled SPIR-V / Fossilize pipeline cache (0 B .bss)
 * ============================================================================ */

#define KIRA_M4_WIRE_HDR_SIZE 56U /* 24B entry + 32B key_hash */
#define KIRA_M4_CHUNK_WORDS   256U

static uint32_t m4_crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
    for (size_t i = 0U; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (unsigned bit = 0U; bit < 8U; bit++) {
            uint32_t mask = 0U - (crc & 1U);
            crc = (crc >> 1) ^ (0xEDB88320U & mask);
        }
    }
    return crc;
}

static uint32_t m4_crc32_spirv_words(const uint32_t *spirv, size_t word_count) {
    uint32_t crc = 0xFFFFFFFFU;
    uint8_t le[4];
    for (size_t i = 0U; i < word_count; i++) {
        wr_u32_le(le, spirv[i]);
        crc = m4_crc32_update(crc, le, sizeof(le));
    }
    return ~crc;
}

static void m4_derive_key_hash(uint64_t key,
                               uint32_t spirv_words,
                               uint32_t payload_crc,
                               uint8_t out_hash[32]) {
    uint64_t st[4] = {
        0x6A09E667F3BCC908ULL,
        0xBB67AE8584CAA73BULL,
        0x3C6EF372FE94F82BULL,
        0xA54FF53A5F1D36F1ULL
    };
    mix_l2_word(st, (uint64_t)KIRA_W47_METAL4_CACHE_MAGIC);
    mix_l2_word(st, key);
    mix_l2_word(st, ((uint64_t)spirv_words << 32) | (uint64_t)payload_crc);
    for (unsigned r = 0U; r < 4U; r++) {
        mix_l2_word(st, key ^ ((uint64_t)r << 48));
    }
    for (size_t i = 0U; i < 4U; i++) {
        wr_u64_le(out_hash + i * 8U, st[i]);
    }
}

static bool m4_ct_memeq(const uint8_t *a, const uint8_t *b, size_t len) {
    uint8_t diff = 0U;
    for (size_t i = 0U; i < len; i++) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0U;
}

static bool m4_cache_dir_valid(const char *cache_dir) {
    size_t len;
    if (cache_dir == NULL || cache_dir[0] == '\0') {
        return false;
    }
    len = strlen(cache_dir);
    if (len == 0U || len >= 240U) {
        return false;
    }
    if (strstr(cache_dir, "..") != NULL) {
        return false;
    }
    for (size_t i = 0U; i < len; i++) {
        unsigned char c = (unsigned char)cache_dir[i];
        if (c < 0x20U || c == 0x7FU) {
            return false;
        }
    }
    return true;
}

static int m4_write_all(int fd, const uint8_t *buf, size_t len) {
    size_t off = 0U;
    while (off < len) {
        ssize_t n = write(fd, buf + off, len - off);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        off += (size_t)n;
    }
    return 0;
}

static int m4_read_all(int fd, uint8_t *buf, size_t len) {
    size_t off = 0U;
    while (off < len) {
        ssize_t n = read(fd, buf + off, len - off);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        off += (size_t)n;
    }
    return 0;
}

uint64_t kira_w47_metal4_pipeline_key(const void *msl_or_spirv,
                                      size_t len,
                                      uint32_t pipeline_flags) {
    uint64_t h = 14695981039346656037ULL; /* FNV-1a 64-bit offset basis */
    uint8_t meta[16];
    size_t eff_len = (msl_or_spirv != NULL) ? len : 0U;

    wr_u32_le(meta + 0U, KIRA_W47_METAL4_CACHE_MAGIC);
    wr_u32_le(meta + 4U, pipeline_flags);
    wr_u64_le(meta + 8U, (uint64_t)eff_len);

    h = fnv1a_update(h, meta, sizeof(meta));
    if (eff_len > 0U) {
        h = fnv1a_update(h, msl_or_spirv, eff_len);
    }
    return h;
}

int kira_w47_metal4_cache_store(const char *cache_dir,
                                uint64_t key,
                                const uint32_t *spirv,
                                size_t word_count) {
    char final_name[64];
    char tmp_name[96];
    uint8_t hdr[KIRA_M4_WIRE_HDR_SIZE];
    uint8_t chunk[KIRA_M4_CHUNK_WORDS * 4U];
    uint32_t payload_crc;
    int dir_fd = -1;
    int lock_fd = -1;
    int tmp_fd = -1;
    int rc = KIRA_METAL_ERR_BAD_RECORD;
    int n_final, n_tmp;

    if (!m4_cache_dir_valid(cache_dir) || spirv == NULL || word_count == 0U) {
        return KIRA_METAL_ERR_ARGS;
    }
    if (word_count > KIRA_W47_METAL4_CACHE_MAX_WORDS) {
        return KIRA_METAL_ERR_BOUNDS;
    }
    if (spirv[0] != KIRA_W47_METAL4_SPIRV_MAGIC) {
        return KIRA_METAL_ERR_MAGIC;
    }

    if (mkdir(cache_dir, 0700) != 0 && errno != EEXIST) {
        return KIRA_METAL_ERR_BOUNDS;
    }

    dir_fd = open(cache_dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dir_fd < 0) {
        return KIRA_METAL_ERR_BOUNDS;
    }

    n_final = snprintf(final_name, sizeof(final_name), "km4c_%016llx.bin",
                       (unsigned long long)key);
    n_tmp = snprintf(tmp_name, sizeof(tmp_name), "km4c_%016llx.tmp.%ld",
                     (unsigned long long)key, (long)getpid());
    if (n_final <= 0 || (size_t)n_final >= sizeof(final_name) ||
        n_tmp <= 0 || (size_t)n_tmp >= sizeof(tmp_name)) {
        (void)close(dir_fd);
        return KIRA_METAL_ERR_BOUNDS;
    }

    lock_fd = openat(dir_fd, ".km4c.lock",
                     O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (lock_fd < 0) {
        (void)close(dir_fd);
        return KIRA_METAL_ERR_BAD_RECORD;
    }
    while (flock(lock_fd, LOCK_EX) != 0) {
        if (errno != EINTR) {
            (void)close(lock_fd);
            (void)close(dir_fd);
            return KIRA_METAL_ERR_BAD_RECORD;
        }
    }

    (void)unlinkat(dir_fd, tmp_name, 0);
    tmp_fd = openat(dir_fd, tmp_name,
                    O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (tmp_fd < 0) {
        rc = KIRA_METAL_ERR_BAD_RECORD;
        goto out_unlock;
    }

    payload_crc = m4_crc32_spirv_words(spirv, word_count);
    wr_u32_le(hdr + 0U, KIRA_W47_METAL4_CACHE_MAGIC);
    wr_u32_le(hdr + 4U, KIRA_W47_METAL4_CACHE_VERSION);
    wr_u64_le(hdr + 8U, key);
    wr_u32_le(hdr + 16U, (uint32_t)word_count);
    wr_u32_le(hdr + 20U, payload_crc);
    m4_derive_key_hash(key, (uint32_t)word_count, payload_crc, hdr + 24U);

    if (m4_write_all(tmp_fd, hdr, sizeof(hdr)) != 0) {
        rc = KIRA_METAL_ERR_TRUNCATED;
        goto out_cleanup_tmp;
    }

    for (size_t off = 0U; off < word_count; off += KIRA_M4_CHUNK_WORDS) {
        size_t batch = word_count - off;
        if (batch > KIRA_M4_CHUNK_WORDS) {
            batch = KIRA_M4_CHUNK_WORDS;
        }
        for (size_t i = 0U; i < batch; i++) {
            wr_u32_le(chunk + i * 4U, spirv[off + i]);
        }
        if (m4_write_all(tmp_fd, chunk, batch * 4U) != 0) {
            rc = KIRA_METAL_ERR_TRUNCATED;
            goto out_cleanup_tmp;
        }
    }

    if (fsync(tmp_fd) != 0) {
        rc = KIRA_METAL_ERR_BAD_RECORD;
        goto out_cleanup_tmp;
    }
    if (close(tmp_fd) != 0) {
        tmp_fd = -1;
        rc = KIRA_METAL_ERR_BAD_RECORD;
        goto out_unlink_tmp;
    }
    tmp_fd = -1;

    if (renameat(dir_fd, tmp_name, dir_fd, final_name) != 0) {
        rc = KIRA_METAL_ERR_BAD_RECORD;
        goto out_unlink_tmp;
    }

    rc = KIRA_METAL_OK;
    goto out_unlock;

out_cleanup_tmp:
    if (tmp_fd >= 0) {
        (void)close(tmp_fd);
        tmp_fd = -1;
    }
out_unlink_tmp:
    (void)unlinkat(dir_fd, tmp_name, 0);
out_unlock:
    (void)flock(lock_fd, LOCK_UN);
    (void)close(lock_fd);
    (void)close(dir_fd);
    return rc;
}

int kira_w47_metal4_cache_load(const char *cache_dir,
                               uint64_t key,
                               uint32_t *out_spirv,
                               size_t max_words,
                               size_t *out_words) {
    char final_name[64];
    uint8_t hdr[KIRA_M4_WIRE_HDR_SIZE];
    uint8_t expected_hash[32];
    uint8_t chunk[KIRA_M4_CHUNK_WORDS * 4U];
    kira_w47_metal4_cache_entry_t entry;
    struct stat st;
    uint32_t crc;
    uint64_t expected_size;
    int dir_fd = -1;
    int fd = -1;
    int n;

    if (out_words != NULL) {
        *out_words = 0U;
    }
    if (!m4_cache_dir_valid(cache_dir) || out_spirv == NULL ||
        max_words == 0U || out_words == NULL) {
        return KIRA_METAL_ERR_ARGS;
    }

    n = snprintf(final_name, sizeof(final_name), "km4c_%016llx.bin",
                 (unsigned long long)key);
    if (n <= 0 || (size_t)n >= sizeof(final_name)) {
        return KIRA_METAL_ERR_BOUNDS;
    }

    dir_fd = open(cache_dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dir_fd < 0) {
        return KIRA_METAL_ERR_BOUNDS;
    }
    fd = openat(dir_fd, final_name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    (void)close(dir_fd);
    if (fd < 0) {
        return KIRA_METAL_ERR_BOUNDS;
    }

    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) ||
        st.st_size < (off_t)KIRA_M4_WIRE_HDR_SIZE) {
        (void)close(fd);
        return KIRA_METAL_ERR_TRUNCATED;
    }

    if (m4_read_all(fd, hdr, sizeof(hdr)) != 0) {
        (void)close(fd);
        return KIRA_METAL_ERR_TRUNCATED;
    }

    entry.magic        = rd_u32_le(hdr + 0U);
    entry.version      = rd_u32_le(hdr + 4U);
    entry.pipeline_key = rd_u64_le(hdr + 8U);
    entry.spirv_words  = rd_u32_le(hdr + 16U);
    entry.payload_crc  = rd_u32_le(hdr + 20U);

    if (entry.magic != KIRA_W47_METAL4_CACHE_MAGIC) {
        (void)close(fd);
        return KIRA_METAL_ERR_MAGIC;
    }
    if (entry.version != KIRA_W47_METAL4_CACHE_VERSION ||
        entry.pipeline_key != key) {
        (void)close(fd);
        return KIRA_METAL_ERR_BAD_RECORD;
    }
    if (entry.spirv_words == 0U ||
        entry.spirv_words > KIRA_W47_METAL4_CACHE_MAX_WORDS) {
        (void)close(fd);
        return KIRA_METAL_ERR_BOUNDS;
    }
    if ((size_t)entry.spirv_words > max_words) {
        (void)close(fd);
        return KIRA_METAL_ERR_OVERFLOW;
    }

    expected_size = (uint64_t)KIRA_M4_WIRE_HDR_SIZE +
                    (uint64_t)entry.spirv_words * 4ULL;
    if ((uint64_t)st.st_size != expected_size) {
        (void)close(fd);
        return KIRA_METAL_ERR_TRUNCATED;
    }

    m4_derive_key_hash(entry.pipeline_key, entry.spirv_words,
                       entry.payload_crc, expected_hash);
    if (!m4_ct_memeq(hdr + 24U, expected_hash, sizeof(expected_hash))) {
        (void)close(fd);
        return KIRA_METAL_ERR_BAD_RECORD;
    }

    crc = 0xFFFFFFFFU;
    for (size_t off = 0U; off < (size_t)entry.spirv_words; off += KIRA_M4_CHUNK_WORDS) {
        size_t batch = (size_t)entry.spirv_words - off;
        if (batch > KIRA_M4_CHUNK_WORDS) {
            batch = KIRA_M4_CHUNK_WORDS;
        }
        if (m4_read_all(fd, chunk, batch * 4U) != 0) {
            (void)close(fd);
            memset(out_spirv, 0, (size_t)entry.spirv_words * sizeof(uint32_t));
            return KIRA_METAL_ERR_TRUNCATED;
        }
        crc = m4_crc32_update(crc, chunk, batch * 4U);
        for (size_t i = 0U; i < batch; i++) {
            out_spirv[off + i] = rd_u32_le(chunk + i * 4U);
        }
    }
    (void)close(fd);

    if ((~crc) != entry.payload_crc) {
        memset(out_spirv, 0, (size_t)entry.spirv_words * sizeof(uint32_t));
        return KIRA_METAL_ERR_BAD_RECORD;
    }
    if (out_spirv[0] != KIRA_W47_METAL4_SPIRV_MAGIC) {
        memset(out_spirv, 0, (size_t)entry.spirv_words * sizeof(uint32_t));
        return KIRA_METAL_ERR_MAGIC;
    }

    *out_words = (size_t)entry.spirv_words;
    return KIRA_METAL_OK;
}

int kira_w47_metal4_cache_selftest(void) {
    char dir[128];
    char entry_path[300];
    char lock_path[300];
    uint32_t valid_spirv[16] = {
        KIRA_W47_METAL4_SPIRV_MAGIC,
        0x00010500U, 0x0008000AU, 0x00000010U,
        0x00000000U, 0x00020011U, 0x00000001U, 0x0003000EU,
        0x00000000U, 0x00000001U, 0x0005000FU, 0x00000004U,
        0x00000004U, 0x6E69616DU, 0x00000000U, 0x000100FD
    };
    uint32_t bad_spirv[4] = { 0xDEADBEEFU, 1U, 2U, 3U };
    uint32_t loaded[16];
    size_t loaded_words = 0U;
    uint64_t k1, k2, k3;
    int rc = 0;
    int fd;
    int n_dir, n_lock, n_entry;

    n_dir = snprintf(dir, sizeof(dir), "/tmp/kira_m4_cache_%ld", (long)getpid());
    if (n_dir <= 0 || (size_t)n_dir >= sizeof(dir)) {
        return -1;
    }
    n_lock = snprintf(lock_path, sizeof(lock_path), "%s/.km4c.lock", dir);
    if (n_lock <= 0 || (size_t)n_lock >= sizeof(lock_path)) {
        return -2;
    }

    /* 1. Deterministic FNV-1a pipeline key */
    k1 = kira_w47_metal4_pipeline_key(valid_spirv, sizeof(valid_spirv), 0x01U);
    k2 = kira_w47_metal4_pipeline_key(valid_spirv, sizeof(valid_spirv), 0x01U);
    k3 = kira_w47_metal4_pipeline_key(valid_spirv, sizeof(valid_spirv), 0x02U);
    if (k1 == 0ULL || k1 != k2 || k1 == k3) {
        return -3;
    }

    n_entry = snprintf(entry_path, sizeof(entry_path), "%s/km4c_%016llx.bin",
                       dir, (unsigned long long)k1);
    if (n_entry <= 0 || (size_t)n_entry >= sizeof(entry_path)) {
        return -4;
    }

    /* 2. Reject invalid cache_dir (.. and empty) and invalid SPIR-V magic */
    if (kira_w47_metal4_cache_store("", k1, valid_spirv, 16U) == KIRA_METAL_OK ||
        kira_w47_metal4_cache_store("/tmp/../tmp/bad_km4c", k1, valid_spirv, 16U) == KIRA_METAL_OK ||
        kira_w47_metal4_cache_store(dir, k1, bad_spirv, 4U) != KIRA_METAL_ERR_MAGIC ||
        kira_w47_metal4_cache_store(dir, k1, valid_spirv, KIRA_W47_METAL4_CACHE_MAX_WORDS + 1U) != KIRA_METAL_ERR_BOUNDS) {
        rc = -5;
        goto cleanup;
    }

    /* 3. Store -> warm load round-trip */
    if (kira_w47_metal4_cache_store(dir, k1, valid_spirv, 16U) != KIRA_METAL_OK) {
        rc = -6;
        goto cleanup;
    }
    memset(loaded, 0, sizeof(loaded));
    if (kira_w47_metal4_cache_load(dir, k1, loaded, 16U, &loaded_words) != KIRA_METAL_OK ||
        loaded_words != 16U ||
        memcmp(loaded, valid_spirv, sizeof(valid_spirv)) != 0) {
        rc = -7;
        goto cleanup;
    }

    /* 4. Corruption rejection (flip a payload byte) */
    fd = open(entry_path, O_RDWR | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        rc = -8;
        goto cleanup;
    }
    {
        uint8_t b = 0U;
        if (lseek(fd, (off_t)(KIRA_M4_WIRE_HDR_SIZE + 8U), SEEK_SET) < 0 ||
            read(fd, &b, 1U) != 1) {
            (void)close(fd);
            rc = -9;
            goto cleanup;
        }
        b ^= 0x5AU;
        if (lseek(fd, (off_t)(KIRA_M4_WIRE_HDR_SIZE + 8U), SEEK_SET) < 0 ||
            write(fd, &b, 1U) != 1) {
            (void)close(fd);
            rc = -10;
            goto cleanup;
        }
        (void)close(fd);
    }
    if (kira_w47_metal4_cache_load(dir, k1, loaded, 16U, &loaded_words) != KIRA_METAL_ERR_BAD_RECORD ||
        loaded_words != 0U) {
        rc = -11;
        goto cleanup;
    }

    /* 5. Truncation rejection */
    if (truncate(entry_path, (off_t)(KIRA_M4_WIRE_HDR_SIZE + 4U)) != 0) {
        rc = -12;
        goto cleanup;
    }
    if (kira_w47_metal4_cache_load(dir, k1, loaded, 16U, &loaded_words) != KIRA_METAL_ERR_TRUNCATED ||
        loaded_words != 0U) {
        rc = -13;
        goto cleanup;
    }

cleanup:
    (void)unlink(entry_path);
    (void)unlink(lock_path);
    (void)rmdir(dir);
    return rc;
}

/* ---- Wave 49 N218: Kira-Metal-VideoToolbox-HWDec (In-Place, 0 B .bss) ---- */
int kira_w49_hwdec_probe(kira_w49_hwdec_ctx_t *ctx,
                         uint32_t has_render_node,
                         uint32_t has_vaapi,
                         uint32_t has_vk_video,
                         uint32_t has_videotoolbox) {
    if (ctx == NULL) {
        return -EINVAL;
    }
    if (ctx->probed != 0U) {
        return 0;
    }
    ctx->probed = 1U;
    ctx->fault_count = 0U;
    ctx->has_render_node = (has_render_node != 0U) ? 1U : 0U;
    ctx->sticky_sw_fallback = 0U;

    if (has_videotoolbox != 0U) {
        ctx->backend = KIRA_W49_HWDEC_VIDEOTOOLBOX;
        return 0;
    }
    if (has_render_node == 0U) {
        ctx->backend = KIRA_W49_HWDEC_SW_FALLBACK;
        ctx->sticky_sw_fallback = 1U;
        return 0;
    }
    if (has_vaapi != 0U) {
        ctx->backend = KIRA_W49_HWDEC_VAAPI;
    } else if (has_vk_video != 0U) {
        ctx->backend = KIRA_W49_HWDEC_VK_VIDEO;
    } else {
        ctx->backend = KIRA_W49_HWDEC_SW_FALLBACK;
        ctx->sticky_sw_fallback = 1U;
    }
    return 0;
}

int kira_w49_hwdec_validate_dmabuf(kira_w49_hwdec_fmt_t fmt,
                                   uint32_t width,
                                   uint32_t height,
                                   const kira_w49_dmabuf_plane_t *planes,
                                   size_t plane_count,
                                   uint64_t backing_size) {
    size_t i = 0U;
    uint32_t bpp = 0U;
    if (planes == NULL || width == 0U || height == 0U ||
        width > 16384U || height > 16384U || backing_size == 0U) {
        return -EINVAL;
    }
    if (plane_count == 0U || plane_count > 2U) {
        return -EINVAL;
    }
    if (fmt == KIRA_W49_HWDEC_FMT_NV12) {
        bpp = 1U;
    } else if (fmt == KIRA_W49_HWDEC_FMT_P010) {
        bpp = 2U;
    } else {
        return -EINVAL;
    }

    for (i = 0U; i < plane_count; ++i) {
        uint64_t min_stride = (uint64_t)width * (uint64_t)bpp;
        uint32_t expected_h = (i == 0U) ? height : ((height + 1U) / 2U);
        uint64_t plane_bytes = 0ULL;
        uint64_t end = 0ULL;
        if (planes[i].stride == 0U || (uint64_t)planes[i].stride < min_stride) {
            return -EINVAL;
        }
        if (planes[i].height < expected_h) {
            return -EINVAL;
        }
        if ((uint64_t)planes[i].height > 0ULL &&
            (uint64_t)planes[i].stride > (UINT64_MAX / (uint64_t)planes[i].height)) {
            return -EOVERFLOW;
        }
        plane_bytes = (uint64_t)planes[i].stride * (uint64_t)planes[i].height;
        if (planes[i].offset > (UINT64_MAX - plane_bytes)) {
            return -EOVERFLOW;
        }
        end = planes[i].offset + plane_bytes;
        if (end > backing_size) {
            return -ERANGE;
        }
    }
    return 0;
}

int kira_w49_hwdec_on_fault(kira_w49_hwdec_ctx_t *ctx, uint32_t device_lost) {
    if (ctx == NULL) {
        return -EINVAL;
    }
    if (ctx->fault_count < UINT32_MAX) {
        ctx->fault_count++;
    }
    if (device_lost != 0U || ctx->fault_count >= 2U) {
        ctx->sticky_sw_fallback = 1U;
        ctx->backend = KIRA_W49_HWDEC_SW_FALLBACK;
    }
    return (int)ctx->sticky_sw_fallback;
}

int kira_w49_hwdec_selftest(void) {
    kira_w49_hwdec_ctx_t ctx;
    kira_w49_dmabuf_plane_t planes[2];
    memset(&ctx, 0, sizeof(ctx));

    /* 1. Headless CI / virtio-gpu without render node latches SW immediately */
    if (kira_w49_hwdec_probe(&ctx, 0U, 1U, 1U, 0U) != 0 ||
        ctx.backend != KIRA_W49_HWDEC_SW_FALLBACK || ctx.sticky_sw_fallback != 1U) {
        return -1;
    }

    /* 2. VAAPI -> VK_VIDEO probe and 2-fault sticky SW latch */
    memset(&ctx, 0, sizeof(ctx));
    if (kira_w49_hwdec_probe(&ctx, 1U, 0U, 1U, 0U) != 0 ||
        ctx.backend != KIRA_W49_HWDEC_VK_VIDEO) {
        return -2;
    }
    if (kira_w49_hwdec_on_fault(&ctx, 0U) != 0 || ctx.sticky_sw_fallback != 0U) {
        return -3;
    }
    if (kira_w49_hwdec_on_fault(&ctx, 0U) != 1 ||
        ctx.backend != KIRA_W49_HWDEC_SW_FALLBACK) {
        return -4;
    }

    /* 3. Valid NV12 2-plane dma-buf + overflow/bounds rejection */
    planes[0].offset = 0ULL;
    planes[0].stride = 1920U;
    planes[0].height = 1080U;
    planes[0].modifier = 0ULL;
    planes[1].offset = 1920ULL * 1080ULL;
    planes[1].stride = 1920U;
    planes[1].height = 540U;
    planes[1].modifier = 0ULL;
    if (kira_w49_hwdec_validate_dmabuf(KIRA_W49_HWDEC_FMT_NV12, 1920U, 1080U,
                                       planes, 2U, 1920ULL * 1620ULL) != 0) {
        return -5;
    }
    planes[1].offset = UINT64_MAX - 64ULL;
    if (kira_w49_hwdec_validate_dmabuf(KIRA_W49_HWDEC_FMT_NV12, 1920U, 1080U,
                                       planes, 2U, UINT64_MAX) != -EOVERFLOW) {
        return -6;
    }
    return 0;
}
