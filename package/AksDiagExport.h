// SPDX-License-Identifier: BSD-2-Clause-Patent
// kern.unixnu_aks_diag (BootDiagExport.c / KeyStoreProbe.cpp): read-only telemetry for AppleKeyStoreState
// service state, per-user NotFound policy, selector 0..255 counters (total and per-user handles < -3),
// overflow selectors >= 256, and the last 32 non-wrap/unwrap calls.
// Host-tested by scripts/check-aks-diag-export-host.py.
#ifndef SHENG_AKS_DIAG_EXPORT_H
#define SHENG_AKS_DIAG_EXPORT_H
#include <stddef.h>
#include <stdint.h>

enum {
    SHENG_AKS_DIAG_SELECTORS = 256,
    SHENG_AKS_DIAG_RING = 32,
    SHENG_AKS_DIAG_TEXT = 16384,
};

struct sheng_aks_ring_entry {
    uint32_t seq;
    int32_t pid;
    uint32_t selector;
    uint32_t in_count;
    int32_t in0_i32;
    int32_t rc;
};

struct sheng_aks_diag {
    uint32_t enabled;
    uint32_t stage;
    uint32_t lock_state;
    uint32_t per_user_not_found;
    uint32_t keybag_initialized;
    uint32_t keybag_corrupted;
    uint32_t keybag_has_passcode;
    uint32_t keybag_locked;
    uint32_t keybag_failed;
    uint32_t keybag_blocked_sec;
    uint32_t keybag_can_bio_unlock;
    uint32_t keybag_soft_locked;
    uint32_t bio_unlock_valid;
    uint32_t bio_unlock_remaining;
    uint32_t keybag_has_users;
    uint32_t keybag_keeps_v1;
    uint32_t keybag_generation;
    uint32_t keybag_entries;
    uint32_t keybag_pending_entries;
    uint32_t identity_source;
    uint32_t identity_mode;
    uint32_t identity_error;
    uint32_t opens;
    uint32_t refused_opens;
    uint32_t calls;
    uint32_t user_calls;
    uint32_t overflow_calls;
    uint32_t last_overflow_sel;
    uint32_t count[SHENG_AKS_DIAG_SELECTORS];
    int32_t last_rc[SHENG_AKS_DIAG_SELECTORS];
    uint32_t user_count[SHENG_AKS_DIAG_SELECTORS];
    int32_t last_user_rc[SHENG_AKS_DIAG_SELECTORS];
    uint32_t ring_seq;
    struct sheng_aks_ring_entry ring[SHENG_AKS_DIAG_RING];
    /* Last passcode attempts (selectors 9, 15, 42): 8 records of 16 words, see native_aks_attempt_diag. */
    uint32_t attempts[8][16];
};

static inline void sheng_aks_diag_puts(char *out, size_t limit, size_t *at, const char *s)
{
    while (*s && *at < limit) {
        out[(*at)++] = *s++;
    }
}

static inline void sheng_aks_diag_putu(char *out, size_t limit, size_t *at, uint32_t value)
{
    char digits[16];
    unsigned count = 0;
    do {
        digits[count++] = (char)('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u);
    while (count > 0 && *at < limit) {
        out[(*at)++] = digits[--count];
    }
}

static inline void sheng_aks_diag_puti(char *out, size_t limit, size_t *at, int32_t value)
{
    uint32_t mag = (uint32_t)value;
    if (value < 0) {
        if (*at < limit) {
            out[(*at)++] = '-';
        }
        mag = 0u - mag;
    }
    sheng_aks_diag_putu(out, limit, at, mag);
}

static inline void sheng_aks_diag_putx(char *out, size_t limit, size_t *at, uint32_t value)
{
    static const char hex[] = "0123456789abcdef";
    char digits[16];
    unsigned count = 0;
    sheng_aks_diag_puts(out, limit, at, "0x");
    do {
        digits[count++] = hex[value & 0xfu];
        value >>= 4;
    } while (value != 0u);
    while (count > 0 && *at < limit) {
        out[(*at)++] = digits[--count];
    }
}

static inline size_t sheng_aks_diag_text(
    const struct sheng_aks_diag *diag,
    char *out,
    size_t capacity)
{
#ifdef __cplusplus
    static const struct sheng_aks_diag none{};
#else
    static const struct sheng_aks_diag none;
#endif
    const struct sheng_aks_diag *d = diag ? diag : &none;
    if (!out || capacity == 0) {
        return 0;
    }
    if (capacity == 1) {
        out[0] = '\0';
        return 0;
    }
    const size_t limit = capacity - 2;
    size_t at = 0;

    sheng_aks_diag_puts(out, limit, &at, "enabled=");
    sheng_aks_diag_putu(out, limit, &at, d->enabled);
    sheng_aks_diag_puts(out, limit, &at, " stage=");
    sheng_aks_diag_putu(out, limit, &at, d->stage);
    sheng_aks_diag_puts(out, limit, &at, " lock_state=");
    sheng_aks_diag_putu(out, limit, &at, d->lock_state);
    sheng_aks_diag_puts(out, limit, &at, " per_user_not_found=");
    sheng_aks_diag_putu(out, limit, &at, d->per_user_not_found);
    sheng_aks_diag_puts(out, limit, &at, " keybag_init=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_initialized);
    sheng_aks_diag_puts(out, limit, &at, " keybag_corrupt=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_corrupted);
    sheng_aks_diag_puts(out, limit, &at, " keybag_has_passcode=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_has_passcode);
    sheng_aks_diag_puts(out, limit, &at, " keybag_locked=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_locked);
    sheng_aks_diag_puts(out, limit, &at, " keybag_failed=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_failed);
    sheng_aks_diag_puts(out, limit, &at, " keybag_blocked=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_blocked_sec);
    sheng_aks_diag_puts(out, limit, &at, " keybag_can_bio=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_can_bio_unlock);
    sheng_aks_diag_puts(out, limit, &at, " soft_locked=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_soft_locked);
    sheng_aks_diag_puts(out, limit, &at, " bio_unlock=");
    sheng_aks_diag_putu(out, limit, &at, d->bio_unlock_valid);
    sheng_aks_diag_puts(out, limit, &at, " bio_remaining=");
    sheng_aks_diag_putu(out, limit, &at, d->bio_unlock_remaining);
    sheng_aks_diag_puts(out, limit, &at, " keybag_users=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_has_users);
    sheng_aks_diag_puts(out, limit, &at, " keybag_v1=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_keeps_v1);
    sheng_aks_diag_puts(out, limit, &at, " keybag_gen=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_generation);
    sheng_aks_diag_puts(out, limit, &at, " keybag_entries=");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_entries);
    sheng_aks_diag_puts(out, limit, &at, "/");
    sheng_aks_diag_putu(out, limit, &at, d->keybag_pending_entries);
    sheng_aks_diag_puts(out, limit, &at, " id_src=");
    sheng_aks_diag_putu(out, limit, &at, d->identity_source);
    sheng_aks_diag_puts(out, limit, &at, " id_mode=");
    sheng_aks_diag_putu(out, limit, &at, d->identity_mode);
    sheng_aks_diag_puts(out, limit, &at, " id_err=");
    sheng_aks_diag_putu(out, limit, &at, d->identity_error);
    sheng_aks_diag_puts(out, limit, &at, " opens=");
    sheng_aks_diag_putu(out, limit, &at, d->opens);
    sheng_aks_diag_puts(out, limit, &at, " refused_opens=");
    sheng_aks_diag_putu(out, limit, &at, d->refused_opens);
    sheng_aks_diag_puts(out, limit, &at, " calls=");
    sheng_aks_diag_putu(out, limit, &at, d->calls);
    sheng_aks_diag_puts(out, limit, &at, " user_calls=");
    sheng_aks_diag_putu(out, limit, &at, d->user_calls);
    sheng_aks_diag_puts(out, limit, &at, " overflow_calls=");
    sheng_aks_diag_putu(out, limit, &at, d->overflow_calls);
    sheng_aks_diag_puts(out, limit, &at, " last_overflow_sel=");
    sheng_aks_diag_putx(out, limit, &at, d->last_overflow_sel);
    sheng_aks_diag_puts(out, limit, &at, "\nselectors:");

    unsigned any_sel = 0;
    for (unsigned sel = 0; sel < SHENG_AKS_DIAG_SELECTORS; ++sel) {
        if (!d->count[sel]) {
            continue;
        }
        any_sel = 1;
        sheng_aks_diag_puts(out, limit, &at, " ");
        sheng_aks_diag_putu(out, limit, &at, sel);
        sheng_aks_diag_puts(out, limit, &at, ":");
        sheng_aks_diag_putu(out, limit, &at, d->count[sel]);
        sheng_aks_diag_puts(out, limit, &at, ":");
        sheng_aks_diag_putx(out, limit, &at, (uint32_t)d->last_rc[sel]);
        if (d->user_count[sel]) {
            sheng_aks_diag_puts(out, limit, &at, "/u");
            sheng_aks_diag_putu(out, limit, &at, d->user_count[sel]);
            sheng_aks_diag_puts(out, limit, &at, ":");
            sheng_aks_diag_putx(out, limit, &at, (uint32_t)d->last_user_rc[sel]);
        }
    }
    if (!any_sel) {
        sheng_aks_diag_puts(out, limit, &at, " none");
    }
    sheng_aks_diag_puts(out, limit, &at, "\nrecent:");

    unsigned any_ring = 0;
    const uint32_t span = d->ring_seq < SHENG_AKS_DIAG_RING
                              ? d->ring_seq
                              : (uint32_t)SHENG_AKS_DIAG_RING;
    for (uint32_t i = 0; i < span; ++i) {
        const uint32_t s = d->ring_seq - span + 1u + i;
        const struct sheng_aks_ring_entry *e = &d->ring[(s - 1u) & (SHENG_AKS_DIAG_RING - 1u)];
        if (e->seq != s) {
            continue;
        }
        any_ring = 1;
        sheng_aks_diag_puts(out, limit, &at, " ");
        sheng_aks_diag_putu(out, limit, &at, e->seq);
        sheng_aks_diag_puts(out, limit, &at, ":pid=");
        sheng_aks_diag_puti(out, limit, &at, e->pid);
        sheng_aks_diag_puts(out, limit, &at, ":sel=");
        sheng_aks_diag_putu(out, limit, &at, e->selector);
        sheng_aks_diag_puts(out, limit, &at, ":in=");
        if (e->in_count) {
            sheng_aks_diag_puti(out, limit, &at, e->in0_i32);
        } else {
            sheng_aks_diag_puts(out, limit, &at, "none");
        }
        sheng_aks_diag_puts(out, limit, &at, ":rc=");
        sheng_aks_diag_putx(out, limit, &at, (uint32_t)e->rc);
    }
    if (!any_ring) {
        sheng_aks_diag_puts(out, limit, &at, " none");
    }

    sheng_aks_diag_puts(out, limit, &at, "\nattempts:");
    unsigned any_attempt = 0;
    for (unsigned i = 0; i < 8u; ++i) {
        const uint32_t *w = d->attempts[i];
        if (!w[0]) {
            continue;
        }
        any_attempt = 1;
        sheng_aks_diag_puts(out, limit, &at, " sel=");
        sheng_aks_diag_putu(out, limit, &at, w[0]);
        sheng_aks_diag_puts(out, limit, &at, ":kind=");
        sheng_aks_diag_putu(out, limit, &at, w[1]);
        sheng_aks_diag_puts(out, limit, &at, ":uid=");
        sheng_aks_diag_putx(out, limit, &at, w[2]);
        sheng_aks_diag_puts(out, limit, &at, ":len=");
        sheng_aks_diag_putu(out, limit, &at, w[3]);
        sheng_aks_diag_puts(out, limit, &at, ":fl=");
        sheng_aks_diag_putx(out, limit, &at, w[4]);
        sheng_aks_diag_puts(out, limit, &at, ":fail=");
        sheng_aks_diag_putu(out, limit, &at, w[5]);
        sheng_aks_diag_puts(out, limit, &at, ">");
        sheng_aks_diag_putu(out, limit, &at, w[6]);
        sheng_aks_diag_puts(out, limit, &at, ":blk=");
        sheng_aks_diag_putu(out, limit, &at, w[7]);
        sheng_aks_diag_puts(out, limit, &at, ">");
        sheng_aks_diag_putu(out, limit, &at, w[8]);
        sheng_aks_diag_puts(out, limit, &at, ":rc=");
        sheng_aks_diag_putx(out, limit, &at, w[9]);
        sheng_aks_diag_puts(out, limit, &at, ":kdf=");
        sheng_aks_diag_putu(out, limit, &at, w[10]);
        sheng_aks_diag_puts(out, limit, &at, "/");
        sheng_aks_diag_putu(out, limit, &at, w[11]);
        sheng_aks_diag_puts(out, limit, &at, "/");
        sheng_aks_diag_putu(out, limit, &at, w[12]);
        sheng_aks_diag_puts(out, limit, &at, "/");
        sheng_aks_diag_putu(out, limit, &at, w[13]);
        sheng_aks_diag_puts(out, limit, &at, ":x=");
        sheng_aks_diag_putu(out, limit, &at, w[14]);
        sheng_aks_diag_puts(out, limit, &at, ":gen=");
        sheng_aks_diag_putu(out, limit, &at, w[15]);
    }
    if (!any_attempt) {
        sheng_aks_diag_puts(out, limit, &at, " none");
    }

    if (at == 0 || out[at - 1] != '\n') {
        out[at++] = '\n';
    }
    out[at] = '\0';
    return at;
}

#endif
