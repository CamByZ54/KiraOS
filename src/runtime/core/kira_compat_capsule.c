#define _GNU_SOURCE

#include "kira_compat_capsule.h"
#include "kira_ed25519.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/openat2.h>
#include <linux/seccomp.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

static void put_le32(uint8_t *dst, uint32_t v)
{
    dst[0] = (uint8_t)(v & 0xFFU);
    dst[1] = (uint8_t)((v >> 8) & 0xFFU);
    dst[2] = (uint8_t)((v >> 16) & 0xFFU);
    dst[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static void put_le64(uint8_t *dst, uint64_t v)
{
    dst[0] = (uint8_t)(v & 0xFFU);
    dst[1] = (uint8_t)((v >> 8) & 0xFFU);
    dst[2] = (uint8_t)((v >> 16) & 0xFFU);
    dst[3] = (uint8_t)((v >> 24) & 0xFFU);
    dst[4] = (uint8_t)((v >> 32) & 0xFFU);
    dst[5] = (uint8_t)((v >> 40) & 0xFFU);
    dst[6] = (uint8_t)((v >> 48) & 0xFFU);
    dst[7] = (uint8_t)((v >> 56) & 0xFFU);
}

static int is_valid_rule_kind(uint32_t kind)
{
    return (kind == (uint32_t)KIRA_COMPAT_ERRNO_STUB ||
            kind == (uint32_t)KIRA_COMPAT_ENV_LOCK ||
            kind == (uint32_t)KIRA_COMPAT_ADDFD_RO);
}

static int validate_capsule_bounds(const kira_compat_capsule_t *cap)
{
    if (!cap) {
        return -EINVAL;
    }
    if (cap->version == 0U || cap->rule_count > KIRA_COMPAT_MAX_RULES) {
        return -EINVAL;
    }
    size_t app_len = strnlen(cap->app_id, sizeof(cap->app_id));
    if (app_len == 0U || app_len >= sizeof(cap->app_id)) {
        return -EINVAL;
    }

    for (uint32_t i = 0U; i < cap->rule_count; i++) {
        const kira_compat_rule_t *r = &cap->rules[i];
        if (!is_valid_rule_kind(r->kind)) {
            return -EINVAL;
        }
        size_t key_len = strnlen(r->key, sizeof(r->key));
        if (key_len == 0U || key_len >= sizeof(r->key)) {
            return -EINVAL;
        }
        size_t val_len = strnlen(r->value, sizeof(r->value));
        if (val_len >= sizeof(r->value)) {
            return -EINVAL;
        }
    }
    return 0;
}

size_t kira_compat_build_transcript(const kira_compat_capsule_t *cap,
                                    uint8_t *out, size_t out_cap)
{
    static const char domain_sep[KIRA_COMPAT_DOMAIN_SEP_LEN] =
        KIRA_COMPAT_DOMAIN_SEP;

    if (!cap || cap->rule_count > KIRA_COMPAT_MAX_RULES) {
        return 0U;
    }
    if (out == NULL && out_cap != 0U) {
        return 0U;
    }

    size_t app_len = strnlen(cap->app_id, sizeof(cap->app_id));
    if (app_len >= sizeof(cap->app_id)) {
        return 0U;
    }

    /* Precompute exact required transcript size. */
    size_t needed = KIRA_COMPAT_DOMAIN_SEP_LEN + 4U + 4U + app_len + 4U;
    for (uint32_t i = 0U; i < cap->rule_count; i++) {
        size_t key_len = strnlen(cap->rules[i].key, sizeof(cap->rules[i].key));
        size_t val_len = strnlen(cap->rules[i].value, sizeof(cap->rules[i].value));
        if (key_len >= sizeof(cap->rules[i].key) ||
            val_len >= sizeof(cap->rules[i].value)) {
            return 0U;
        }
        needed += 4U + 4U + 4U + key_len + 4U + val_len;
    }

    if (out == NULL) {
        return needed;
    }
    if (out_cap < needed) {
        return 0U;
    }

    size_t pos = 0U;
    memcpy(out + pos, domain_sep, KIRA_COMPAT_DOMAIN_SEP_LEN);
    pos += KIRA_COMPAT_DOMAIN_SEP_LEN;

    put_le32(out + pos, cap->version);
    pos += 4U;

    put_le32(out + pos, (uint32_t)app_len);
    pos += 4U;
    if (app_len > 0U) {
        memcpy(out + pos, cap->app_id, app_len);
        pos += app_len;
    }

    put_le32(out + pos, cap->rule_count);
    pos += 4U;

    for (uint32_t i = 0U; i < cap->rule_count; i++) {
        const kira_compat_rule_t *r = &cap->rules[i];
        size_t key_len = strnlen(r->key, sizeof(r->key));
        size_t val_len = strnlen(r->value, sizeof(r->value));

        put_le32(out + pos, r->kind);
        pos += 4U;

        put_le32(out + pos, (uint32_t)r->err_code);
        pos += 4U;

        put_le32(out + pos, (uint32_t)key_len);
        pos += 4U;
        if (key_len > 0U) {
            memcpy(out + pos, r->key, key_len);
            pos += key_len;
        }

        put_le32(out + pos, (uint32_t)val_len);
        pos += 4U;
        if (val_len > 0U) {
            memcpy(out + pos, r->value, val_len);
            pos += val_len;
        }
    }

    return pos;
}

int kira_compat_verify_capsule(const kira_compat_capsule_t *cap,
                               const uint8_t pubkey[32])
{
    if (!cap || !pubkey) {
        return -EINVAL;
    }

    int rc = validate_capsule_bounds(cap);
    if (rc != 0) {
        return rc;
    }

    uint8_t transcript[KIRA_COMPAT_TRANSCRIPT_MAX];
    size_t tlen = kira_compat_build_transcript(cap, transcript,
                                               sizeof(transcript));
    if (tlen == 0U) {
        return -EINVAL;
    }

    int valid = kira_ed25519_verify(pubkey, transcript, tlen, cap->sig);
    kira_ed25519_memzero(transcript, sizeof(transcript));

    return (valid == 1) ? 0 : -EBADMSG;
}

static int is_safe_rel_path(const char *path)
{
    if (!path || path[0] == '\0' || path[0] == '/') {
        return 0;
    }

    const char *p = path;
    while (*p != '\0') {
        const char *seg_start = p;
        while (*p != '\0' && *p != '/') {
            p++;
        }
        size_t seg_len = (size_t)(p - seg_start);
        if (seg_len == 2U && seg_start[0] == '.' && seg_start[1] == '.') {
            return 0;
        }
        if (*p == '/') {
            p++;
        }
    }
    return 1;
}

static int default_notif_valid(int notif_fd, uint64_t notif_id)
{
    uint64_t id = notif_id;
    if (notif_fd < 0) {
        return -EBADF;
    }
    if (ioctl(notif_fd, SECCOMP_IOCTL_NOTIF_ID_VALID, &id) < 0) {
        return -errno;
    }
    return 0;
}

int kira_compat_handle_addfd(int notif_fd, uint64_t notif_id,
                             int root_dirfd, const char *rel_path,
                             kira_compat_notif_valid_fn valid_fn,
                             int *out_fd)
{
    if (out_fd) {
        *out_fd = -1;
    }

    if (!is_safe_rel_path(rel_path)) {
        return -EACCES;
    }
    if (!out_fd || root_dirfd < 0) {
        return -EINVAL;
    }

    kira_compat_notif_valid_fn check_fn =
        valid_fn ? valid_fn : default_notif_valid;

    /* Pre-open notification validity check. */
    int rc = check_fn(notif_fd, notif_id);
    if (rc != 0) {
        return (rc < 0) ? rc : -ENOENT;
    }

    int fd = -1;
#ifdef SYS_openat2
    struct open_how how;
    memset(&how, 0, sizeof(how));
    how.flags = (uint64_t)(O_RDONLY | O_CLOEXEC);
    how.mode = 0U;
    how.resolve = (uint64_t)(RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS);

    long sys_rc = syscall(SYS_openat2, root_dirfd, rel_path, &how, sizeof(how));
    if (sys_rc >= 0) {
        fd = (int)sys_rc;
    } else {
        return -errno;
    }
#else
    fd = openat(root_dirfd, rel_path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
#endif

    if (fd < 0) {
        return -errno;
    }

    /* Post-open TOCTOU guard: re-verify notification ID is still valid. */
    rc = check_fn(notif_fd, notif_id);
    if (rc != 0) {
        close(fd);
        return -ENOENT;
    }

    *out_fd = fd;
    return 0;
}

/* ---- Built-in self-test helpers ---- */

static int selftest_always_valid(int notif_fd, uint64_t notif_id)
{
    (void)notif_fd;
    (void)notif_id;
    return 0;
}

static int g_selftest_toctou_calls = 0;

static int selftest_toctou_race(int notif_fd, uint64_t notif_id)
{
    (void)notif_fd;
    (void)notif_id;
    g_selftest_toctou_calls++;
    /* First (pre-open) check passes; second (post-open) check fails. */
    return (g_selftest_toctou_calls == 1) ? 0 : -ENOENT;
}

int kira_compat_selftest(void)
{
    /* 1. Generate deterministic test Ed25519 keypair. */
    uint8_t seed[32];
    for (size_t i = 0U; i < sizeof(seed); i++) {
        seed[i] = (uint8_t)(0x3AU ^ (uint8_t)(i * 7U + 1U));
    }
    uint8_t pubkey[32];
    kira_ed25519_derive_public(seed, pubkey);

    /* 2. Build and sign a valid capsule. */
    kira_compat_capsule_t cap;
    memset(&cap, 0, sizeof(cap));
    memcpy(cap.app_id, "com.kiraos.compat.selftest", 26U);
    cap.version = 1U;
    cap.rule_count = 3U;

    cap.rules[0].kind = (uint32_t)KIRA_COMPAT_ERRNO_STUB;
    cap.rules[0].err_code = -ENOSYS;
    memcpy(cap.rules[0].key, "io_uring_setup", 14U);
    memcpy(cap.rules[0].value, "stub", 4U);

    cap.rules[1].kind = (uint32_t)KIRA_COMPAT_ENV_LOCK;
    cap.rules[1].err_code = 0;
    memcpy(cap.rules[1].key, "LD_PRELOAD", 10U);
    memcpy(cap.rules[1].value, "", 1U);

    cap.rules[2].kind = (uint32_t)KIRA_COMPAT_ADDFD_RO;
    cap.rules[2].err_code = 0;
    memcpy(cap.rules[2].key, "stat", 4U);
    memcpy(cap.rules[2].value, "/proc/self", 10U);

    uint8_t transcript[KIRA_COMPAT_TRANSCRIPT_MAX];
    size_t tlen = kira_compat_build_transcript(&cap, transcript,
                                               sizeof(transcript));
    if (tlen == 0U) {
        kira_ed25519_memzero(seed, sizeof(seed));
        return -EINVAL;
    }

    kira_ed25519_sign(seed, pubkey, transcript, tlen, cap.sig);
    kira_ed25519_memzero(seed, sizeof(seed));

    /* 3. Valid signature must pass. */
    if (kira_compat_verify_capsule(&cap, pubkey) != 0) {
        return -EBADMSG;
    }

    /* 4. Tampered rule must fail with -EBADMSG. */
    kira_compat_capsule_t tampered = cap;
    tampered.rules[0].err_code = -EPERM;
    if (kira_compat_verify_capsule(&tampered, pubkey) != -EBADMSG) {
        return -EFAULT;
    }

    /* 5. handle_addfd valid pass, TOCTOU post-open invalidation, and '..' traversal. */
    int root_dirfd = open("/proc/self", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (root_dirfd < 0) {
        return -errno;
    }

    int out_fd = -1;
    int rc = kira_compat_handle_addfd(99, 0x1234ULL, root_dirfd, "stat",
                                      selftest_always_valid, &out_fd);
    if (rc != 0 || out_fd < 0) {
        if (out_fd >= 0) {
            close(out_fd);
        }
        close(root_dirfd);
        return (rc != 0) ? rc : -EIO;
    }
    close(out_fd);

    /* Simulated TOCTOU race: valid pre-open, invalidated post-open -> -ENOENT. */
    g_selftest_toctou_calls = 0;
    out_fd = -1;
    rc = kira_compat_handle_addfd(99, 0x5678ULL, root_dirfd, "stat",
                                  selftest_toctou_race, &out_fd);
    if (rc != -ENOENT || out_fd != -1 || g_selftest_toctou_calls != 2) {
        if (out_fd >= 0) {
            close(out_fd);
        }
        close(root_dirfd);
        return -EFAULT;
    }

    /* '..' traversal rejection -> -EACCES. */
    out_fd = -1;
    rc = kira_compat_handle_addfd(99, 0x9999ULL, root_dirfd, "../stat",
                                  selftest_always_valid, &out_fd);
    close(root_dirfd);
    if (rc != -EACCES || out_fd != -1) {
        if (out_fd >= 0) {
            close(out_fd);
        }
        return -EFAULT;
    }

    return 0;
}

/* ---- RFC-W27-T3 (N46): Kira-ActMap Zero-XML Sealed memfd ---- */

static int is_valid_actmap_target(uint32_t kind)
{
    return (kind == (uint32_t)KIRA_ACTMAP_LINUX_ELF ||
            kind == (uint32_t)KIRA_ACTMAP_PROTON_PE ||
            kind == (uint32_t)KIRA_ACTMAP_ANDROID_PWA);
}

static int has_control_chars(const char *s, size_t len)
{
    for (size_t i = 0U; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20U || c == 0x7FU) {
            return 1;
        }
    }
    return 0;
}

static int is_safe_actmap_path(const char *path, size_t len)
{
    if (len == 0U) {
        return 0;
    }
    if (has_control_chars(path, len)) {
        return 0;
    }
    if (strstr(path, "..") != NULL) {
        return 0;
    }
    return 1;
}

size_t kira_actmap_build_transcript(const kira_actmap_t *map,
                                    uint8_t *out, size_t out_cap)
{
    static const char domain_sep[KIRA_ACTMAP_DOMAIN_SEP_LEN] =
        KIRA_ACTMAP_DOMAIN_SEP;

    if (!map || map->entry_count > KIRA_ACTMAP_MAX_ENTRIES) {
        return 0U;
    }
    if (out == NULL && out_cap != 0U) {
        return 0U;
    }

    size_t magic_len = strnlen(map->magic, sizeof(map->magic));
    if (magic_len >= sizeof(map->magic)) {
        return 0U;
    }

    /* Precompute exact required transcript size. */
    size_t needed = KIRA_ACTMAP_DOMAIN_SEP_LEN +
                    4U + magic_len +
                    4U + /* version */
                    4U + /* target_kind */
                    8U + /* epoch */
                    4U;  /* entry_count */

    for (uint32_t i = 0U; i < map->entry_count; i++) {
        const kira_actmap_entry_t *e = &map->entries[i];
        size_t soname_len = strnlen(e->soname, sizeof(e->soname));
        size_t path_len = strnlen(e->resolved_path, sizeof(e->resolved_path));
        if (soname_len >= sizeof(e->soname) ||
            path_len >= sizeof(e->resolved_path)) {
            return 0U;
        }
        needed += 4U + soname_len +
                  4U + path_len +
                  KIRA_ACTMAP_SHA256_SIZE +
                  4U; /* flags */
    }

    if (out == NULL) {
        return needed;
    }
    if (out_cap < needed) {
        return 0U;
    }

    size_t pos = 0U;
    memcpy(out + pos, domain_sep, KIRA_ACTMAP_DOMAIN_SEP_LEN);
    pos += KIRA_ACTMAP_DOMAIN_SEP_LEN;

    put_le32(out + pos, (uint32_t)magic_len);
    pos += 4U;
    if (magic_len > 0U) {
        memcpy(out + pos, map->magic, magic_len);
        pos += magic_len;
    }

    put_le32(out + pos, map->version);
    pos += 4U;

    put_le32(out + pos, map->target_kind);
    pos += 4U;

    put_le64(out + pos, map->epoch);
    pos += 8U;

    put_le32(out + pos, map->entry_count);
    pos += 4U;

    for (uint32_t i = 0U; i < map->entry_count; i++) {
        const kira_actmap_entry_t *e = &map->entries[i];
        size_t soname_len = strnlen(e->soname, sizeof(e->soname));
        size_t path_len = strnlen(e->resolved_path, sizeof(e->resolved_path));

        put_le32(out + pos, (uint32_t)soname_len);
        pos += 4U;
        if (soname_len > 0U) {
            memcpy(out + pos, e->soname, soname_len);
            pos += soname_len;
        }

        put_le32(out + pos, (uint32_t)path_len);
        pos += 4U;
        if (path_len > 0U) {
            memcpy(out + pos, e->resolved_path, path_len);
            pos += path_len;
        }

        memcpy(out + pos, e->sha256, KIRA_ACTMAP_SHA256_SIZE);
        pos += KIRA_ACTMAP_SHA256_SIZE;

        put_le32(out + pos, e->flags);
        pos += 4U;
    }

    return pos;
}

static int write_all_fd(int fd, const uint8_t *buf, size_t len)
{
    size_t off = 0U;
    while (off < len) {
        ssize_t n = write(fd, buf + off, len - off);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -errno;
        }
        if (n == 0) {
            return -EIO;
        }
        off += (size_t)n;
    }
    return 0;
}

int kira_actmap_verify_and_seal_memfd(const kira_actmap_t *map,
                                      const uint8_t pubkey[32],
                                      uint64_t min_epoch,
                                      int *out_memfd)
{
    if (out_memfd) {
        *out_memfd = -1;
    }

    if (!map || !pubkey || !out_memfd) {
        return -EINVAL;
    }

    size_t magic_len = strnlen(map->magic, sizeof(map->magic));
    if (magic_len >= sizeof(map->magic) ||
        strcmp(map->magic, KIRA_ACTMAP_MAGIC) != 0) {
        return -EINVAL;
    }

    if (map->version == 0U || !is_valid_actmap_target(map->target_kind)) {
        return -EINVAL;
    }

    if (map->epoch < min_epoch) {
        return -EACCES;
    }

    if (map->entry_count == 0U || map->entry_count > KIRA_ACTMAP_MAX_ENTRIES) {
        return -EINVAL;
    }

    for (uint32_t i = 0U; i < map->entry_count; i++) {
        const kira_actmap_entry_t *e = &map->entries[i];

        size_t soname_len = strnlen(e->soname, sizeof(e->soname));
        if (soname_len == 0U || soname_len >= sizeof(e->soname)) {
            return -EINVAL;
        }
        if (has_control_chars(e->soname, soname_len)) {
            return -EACCES;
        }

        size_t path_len = strnlen(e->resolved_path, sizeof(e->resolved_path));
        if (path_len >= sizeof(e->resolved_path)) {
            return -EINVAL;
        }
        if (!is_safe_actmap_path(e->resolved_path, path_len)) {
            return -EACCES;
        }
    }

    uint8_t transcript[KIRA_ACTMAP_TRANSCRIPT_MAX];
    size_t tlen = kira_actmap_build_transcript(map, transcript,
                                               sizeof(transcript));
    if (tlen == 0U) {
        return -EINVAL;
    }

    int valid = kira_ed25519_verify(pubkey, transcript, tlen, map->sig);
    kira_ed25519_memzero(transcript, sizeof(transcript));
    if (valid != 1) {
        return -EBADMSG;
    }

    int fd = memfd_create("kira-actmap", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (fd < 0) {
        return -errno;
    }

    int rc = write_all_fd(fd, (const uint8_t *)map, sizeof(*map));
    if (rc != 0) {
        close(fd);
        return rc;
    }

    if (lseek(fd, 0, SEEK_SET) < 0) {
        int err = errno;
        close(fd);
        return -err;
    }

    if (fcntl(fd, F_ADD_SEALS,
              F_SEAL_WRITE | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_SEAL) < 0) {
        int err = errno;
        close(fd);
        return -err;
    }

    *out_memfd = fd;
    return 0;
}

int kira_actmap_selftest(void)
{
    /* 1. Generate deterministic test Ed25519 keypair. */
    uint8_t seed[32];
    for (size_t i = 0U; i < sizeof(seed); i++) {
        seed[i] = (uint8_t)(0x5CU ^ (uint8_t)(i * 13U + 3U));
    }
    uint8_t pubkey[32];
    kira_ed25519_derive_public(seed, pubkey);

    /* 2. Build and sign a valid KIRA-ACTMAP-V1 map. */
    kira_actmap_t map;
    memset(&map, 0, sizeof(map));
    memcpy(map.magic, KIRA_ACTMAP_MAGIC, sizeof(KIRA_ACTMAP_MAGIC));
    map.version = 1U;
    map.target_kind = (uint32_t)KIRA_ACTMAP_LINUX_ELF;
    map.epoch = 42ULL;
    map.entry_count = 2U;

    memcpy(map.entries[0].soname, "libvulkan.so.1", 14U);
    memcpy(map.entries[0].resolved_path, "/usr/lib/kira/libvulkan.so.1", 28U);
    for (size_t i = 0U; i < KIRA_ACTMAP_SHA256_SIZE; i++) {
        map.entries[0].sha256[i] = (uint8_t)(0x10U + i);
    }
    map.entries[0].flags = 0x1U;

    memcpy(map.entries[1].soname, "libEGL.so.1", 11U);
    memcpy(map.entries[1].resolved_path, "/usr/lib/kira/libEGL.so.1", 25U);
    for (size_t i = 0U; i < KIRA_ACTMAP_SHA256_SIZE; i++) {
        map.entries[1].sha256[i] = (uint8_t)(0x80U + i);
    }
    map.entries[1].flags = 0x2U;

    uint8_t transcript[KIRA_ACTMAP_TRANSCRIPT_MAX];
    size_t tlen = kira_actmap_build_transcript(&map, transcript,
                                               sizeof(transcript));
    if (tlen == 0U) {
        kira_ed25519_memzero(seed, sizeof(seed));
        return -EINVAL;
    }

    kira_ed25519_sign(seed, pubkey, transcript, tlen, map.sig);
    kira_ed25519_memzero(transcript, sizeof(transcript));

    /* 3. Verify and seal memfd, then confirm write fails with EPERM. */
    int memfd = -1;
    int rc = kira_actmap_verify_and_seal_memfd(&map, pubkey, 42ULL, &memfd);
    if (rc != 0 || memfd < 0) {
        kira_ed25519_memzero(seed, sizeof(seed));
        if (memfd >= 0) {
            close(memfd);
        }
        return (rc != 0) ? rc : -EIO;
    }

    uint8_t probe = 0xFFU;
    errno = 0;
    ssize_t w = write(memfd, &probe, 1U);
    int write_err = errno;
    close(memfd);
    if (w != -1 || write_err != EPERM) {
        kira_ed25519_memzero(seed, sizeof(seed));
        return -EFAULT;
    }

    /* 4. Tampered entry must fail with -EBADMSG. */
    kira_actmap_t tampered = map;
    tampered.entries[0].flags ^= 0xFFU;
    memfd = -1;
    rc = kira_actmap_verify_and_seal_memfd(&tampered, pubkey, 42ULL, &memfd);
    if (rc != -EBADMSG || memfd != -1) {
        kira_ed25519_memzero(seed, sizeof(seed));
        if (memfd >= 0) {
            close(memfd);
        }
        return -EFAULT;
    }

    /* 5. '..' path traversal must fail with -EACCES (even if signed). */
    kira_actmap_t traversal = map;
    memset(traversal.entries[0].resolved_path, 0,
           sizeof(traversal.entries[0].resolved_path));
    memcpy(traversal.entries[0].resolved_path,
           "/usr/lib/../etc/evil.so", 23U);
    tlen = kira_actmap_build_transcript(&traversal, transcript,
                                        sizeof(transcript));
    if (tlen > 0U) {
        kira_ed25519_sign(seed, pubkey, transcript, tlen, traversal.sig);
        kira_ed25519_memzero(transcript, sizeof(transcript));
    }
    kira_ed25519_memzero(seed, sizeof(seed));

    memfd = -1;
    rc = kira_actmap_verify_and_seal_memfd(&traversal, pubkey, 42ULL, &memfd);
    if (rc != -EACCES || memfd != -1) {
        if (memfd >= 0) {
            close(memfd);
        }
        return -EFAULT;
    }

    /* 6. Epoch rollback must fail with -EACCES. */
    memfd = -1;
    rc = kira_actmap_verify_and_seal_memfd(&map, pubkey, 43ULL, &memfd);
    if (rc != -EACCES || memfd != -1) {
        if (memfd >= 0) {
            close(memfd);
        }
        return -EFAULT;
    }

    return 0;
}

/* ---- N232: Kira-DOS-INT21-FAT-CompatABI (Wave 49 In-Place, 0 B .bss) ---- */
static char kira_w49_ascii_up(char ch) {
    return (ch >= 'a' && ch <= 'z') ? (char)(ch - ('a' - 'A')) : ch;
}

static int kira_w49_is_reserved_dos_comp(const char *comp, size_t len, int *err_out) {
    char stem[8] = {0};
    size_t slen = 0U;
    size_t i = 0U;
    for (i = 0U; i < len; ++i) {
        uint8_t b = (uint8_t)comp[i];
        if (b == 0xC2U && (i + 1U) < len) {
            uint8_t b2 = (uint8_t)comp[i + 1U];
            if (b2 == 0xB9U || b2 == 0xB2U || b2 == 0xB3U) {
                *err_out = -EILSEQ;
                return 1;
            }
        }
        if (b < 0x20U) {
            *err_out = -EILSEQ;
            return 1;
        }
    }
    while (len > 0U && (comp[len - 1U] == '.' || comp[len - 1U] == ' ')) {
        len--;
    }
    if (len == 0U) {
        *err_out = -EACCES;
        return 1;
    }
    while (slen < len && comp[slen] != '.' && slen < sizeof(stem) - 1U) {
        stem[slen] = kira_w49_ascii_up(comp[slen]);
        slen++;
    }
    while (slen > 0U && stem[slen - 1U] == ' ') {
        slen--;
    }
    stem[slen] = '\0';
    if ((slen == 3U && (memcmp(stem, "CON", 3U) == 0 || memcmp(stem, "PRN", 3U) == 0 ||
                        memcmp(stem, "AUX", 3U) == 0 || memcmp(stem, "NUL", 3U) == 0)) ||
        (slen == 4U && (memcmp(stem, "COM", 3U) == 0 || memcmp(stem, "LPT", 3U) == 0) &&
         stem[3] >= '1' && stem[3] <= '9')) {
        *err_out = -EACCES;
        return 1;
    }
    return 0;
}

int kira_w49_dos_canonicalize_path(const char *raw_path, size_t raw_len,
                                   char *out_rel, size_t out_cap) {
    size_t i = 0U;
    size_t w = 0U;
    if (raw_path == NULL || out_rel == NULL || raw_len == 0U || out_cap < 2U) {
        return -EINVAL;
    }
    for (i = 0U; i < raw_len; ++i) {
        if (raw_path[i] == '\0') {
            return -EILSEQ;
        }
    }
    i = 0U;
    while (i < raw_len) {
        size_t start;
        size_t clen;
        int cerr = 0;
        while (i < raw_len && (raw_path[i] == '/' || raw_path[i] == '\\')) {
            i++;
        }
        if (i >= raw_len) {
            break;
        }
        start = i;
        while (i < raw_len && raw_path[i] != '/' && raw_path[i] != '\\') {
            i++;
        }
        clen = i - start;
        if (clen == 1U && raw_path[start] == '.') {
            continue;
        }
        if (clen == 2U && raw_path[start] == '.' && raw_path[start + 1U] == '.') {
            return -EACCES;
        }
        if (kira_w49_is_reserved_dos_comp(&raw_path[start], clen, &cerr)) {
            return cerr;
        }
        if (w > 0U) {
            if (w + 1U >= out_cap) {
                return -ENAMETOOLONG;
            }
            out_rel[w++] = '/';
        }
        if (w + clen >= out_cap) {
            return -ENAMETOOLONG;
        }
        memcpy(&out_rel[w], &raw_path[start], clen);
        w += clen;
    }
    if (w == 0U) {
        return -EINVAL;
    }
    out_rel[w] = '\0';
    return 0;
}

kira_w49_dos_err_t kira_w49_dos_errno_classify(int unix_errno) {
    kira_w49_dos_err_t d = {31U, 10U, 4U, 1U, {0, 0, 0}};
    int e = (unix_errno < 0) ? -unix_errno : unix_errno;
    if (e == ENOENT) { d.dos_ext_err = 2U; d.err_class = 8U; d.action = 3U; d.locus = 2U; }
    else if (e == EACCES || e == EPERM || e == EILSEQ) { d.dos_ext_err = 5U; d.err_class = 3U; d.action = 4U; d.locus = 2U; }
    else if (e == EEXIST) { d.dos_ext_err = 80U; d.err_class = 12U; d.action = 3U; d.locus = 2U; }
    else if (e == ENAMETOOLONG || e == EINVAL) { d.dos_ext_err = 123U; d.err_class = 7U; d.action = 4U; d.locus = 1U; }
    return d;
}

int kira_w49_n232_selftest(void) {
    char buf[128] = {0};
    if (kira_w49_dos_canonicalize_path("PROGRA~1\\app\\data.bin", 21U, buf, sizeof(buf)) != 0 ||
        strcmp(buf, "PROGRA~1/app/data.bin") != 0) {
        return -1;
    }
    if (kira_w49_dos_canonicalize_path("COM\xC2\xB9.txt", 9U, buf, sizeof(buf)) != -EILSEQ ||
        kira_w49_dos_canonicalize_path("LPT2 .log", 9U, buf, sizeof(buf)) != -EACCES ||
        kira_w49_dos_canonicalize_path("CON...", 6U, buf, sizeof(buf)) != -EACCES ||
        kira_w49_dos_canonicalize_path("PROGRA~1\\..\\..\\etc\\passwd", 25U, buf, sizeof(buf)) != -EACCES) {
        return -2;
    }
    if (kira_w49_dos_errno_classify(-EACCES).dos_ext_err != 5U ||
        kira_w49_dos_errno_classify(-ENOENT).dos_ext_err != 2U) {
        return -3;
    }
    return 0;
}
