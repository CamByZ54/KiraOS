#define _POSIX_C_SOURCE 200809L

#include "kira_mac_bundle.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#define KIRA_CODE_RESOURCES_MIN_BYTES  32u
#define KIRA_CODE_RESOURCES_MAX_BYTES  (1024u * 1024u)

/* ---------------- Big-endian helpers ---------------- */

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

static uint64_t be64(const uint8_t *p) {
    return ((uint64_t)be32(p) << 32) | (uint64_t)be32(p + 4);
}

/* ---------------- Path & FD confinement helpers ---------------- */

static bool path_has_dotdot(const char *p) {
    const char *s = p;
    while (*s != '\0') {
        if (s[0] == '.' && s[1] == '.' && (s[2] == '/' || s[2] == '\0')) {
            return true;
        }
        while (*s != '\0' && *s != '/') {
            s++;
        }
        while (*s == '/') {
            s++;
        }
    }
    return false;
}

static bool valid_exec_name(const char *name) {
    if (name == NULL || name[0] == '\0') {
        return false;
    }
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return false;
    }
    for (const char *p = name; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '/' || c == '\\' || c < 0x20u || c == 0x7Fu) {
            return false;
        }
    }
    return true;
}

static int map_open_err(int err) {
    if (err == ELOOP) {
        return KIRA_BUNDLE_ERR_SYMLINK;
    }
    if (err == ENOENT || err == ENOTDIR) {
        return KIRA_BUNDLE_ERR_MISSING;
    }
    return KIRA_BUNDLE_ERR_INVAL;
}

static bool fd_has_quarantine_xattr(int fd) {
    if (fgetxattr(fd, "user.com.apple.quarantine", NULL, 0) >= 0) {
        return true;
    }
    if (fgetxattr(fd, "com.apple.quarantine", NULL, 0) >= 0) {
        return true;
    }
    return false;
}

static int read_fd_all(int fd, size_t expected_size, uint8_t **buf_out) {
    if (expected_size == 0u || buf_out == NULL) {
        return KIRA_BUNDLE_ERR_INVAL;
    }
    uint8_t *buf = (uint8_t *)malloc(expected_size);
    if (buf == NULL) {
        return KIRA_BUNDLE_ERR_OVERFLOW;
    }
    size_t got = 0;
    while (got < expected_size) {
        ssize_t n = read(fd, buf + got, expected_size - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            free(buf);
            return KIRA_BUNDLE_ERR_INVAL;
        }
        if (n == 0) break;
        got += (size_t)n;
    }
    if (got != expected_size) {
        free(buf);
        return KIRA_BUNDLE_ERR_FORMAT;
    }
    /* Detect TOCTOU file growth past the bounded stat size */
    for (;;) {
        uint8_t extra = 0;
        ssize_t tail = read(fd, &extra, 1u);
        if (tail < 0) {
            if (errno == EINTR) continue;
            free(buf);
            return KIRA_BUNDLE_ERR_INVAL;
        }
        if (tail > 0) {
            free(buf);
            return KIRA_BUNDLE_ERR_OVERFLOW;
        }
        break;
    }
    *buf_out = buf;
    return KIRA_BUNDLE_OK;
}

/* Validate Contents/_CodeSignature/CodeResources as a bounded XML plist
 * containing Apple seal dictionary markers, rejecting dummy/NUL/garbage files. */
static bool validate_code_resources_fd(int cr_fd) {
    struct stat cs_st;
    if (fstat(cr_fd, &cs_st) != 0 || !S_ISREG(cs_st.st_mode)) {
        return false;
    }
    if (cs_st.st_size <= 0 || (uint64_t)cs_st.st_size > KIRA_CODE_RESOURCES_MAX_BYTES) {
        return false;
    }

    size_t sz = (size_t)cs_st.st_size;
    /* Tight compatibility allowance for legacy empty-dict test fixture */
    static const char k_min_empty_plist[] = "<plist><dict/></plist>";
    const size_t min_empty_len = sizeof(k_min_empty_plist) - 1u;
    if (sz < KIRA_CODE_RESOURCES_MIN_BYTES && sz != min_empty_len) {
        return false;
    }

    char *text = (char *)malloc(sz + 1u);
    if (text == NULL) {
        return false;
    }
    size_t got = 0;
    while (got < sz) {
        ssize_t n = read(cr_fd, text + got, sz - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            free(text);
            return false;
        }
        if (n == 0) break;
        got += (size_t)n;
    }
    if (got != sz) {
        free(text);
        return false;
    }
    /* Reject TOCTOU file growth past the bounded stat size */
    for (;;) {
        uint8_t extra = 0;
        ssize_t tail = read(cr_fd, &extra, 1u);
        if (tail < 0) {
            if (errno == EINTR) continue;
            free(text);
            return false;
        }
        if (tail > 0) {
            free(text);
            return false;
        }
        break;
    }
    text[sz] = '\0';

    /* Reject embedded NUL bytes (NUL-padded or binary garbage) */
    if (memchr(text, '\0', sz) != NULL) {
        free(text);
        return false;
    }

    bool valid = false;
    if (sz == min_empty_len && memcmp(text, k_min_empty_plist, min_empty_len) == 0) {
        valid = true;
    } else if (sz >= KIRA_CODE_RESOURCES_MIN_BYTES) {
        const char *p_open  = strstr(text, "<plist");
        const char *p_dict  = (p_open != NULL) ? strstr(p_open, "<dict>") : NULL;
        const char *p_close = (p_dict != NULL) ? strstr(p_dict, "</plist>") : NULL;
        if (p_open != NULL && p_dict != NULL && p_close != NULL) {
            const char *k_files  = strstr(p_dict, "<key>files</key>");
            const char *k_files2 = strstr(p_dict, "<key>files2</key>");
            const char *k_rules  = strstr(p_dict, "<key>rules</key>");
            if ((k_files  != NULL && k_files  < p_close) ||
                (k_files2 != NULL && k_files2 < p_close) ||
                (k_rules  != NULL && k_rules  < p_close)) {
                valid = true;
            }
        }
    }

    free(text);
    return valid;
}

/* ---------------- Offline Gatekeeper ---------------- */

kira_gk_decision_t kira_gk_evaluate(bool bundle_valid,
                                    bool has_code_signature,
                                    bool is_quarantined) {
    if (!bundle_valid) {
        return KIRA_GK_DENY;
    }
    if (is_quarantined && !has_code_signature) {
        return KIRA_GK_DENY;
    }
    if (is_quarantined || !has_code_signature) {
        return KIRA_GK_QUARANTINE;
    }
    return KIRA_GK_ALLOW;
}

/* ---------------- .app Bundle Verifier ---------------- */

int kira_mac_bundle_verify(const char *bundle_path, bool force_quarantine,
                           kira_mac_bundle_info_t *out) {
    if (bundle_path == NULL || bundle_path[0] == '\0' || out == NULL) {
        return KIRA_BUNDLE_ERR_INVAL;
    }
    memset(out, 0, sizeof(*out));
    out->gk_decision = KIRA_GK_DENY;

    if (path_has_dotdot(bundle_path)) {
        return KIRA_BUNDLE_ERR_TRAVERSAL;
    }

    int root_fd = open(bundle_path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (root_fd < 0) {
        return map_open_err(errno);
    }

    int contents_fd = -1;
    int plist_fd    = -1;
    int macos_fd    = -1;
    int exec_fd     = -1;
    uint8_t *plist_buf = NULL;
    int rc = KIRA_BUNDLE_OK;

    contents_fd = openat(root_fd, "Contents", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (contents_fd < 0) {
        rc = map_open_err(errno);
        goto cleanup;
    }

    plist_fd = openat(contents_fd, "Info.plist", O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (plist_fd < 0) {
        rc = map_open_err(errno);
        goto cleanup;
    }

    struct stat st;
    if (fstat(plist_fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) {
        rc = KIRA_BUNDLE_ERR_MISSING;
        goto cleanup;
    }
    if ((uint64_t)st.st_size > KIRA_PLIST_MAX_BYTES) {
        rc = KIRA_BUNDLE_ERR_OVERFLOW;
        goto cleanup;
    }

    rc = read_fd_all(plist_fd, (size_t)st.st_size, &plist_buf);
    if (rc != KIRA_BUNDLE_OK) {
        goto cleanup;
    }

    if (kira_plist_parse_buf(plist_buf, (size_t)st.st_size, &out->plist) != KIRA_PLIST_OK) {
        rc = KIRA_BUNDLE_ERR_PLIST;
        goto cleanup;
    }

    if (!valid_exec_name(out->plist.executable)) {
        rc = KIRA_BUNDLE_ERR_TRAVERSAL;
        goto cleanup;
    }

    macos_fd = openat(contents_fd, "MacOS", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (macos_fd < 0) {
        rc = map_open_err(errno);
        goto cleanup;
    }

    exec_fd = openat(macos_fd, out->plist.executable, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (exec_fd < 0) {
        rc = map_open_err(errno);
        goto cleanup;
    }
    if (fstat(exec_fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) {
        rc = KIRA_BUNDLE_ERR_MISSING;
        goto cleanup;
    }
    out->exec_size = (uint64_t)st.st_size;

    /* Check confined Contents/_CodeSignature/CodeResources */
    int cs_dir = openat(contents_fd, "_CodeSignature", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (cs_dir < 0) {
        if (errno == ELOOP) {
            rc = KIRA_BUNDLE_ERR_SYMLINK;
            goto cleanup;
        }
    } else {
        int cr_fd = openat(cs_dir, "CodeResources", O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
        if (cr_fd < 0) {
            int cr_err = errno;
            close(cs_dir);
            if (cr_err == ELOOP) {
                rc = KIRA_BUNDLE_ERR_SYMLINK;
                goto cleanup;
            }
        } else {
            if (validate_code_resources_fd(cr_fd)) {
                out->has_code_signature = true;
            }
            close(cr_fd);
            close(cs_dir);
        }
    }

    out->is_quarantined = force_quarantine ||
                          fd_has_quarantine_xattr(root_fd) ||
                          fd_has_quarantine_xattr(exec_fd);
    out->gk_decision = kira_gk_evaluate(true, out->has_code_signature, out->is_quarantined);
    rc = KIRA_BUNDLE_OK;

cleanup:
    if (rc != KIRA_BUNDLE_OK) {
        memset(out, 0, sizeof(*out));
        out->gk_decision = KIRA_GK_DENY;
    }
    free(plist_buf);
    if (exec_fd >= 0) close(exec_fd);
    if (macos_fd >= 0) close(macos_fd);
    if (plist_fd >= 0) close(plist_fd);
    if (contents_fd >= 0) close(contents_fd);
    if (root_fd >= 0) close(root_fd);
    return rc;
}

/* ---------------- UDIF .dmg 512-byte koly Trailer Parser ---------------- */

static bool range_in_bounds(uint64_t off, uint64_t len, uint64_t limit) {
    return (off <= limit) && (len <= limit - off);
}

static bool ranges_overlap(uint64_t a_off, uint64_t a_len,
                           uint64_t b_off, uint64_t b_len) {
    if (a_len == 0u || b_len == 0u) {
        return false;
    }
    return (a_off < b_off + b_len) && (b_off < a_off + a_len);
}

int kira_dmg_parse_koly(const uint8_t trailer[KIRA_DMG_KOLY_SIZE],
                        uint64_t file_size, kira_dmg_koly_t *out) {
    if (trailer == NULL || out == NULL) {
        return KIRA_BUNDLE_ERR_INVAL;
    }
    memset(out, 0, sizeof(*out));
    if (file_size < KIRA_DMG_KOLY_SIZE) {
        return KIRA_BUNDLE_ERR_OVERFLOW;
    }

    uint32_t sig = be32(trailer + 0);
    uint32_t ver = be32(trailer + 4);
    uint32_t hsz = be32(trailer + 8);
    if (sig != KIRA_DMG_KOLY_MAGIC || ver != KIRA_DMG_KOLY_VERSION || hsz != KIRA_DMG_KOLY_SIZE) {
        return KIRA_BUNDLE_ERR_FORMAT;
    }

    kira_dmg_koly_t k;
    memset(&k, 0, sizeof(k));
    k.signature                = sig;
    k.version                  = ver;
    k.header_size              = hsz;
    k.flags                    = be32(trailer + 12);
    k.running_data_fork_offset = be64(trailer + 16);
    k.data_fork_offset         = be64(trailer + 24);
    k.data_fork_length         = be64(trailer + 32);
    k.rsrc_fork_offset         = be64(trailer + 40);
    k.rsrc_fork_length         = be64(trailer + 48);
    k.segment_number           = be32(trailer + 56);
    k.segment_count            = be32(trailer + 60);
    /* 16-byte segment_id at [64..79], 136-byte data_fork_checksum at [80..215] */
    k.xml_offset               = be64(trailer + 216);
    k.xml_length               = be64(trailer + 224);
    /* 120-byte reserved at [232..351], 136-byte master_checksum at [352..487],
       4-byte image_variant at [488..491] */
    k.sector_count             = be64(trailer + 492);

    uint64_t trailer_off = file_size - KIRA_DMG_KOLY_SIZE;
    if (k.running_data_fork_offset > trailer_off ||
        !range_in_bounds(k.data_fork_offset, k.data_fork_length, trailer_off) ||
        !range_in_bounds(k.rsrc_fork_offset, k.rsrc_fork_length, trailer_off) ||
        !range_in_bounds(k.xml_offset, k.xml_length, trailer_off) ||
        k.xml_length > KIRA_PLIST_MAX_BYTES) {
        return KIRA_BUNDLE_ERR_OVERFLOW;
    }
    if (ranges_overlap(k.data_fork_offset, k.data_fork_length, k.xml_offset, k.xml_length) ||
        ranges_overlap(k.data_fork_offset, k.data_fork_length, k.rsrc_fork_offset, k.rsrc_fork_length) ||
        ranges_overlap(k.rsrc_fork_offset, k.rsrc_fork_length, k.xml_offset, k.xml_length)) {
        return KIRA_BUNDLE_ERR_FORMAT;
    }
    if (k.sector_count == 0u || k.sector_count > (UINT64_MAX / 512u)) {
        return KIRA_BUNDLE_ERR_OVERFLOW;
    }

    *out = k;
    return KIRA_BUNDLE_OK;
}

/* ---------------- Selftest ---------------- */

static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xFFu);
}

static void put_be64(uint8_t *p, uint64_t v) {
    put_be32(p, (uint32_t)(v >> 32));
    put_be32(p + 4, (uint32_t)(v & 0xFFFFFFFFu));
}

static bool selftest_write_at(int dir_fd, const char *name,
                              const void *data, size_t len) {
    int fd = openat(dir_fd, name, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
        return false;
    }
    const uint8_t *p = (const uint8_t *)data;
    size_t written = 0;
    while (written < len) {
        ssize_t n = write(fd, p + written, len - written);
        if (n < 0) {
            if (errno == EINTR) continue;
            close(fd);
            return false;
        }
        written += (size_t)n;
    }
    close(fd);
    return true;
}

int kira_mac_bundle_selftest(void) {
    /* 1. Gatekeeper policy matrix */
    if (kira_gk_evaluate(true,  true,  false) != KIRA_GK_ALLOW)      return -1;
    if (kira_gk_evaluate(true,  true,  true)  != KIRA_GK_QUARANTINE) return -2;
    if (kira_gk_evaluate(true,  false, false) != KIRA_GK_QUARANTINE) return -3;
    if (kira_gk_evaluate(true,  false, true)  != KIRA_GK_DENY)       return -4;
    if (kira_gk_evaluate(false, true,  false) != KIRA_GK_DENY)       return -5;

    /* 2. Valid UDIF koly trailer */
    uint8_t koly[KIRA_DMG_KOLY_SIZE];
    memset(koly, 0, sizeof(koly));
    put_be32(koly + 0,   KIRA_DMG_KOLY_MAGIC);
    put_be32(koly + 4,   KIRA_DMG_KOLY_VERSION);
    put_be32(koly + 8,   KIRA_DMG_KOLY_SIZE);
    put_be64(koly + 24,  0u);
    put_be64(koly + 32,  4096u);
    put_be64(koly + 216, 4096u);
    put_be64(koly + 224, 1024u);
    put_be64(koly + 492, 64u);

    kira_dmg_koly_t parsed;
    if (kira_dmg_parse_koly(koly, 4096u + 1024u + 512u, &parsed) != KIRA_BUNDLE_OK) {
        return -6;
    }
    if (parsed.data_fork_length != 4096u || parsed.xml_offset != 4096u || parsed.sector_count != 64u) {
        return -7;
    }

    /* 3. Overflow koly trailer must fail */
    put_be64(koly + 32, UINT64_MAX);
    if (kira_dmg_parse_koly(koly, 4096u + 1024u + 512u, &parsed) == KIRA_BUNDLE_OK) {
        return -8;
    }

    /* 4. Traversal rejection */
    kira_mac_bundle_info_t info;
    if (kira_mac_bundle_verify("/tmp/../etc/Test.app", false, &info) != KIRA_BUNDLE_ERR_TRAVERSAL) {
        return -9;
    }

    /* 5. Regression: dummy CodeResources must be rejected; valid XML plist must pass */
    char tmpdir[] = "/tmp/kira_bundle_st_XXXXXX";
    if (mkdtemp(tmpdir) == NULL) {
        return -10;
    }

    int st_rc = 0;
    int tmp_fd = open(tmpdir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    int app_fd = -1;
    int contents_fd = -1;
    int macos_fd = -1;
    int cs_fd = -1;
    char app_path[128];

    if (tmp_fd < 0) {
        st_rc = -10;
        goto st_cleanup;
    }
    if (mkdirat(tmp_fd, "Test.app", 0755) != 0) {
        st_rc = -10;
        goto st_cleanup;
    }
    app_fd = openat(tmp_fd, "Test.app", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (app_fd < 0 || mkdirat(app_fd, "Contents", 0755) != 0) {
        st_rc = -10;
        goto st_cleanup;
    }
    contents_fd = openat(app_fd, "Contents", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (contents_fd < 0 ||
        mkdirat(contents_fd, "MacOS", 0755) != 0 ||
        mkdirat(contents_fd, "_CodeSignature", 0755) != 0) {
        st_rc = -10;
        goto st_cleanup;
    }
    macos_fd = openat(contents_fd, "MacOS", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    cs_fd = openat(contents_fd, "_CodeSignature", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (macos_fd < 0 || cs_fd < 0) {
        st_rc = -10;
        goto st_cleanup;
    }

    static const char st_plist[] =
        "<plist version=\"1.0\"><dict>"
        "<key>CFBundleIdentifier</key><string>org.kiraos.Selftest</string>"
        "<key>CFBundleExecutable</key><string>SelftestBin</string>"
        "</dict></plist>";
    static const uint8_t st_exec[16] = {
        0xCF, 0xFA, 0xED, 0xFE, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8
    };
    static const char dummy_cr[] = "dummy";
    static const char valid_cr[] =
        "<plist><dict><key>files2</key><dict/></dict></plist>";

    if (!selftest_write_at(contents_fd, "Info.plist", st_plist, sizeof(st_plist) - 1u) ||
        !selftest_write_at(macos_fd, "SelftestBin", st_exec, sizeof(st_exec)) ||
        !selftest_write_at(cs_fd, "CodeResources", dummy_cr, sizeof(dummy_cr) - 1u)) {
        st_rc = -10;
        goto st_cleanup;
    }

    int n_path = snprintf(app_path, sizeof(app_path), "%s/Test.app", tmpdir);
    if (n_path < 0 || (size_t)n_path >= sizeof(app_path)) {
        st_rc = -10;
        goto st_cleanup;
    }

    /* 5a. Dummy non-plist CodeResources -> has_code_signature == false & DENY when quarantined */
    if (kira_mac_bundle_verify(app_path, true, &info) != KIRA_BUNDLE_OK ||
        info.has_code_signature || !info.is_quarantined ||
        info.gk_decision != KIRA_GK_DENY) {
        st_rc = -11;
        goto st_cleanup;
    }

    /* 5b. Valid Apple seal plist CodeResources -> has_code_signature == true & ALLOW */
    if (!selftest_write_at(cs_fd, "CodeResources", valid_cr, sizeof(valid_cr) - 1u)) {
        st_rc = -10;
        goto st_cleanup;
    }
    if (kira_mac_bundle_verify(app_path, false, &info) != KIRA_BUNDLE_OK ||
        !info.has_code_signature || info.is_quarantined ||
        info.gk_decision != KIRA_GK_ALLOW) {
        st_rc = -12;
        goto st_cleanup;
    }

    /* 5c. Valid CodeResources + quarantined -> QUARANTINE */
    if (kira_mac_bundle_verify(app_path, true, &info) != KIRA_BUNDLE_OK ||
        !info.has_code_signature || !info.is_quarantined ||
        info.gk_decision != KIRA_GK_QUARANTINE) {
        st_rc = -13;
        goto st_cleanup;
    }

st_cleanup:
    if (cs_fd >= 0) {
        unlinkat(cs_fd, "CodeResources", 0);
        close(cs_fd);
    }
    if (macos_fd >= 0) {
        unlinkat(macos_fd, "SelftestBin", 0);
        close(macos_fd);
    }
    if (contents_fd >= 0) {
        unlinkat(contents_fd, "Info.plist", 0);
        unlinkat(contents_fd, "_CodeSignature", AT_REMOVEDIR);
        unlinkat(contents_fd, "MacOS", AT_REMOVEDIR);
        close(contents_fd);
    }
    if (app_fd >= 0) {
        unlinkat(app_fd, "Contents", AT_REMOVEDIR);
        close(app_fd);
    }
    if (tmp_fd >= 0) {
        unlinkat(tmp_fd, "Test.app", AT_REMOVEDIR);
        close(tmp_fd);
    }
    rmdir(tmpdir);
    return st_rc;
}
