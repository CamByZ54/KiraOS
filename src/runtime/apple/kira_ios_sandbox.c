#include "kira_ios_sandbox.h"

#include <string.h>

static void sync_net_namespace(kira_ios_sandbox_policy_t *p) {
    if (p->landlock_net_allow == 0ULL) {
        p->userns_isolation |= KIRA_IOS_USERNS_UNSHARE_NET;
    } else {
        p->userns_isolation &= ~KIRA_IOS_USERNS_UNSHARE_NET;
    }
}

int kira_ios_sandbox_init_default(kira_ios_sandbox_policy_t *policy) {
    if (!policy) {
        return KIRA_IOS_SB_ERR_ARGS;
    }
    memset(policy, 0, sizeof(*policy));

    policy->landlock_abi_version = KIRA_IOS_LANDLOCK_ABI_V6;
    policy->sandbox_enforced     = true;
    policy->landlock_fs_allow    = KIRA_IOS_LL_FS_EXECUTE | KIRA_IOS_LL_FS_READ_FILE;
    policy->landlock_fs_deny     = 0ULL;
    policy->landlock_net_allow   = 0ULL;
    policy->landlock_net_deny    = 0ULL;
    policy->landlock_ipc_scope   = KIRA_IOS_LL_SCOPE_ABSTRACT_UNIX | KIRA_IOS_LL_SCOPE_SIGNAL;
    policy->userns_isolation     = KIRA_IOS_USERNS_BASE_ISOLATION | KIRA_IOS_USERNS_UNSHARE_NET;
    policy->portal_cap_allow     = KIRA_IOS_PORTAL_NONE;
    policy->portal_cap_deny      = 0U;
    policy->entitlement_flags    = KIRA_IOS_ENT_APP_SANDBOX;
    policy->keychain_group_count = 0U;
    return KIRA_IOS_SB_OK;
}

int kira_ios_sandbox_apply_entitlement(kira_ios_sandbox_policy_t *policy,
                                       const char *key,
                                       bool granted) {
    if (!policy || !key || key[0] == '\0') {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    if (strcmp(key, "com.apple.security.app-sandbox") == 0) {
        policy->sandbox_enforced = true;
        policy->landlock_abi_version = KIRA_IOS_LANDLOCK_ABI_V6;
        policy->landlock_ipc_scope |= (KIRA_IOS_LL_SCOPE_ABSTRACT_UNIX | KIRA_IOS_LL_SCOPE_SIGNAL);
        policy->userns_isolation |= KIRA_IOS_USERNS_BASE_ISOLATION;
        policy->entitlement_flags |= KIRA_IOS_ENT_APP_SANDBOX;
        if (!granted) {
            /* Fail-closed: Darwin/iOS bridge cannot disable App Sandbox */
            return KIRA_IOS_SB_ERR_SANDBOX_REQUIRED;
        }
        return KIRA_IOS_SB_OK;
    }

    if (strcmp(key, "com.apple.security.network.client") == 0) {
        if (granted) {
            if ((policy->landlock_net_deny & KIRA_IOS_LL_NET_CONNECT_TCP) == 0ULL &&
                (policy->portal_cap_deny & KIRA_IOS_PORTAL_NET_CLIENT) == 0U) {
                policy->landlock_net_allow |= KIRA_IOS_LL_NET_CONNECT_TCP;
                policy->portal_cap_allow   |= KIRA_IOS_PORTAL_NET_CLIENT;
                policy->entitlement_flags  |= KIRA_IOS_ENT_NET_CLIENT;
            }
        } else {
            policy->landlock_net_deny  |= KIRA_IOS_LL_NET_CONNECT_TCP;
            policy->landlock_net_allow &= ~KIRA_IOS_LL_NET_CONNECT_TCP;
            policy->portal_cap_deny    |= KIRA_IOS_PORTAL_NET_CLIENT;
            policy->portal_cap_allow   &= ~KIRA_IOS_PORTAL_NET_CLIENT;
            policy->entitlement_flags  &= ~KIRA_IOS_ENT_NET_CLIENT;
        }
        sync_net_namespace(policy);
        return KIRA_IOS_SB_OK;
    }

    if (strcmp(key, "com.apple.security.network.server") == 0) {
        if (granted) {
            if ((policy->landlock_net_deny & KIRA_IOS_LL_NET_BIND_TCP) == 0ULL &&
                (policy->portal_cap_deny & KIRA_IOS_PORTAL_NET_SERVER) == 0U) {
                policy->landlock_net_allow |= KIRA_IOS_LL_NET_BIND_TCP;
                policy->portal_cap_allow   |= KIRA_IOS_PORTAL_NET_SERVER;
                policy->entitlement_flags  |= KIRA_IOS_ENT_NET_SERVER;
            }
        } else {
            policy->landlock_net_deny  |= KIRA_IOS_LL_NET_BIND_TCP;
            policy->landlock_net_allow &= ~KIRA_IOS_LL_NET_BIND_TCP;
            policy->portal_cap_deny    |= KIRA_IOS_PORTAL_NET_SERVER;
            policy->portal_cap_allow   &= ~KIRA_IOS_PORTAL_NET_SERVER;
            policy->entitlement_flags  &= ~KIRA_IOS_ENT_NET_SERVER;
        }
        sync_net_namespace(policy);
        return KIRA_IOS_SB_OK;
    }

    if (strcmp(key, "com.apple.security.device.camera") == 0) {
        if (granted) {
            if ((policy->portal_cap_deny & KIRA_IOS_PORTAL_CAMERA_FD) == 0U) {
                policy->portal_cap_allow  |= KIRA_IOS_PORTAL_CAMERA_FD;
                policy->entitlement_flags |= KIRA_IOS_ENT_DEVICE_CAMERA;
            }
        } else {
            policy->portal_cap_deny   |= KIRA_IOS_PORTAL_CAMERA_FD;
            policy->portal_cap_allow  &= ~KIRA_IOS_PORTAL_CAMERA_FD;
            policy->entitlement_flags &= ~KIRA_IOS_ENT_DEVICE_CAMERA;
        }
        return KIRA_IOS_SB_OK;
    }

    if (strcmp(key, "com.apple.security.device.microphone") == 0) {
        if (granted) {
            if ((policy->portal_cap_deny & KIRA_IOS_PORTAL_MIC_FD) == 0U) {
                policy->portal_cap_allow  |= KIRA_IOS_PORTAL_MIC_FD;
                policy->entitlement_flags |= KIRA_IOS_ENT_DEVICE_MICROPHONE;
            }
        } else {
            policy->portal_cap_deny   |= KIRA_IOS_PORTAL_MIC_FD;
            policy->portal_cap_allow  &= ~KIRA_IOS_PORTAL_MIC_FD;
            policy->entitlement_flags &= ~KIRA_IOS_ENT_DEVICE_MICROPHONE;
        }
        return KIRA_IOS_SB_OK;
    }

    if (strcmp(key, "com.apple.security.files.user-selected.read-only") == 0) {
        uint64_t ro_bits = KIRA_IOS_LL_FS_READ_FILE | KIRA_IOS_LL_FS_READ_DIR;
        if (granted) {
            if ((policy->portal_cap_deny & KIRA_IOS_PORTAL_FILES_RO_FD) == 0U) {
                policy->landlock_fs_allow |= (ro_bits & ~policy->landlock_fs_deny);
                policy->portal_cap_allow  |= KIRA_IOS_PORTAL_FILES_RO_FD;
                policy->entitlement_flags |= KIRA_IOS_ENT_FILES_USER_RO;
            }
        } else {
            policy->portal_cap_deny   |= KIRA_IOS_PORTAL_FILES_RO_FD;
            policy->portal_cap_allow  &= ~KIRA_IOS_PORTAL_FILES_RO_FD;
            policy->landlock_fs_deny  |= KIRA_IOS_LL_FS_READ_DIR;
            policy->landlock_fs_allow &= ~KIRA_IOS_LL_FS_READ_DIR;
            policy->entitlement_flags &= ~KIRA_IOS_ENT_FILES_USER_RO;
        }
        return KIRA_IOS_SB_OK;
    }

    if (strcmp(key, "keychain-access-groups") == 0) {
        if (granted) {
            if ((policy->portal_cap_deny & KIRA_IOS_PORTAL_KEYCHAIN_FD) == 0U) {
                policy->portal_cap_allow  |= KIRA_IOS_PORTAL_KEYCHAIN_FD;
                policy->entitlement_flags |= KIRA_IOS_ENT_KEYCHAIN_GROUPS;
                policy->keychain_group_count++;
            }
        } else {
            policy->portal_cap_deny   |= KIRA_IOS_PORTAL_KEYCHAIN_FD;
            policy->portal_cap_allow  &= ~KIRA_IOS_PORTAL_KEYCHAIN_FD;
            policy->entitlement_flags &= ~KIRA_IOS_ENT_KEYCHAIN_GROUPS;
            policy->keychain_group_count = 0U;
        }
        return KIRA_IOS_SB_OK;
    }

    return KIRA_IOS_SB_ERR_UNKNOWN_KEY;
}

int kira_ios_sandbox_apply_entitlements(kira_ios_sandbox_policy_t *policy,
                                        const kira_ios_entitlement_kv_t *entries,
                                        size_t count) {
    size_t i;
    if (!policy || (!entries && count > 0U)) {
        return KIRA_IOS_SB_ERR_ARGS;
    }
    for (i = 0; i < count; i++) {
        int rc = kira_ios_sandbox_apply_entitlement(policy, entries[i].key, entries[i].granted);
        if (rc != KIRA_IOS_SB_OK) {
            return rc;
        }
    }
    return KIRA_IOS_SB_OK;
}

int kira_ios_sandbox_intersect(const kira_ios_sandbox_policy_t *a,
                               const kira_ios_sandbox_policy_t *b,
                               kira_ios_sandbox_policy_t *out) {
    kira_ios_sandbox_policy_t res;

    if (!a || !b || !out) {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    memset(&res, 0, sizeof(res));

    /* Highest required Landlock ABI and strictest sandbox enforcement */
    res.landlock_abi_version = (a->landlock_abi_version >= b->landlock_abi_version)
                                   ? a->landlock_abi_version
                                   : b->landlock_abi_version;
    if (res.landlock_abi_version < KIRA_IOS_LANDLOCK_ABI_V6) {
        res.landlock_abi_version = KIRA_IOS_LANDLOCK_ABI_V6;
    }
    res.sandbox_enforced = a->sandbox_enforced || b->sandbox_enforced;

    /* Deny masks union: any explicit deny in either policy dominates */
    res.landlock_fs_deny  = a->landlock_fs_deny  | b->landlock_fs_deny;
    res.landlock_net_deny = a->landlock_net_deny | b->landlock_net_deny;
    res.portal_cap_deny   = a->portal_cap_deny   | b->portal_cap_deny;

    /* Allow masks intersect and strictly subtract unioned deny masks */
    res.landlock_fs_allow  = (a->landlock_fs_allow  & b->landlock_fs_allow)  & ~res.landlock_fs_deny;
    res.landlock_net_allow = (a->landlock_net_allow & b->landlock_net_allow) & ~res.landlock_net_deny;
    res.portal_cap_allow   = (a->portal_cap_allow   & b->portal_cap_allow)   & ~res.portal_cap_deny;

    /* Restriction & isolation masks union (more restrictive always wins) */
    res.landlock_ipc_scope = a->landlock_ipc_scope | b->landlock_ipc_scope;
    res.userns_isolation   = a->userns_isolation   | b->userns_isolation;
    if (res.landlock_net_allow == 0ULL) {
        res.userns_isolation |= KIRA_IOS_USERNS_UNSHARE_NET;
    }

    /* Reconcile effective entitlement flags with post-deny capability masks */
    res.entitlement_flags = a->entitlement_flags & b->entitlement_flags;
    if (res.sandbox_enforced) {
        res.entitlement_flags |= KIRA_IOS_ENT_APP_SANDBOX;
    }
    if ((res.portal_cap_allow & KIRA_IOS_PORTAL_NET_CLIENT) == 0U ||
        (res.landlock_net_allow & KIRA_IOS_LL_NET_CONNECT_TCP) == 0ULL) {
        res.entitlement_flags &= ~KIRA_IOS_ENT_NET_CLIENT;
    }
    if ((res.portal_cap_allow & KIRA_IOS_PORTAL_NET_SERVER) == 0U ||
        (res.landlock_net_allow & KIRA_IOS_LL_NET_BIND_TCP) == 0ULL) {
        res.entitlement_flags &= ~KIRA_IOS_ENT_NET_SERVER;
    }
    if ((res.portal_cap_allow & KIRA_IOS_PORTAL_CAMERA_FD) == 0U) {
        res.entitlement_flags &= ~KIRA_IOS_ENT_DEVICE_CAMERA;
    }
    if ((res.portal_cap_allow & KIRA_IOS_PORTAL_MIC_FD) == 0U) {
        res.entitlement_flags &= ~KIRA_IOS_ENT_DEVICE_MICROPHONE;
    }
    if ((res.portal_cap_allow & KIRA_IOS_PORTAL_FILES_RO_FD) == 0U) {
        res.entitlement_flags &= ~KIRA_IOS_ENT_FILES_USER_RO;
    }
    if ((res.portal_cap_allow & KIRA_IOS_PORTAL_KEYCHAIN_FD) == 0U) {
        res.entitlement_flags &= ~KIRA_IOS_ENT_KEYCHAIN_GROUPS;
        res.keychain_group_count = 0U;
    } else {
        res.keychain_group_count = (a->keychain_group_count < b->keychain_group_count)
                                       ? a->keychain_group_count
                                       : b->keychain_group_count;
    }

    *out = res;
    return KIRA_IOS_SB_OK;
}

int kira_ios_sandbox_selftest(void) {
    kira_ios_sandbox_policy_t app_req;
    kira_ios_sandbox_policy_t host_cap;
    kira_ios_sandbox_policy_t eff;

    if (kira_ios_sandbox_init_default(&app_req) != KIRA_IOS_SB_OK ||
        kira_ios_sandbox_init_default(&host_cap) != KIRA_IOS_SB_OK) {
        return -1;
    }

    /* App requests network client, camera, mic, files RO, keychain */
    if (kira_ios_sandbox_apply_entitlement(&app_req, "com.apple.security.app-sandbox", true) != KIRA_IOS_SB_OK ||
        kira_ios_sandbox_apply_entitlement(&app_req, "com.apple.security.network.client", true) != KIRA_IOS_SB_OK ||
        kira_ios_sandbox_apply_entitlement(&app_req, "com.apple.security.device.camera", true) != KIRA_IOS_SB_OK ||
        kira_ios_sandbox_apply_entitlement(&app_req, "com.apple.security.device.microphone", true) != KIRA_IOS_SB_OK ||
        kira_ios_sandbox_apply_entitlement(&app_req, "com.apple.security.files.user-selected.read-only", true) != KIRA_IOS_SB_OK ||
        kira_ios_sandbox_apply_entitlement(&app_req, "keychain-access-groups", true) != KIRA_IOS_SB_OK) {
        return -2;
    }

    /* Host policy allows network client & files RO, explicitly denies camera */
    if (kira_ios_sandbox_apply_entitlement(&host_cap, "com.apple.security.network.client", true) != KIRA_IOS_SB_OK ||
        kira_ios_sandbox_apply_entitlement(&host_cap, "com.apple.security.files.user-selected.read-only", true) != KIRA_IOS_SB_OK ||
        kira_ios_sandbox_apply_entitlement(&host_cap, "com.apple.security.device.camera", false) != KIRA_IOS_SB_OK) {
        return -3;
    }

    if (kira_ios_sandbox_intersect(&app_req, &host_cap, &eff) != KIRA_IOS_SB_OK) {
        return -4;
    }

    /* Network client & files RO survive; camera (explicit deny), mic & keychain (implicit deny) stripped */
    if ((eff.landlock_net_allow & KIRA_IOS_LL_NET_CONNECT_TCP) == 0ULL ||
        (eff.portal_cap_allow & KIRA_IOS_PORTAL_FILES_RO_FD) == 0U) {
        return -5;
    }
    if ((eff.portal_cap_allow & (KIRA_IOS_PORTAL_CAMERA_FD | KIRA_IOS_PORTAL_MIC_FD | KIRA_IOS_PORTAL_KEYCHAIN_FD)) != 0U) {
        return -6;
    }
    if ((eff.portal_cap_deny & KIRA_IOS_PORTAL_CAMERA_FD) == 0U) {
        return -7;
    }

    /* Disabling app-sandbox and unknown keys must fail closed */
    if (kira_ios_sandbox_apply_entitlement(&eff, "com.apple.security.app-sandbox", false) != KIRA_IOS_SB_ERR_SANDBOX_REQUIRED) {
        return -8;
    }
    if (kira_ios_sandbox_apply_entitlement(&eff, "com.apple.private.unlisted", true) != KIRA_IOS_SB_ERR_UNKNOWN_KEY) {
        return -9;
    }

    return 0;
}

/* ============================================================================
 * KiraOS Wave 47 Team 3 (T3-A4) — iOS App Container & Entitlement Hardening
 * ============================================================================ */

static int w47_has_ctrl_or_traversal(const char *path, size_t *out_len) {
    size_t i = 0u;
    size_t seg_start = 0u;

    for (;; i++) {
        unsigned char c = (unsigned char)path[i];
        if (i >= 4096u) {
            return -1;
        }
        if (c == '\0' || c == '/') {
            size_t seg_len = i - seg_start;
            if (seg_len == 2u && path[seg_start] == '.' && path[seg_start + 1u] == '.') {
                return -1;
            }
            if (c == '\0') {
                break;
            }
            seg_start = i + 1u;
        } else if (c < 0x20u || c == 0x7fu || c == '\\') {
            return -1;
        }
    }

    if (out_len) {
        *out_len = i;
    }
    return 0;
}

int kira_w47_ios_validate_container_path(const char *container_root,
                                         const char *rel_subpath) {
    size_t root_len = 0u;
    size_t rel_len = 0u;
    size_t prefix_len = 0u;

    if (!container_root || container_root[0] == '\0' ||
        !rel_subpath || rel_subpath[0] == '\0') {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    /* Reject absolute paths for relative container subpath */
    if (rel_subpath[0] == '/') {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    /* Reject control characters, backslashes, and '..' traversal in both inputs */
    if (w47_has_ctrl_or_traversal(container_root, &root_len) != 0 ||
        w47_has_ctrl_or_traversal(rel_subpath, &rel_len) != 0) {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    if (root_len == 0u || rel_len == 0u || (root_len + rel_len + 2u) > 4096u) {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    /* Enforce strict confinement to Documents/, Library/, or tmp/ */
    if (strncmp(rel_subpath, "Documents/", 10u) == 0) {
        prefix_len = 10u;
    } else if (strncmp(rel_subpath, "Library/", 8u) == 0) {
        prefix_len = 8u;
    } else if (strncmp(rel_subpath, "tmp/", 4u) == 0) {
        prefix_len = 4u;
    } else {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    /* Must target an entry strictly inside the allowed container directory */
    if (rel_len <= prefix_len || rel_subpath[prefix_len] == '/') {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    return KIRA_IOS_SB_OK;
}

int kira_w47_ios_check_entitlement(const kira_w47_ios_container_policy_t *pol,
                                   uint32_t requested_ent) {
    uint32_t effective_granted;

    if (!pol || requested_ent == 0u) {
        return KIRA_IOS_SB_ERR_ARGS;
    }

    /* Enforce mandatory App Sandbox baseline */
    if ((pol->granted_ents & KIRA_W47_IOS_ENT_SANDBOX) == 0u) {
        return KIRA_IOS_SB_ERR_SANDBOX_REQUIRED;
    }

    /* Unconditionally deny privileged entitlement for unprivileged apps */
    if ((requested_ent & KIRA_W47_IOS_ENT_PRIVILEGED) != 0u) {
        return -4;
    }

    /* Strip privileged bit from policy and require full subset match */
    effective_granted = pol->granted_ents & ~KIRA_W47_IOS_ENT_PRIVILEGED;
    if ((effective_granted & requested_ent) != requested_ent) {
        return -5;
    }

    return KIRA_IOS_SB_OK;
}

int kira_w47_ios_container_selftest(void) {
    const char *root = "/var/kira/ios/containers/app-selftest";
    kira_w47_ios_container_policy_t pol;
    kira_w47_ios_container_policy_t no_sb;
    kira_w47_ios_container_policy_t priv_pol;

    /* Valid container-confined paths */
    if (kira_w47_ios_validate_container_path(root, "Documents/save.dat") != KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(root, "Library/Caches/meta") != KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(root, "tmp/work") != KIRA_IOS_SB_OK) {
        return -1;
    }

    /* Rejected traversal, absolute, out-of-scope, NULL, empty, and control paths */
    if (kira_w47_ios_validate_container_path(root, "../etc/passwd") == KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(root, "/etc/shadow") == KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(root, "Documents/../../escape") == KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(root, "System/Library/Core") == KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(root, "Documents/\x07" "bell") == KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(root, "") == KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(root, NULL) == KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path(NULL, "tmp/work") == KIRA_IOS_SB_OK ||
        kira_w47_ios_validate_container_path("", "tmp/work") == KIRA_IOS_SB_OK) {
        return -2;
    }

    /* Standard sandboxed app policy */
    memset(&pol, 0, sizeof(pol));
    pol.granted_ents    = KIRA_W47_IOS_ENT_SANDBOX |
                          KIRA_W47_IOS_ENT_NET_CLIENT |
                          KIRA_W47_IOS_ENT_METAL_GPU;
    pol.max_open_fds    = 256u;
    pol.quota_bytes     = 256ULL * 1024ULL * 1024ULL;
    pol.strict_nofollow = 1u;

    if (kira_w47_ios_check_entitlement(&pol, KIRA_W47_IOS_ENT_SANDBOX) != KIRA_IOS_SB_OK ||
        kira_w47_ios_check_entitlement(&pol, KIRA_W47_IOS_ENT_NET_CLIENT) != KIRA_IOS_SB_OK ||
        kira_w47_ios_check_entitlement(&pol, KIRA_W47_IOS_ENT_METAL_GPU) != KIRA_IOS_SB_OK ||
        kira_w47_ios_check_entitlement(&pol, KIRA_W47_IOS_ENT_NET_CLIENT | KIRA_W47_IOS_ENT_METAL_GPU) != KIRA_IOS_SB_OK) {
        return -3;
    }

    /* Ungranted and privileged entitlements must fail closed */
    if (kira_w47_ios_check_entitlement(&pol, KIRA_W47_IOS_ENT_KEYCHAIN) == KIRA_IOS_SB_OK ||
        kira_w47_ios_check_entitlement(&pol, KIRA_W47_IOS_ENT_PRIVILEGED) == KIRA_IOS_SB_OK ||
        kira_w47_ios_check_entitlement(&pol, 0u) == KIRA_IOS_SB_OK ||
        kira_w47_ios_check_entitlement(NULL, KIRA_W47_IOS_ENT_SANDBOX) == KIRA_IOS_SB_OK) {
        return -4;
    }

    /* Missing mandatory SANDBOX baseline must fail closed even for granted bits */
    memset(&no_sb, 0, sizeof(no_sb));
    no_sb.granted_ents = KIRA_W47_IOS_ENT_NET_CLIENT | KIRA_W47_IOS_ENT_KEYCHAIN;
    if (kira_w47_ios_check_entitlement(&no_sb, KIRA_W47_IOS_ENT_NET_CLIENT) != KIRA_IOS_SB_ERR_SANDBOX_REQUIRED) {
        return -5;
    }

    /* Privileged entitlement must remain denied even if set in granted_ents */
    memset(&priv_pol, 0, sizeof(priv_pol));
    priv_pol.granted_ents = KIRA_W47_IOS_ENT_SANDBOX | KIRA_W47_IOS_ENT_PRIVILEGED;
    if (kira_w47_ios_check_entitlement(&priv_pol, KIRA_W47_IOS_ENT_PRIVILEGED) == KIRA_IOS_SB_OK) {
        return -6;
    }

    return KIRA_IOS_SB_OK;
}
