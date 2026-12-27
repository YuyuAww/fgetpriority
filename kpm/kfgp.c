#include <kpmodule.h>
#include <log.h>
#include <hook.h>
#include <kallsyms.h>
#include <stdint.h>

KPM_NAME("kfgp");
KPM_VERSION("1.0.0");
KPM_LICENSE("GPL");
KPM_AUTHOR("YuyuAww");
KPM_DESCRIPTION("getpriority UID filter KPM for 4.19 KernelPatch/FolkPatch");

extern unsigned long (*kallsyms_lookup_name)(const char *name);
extern uid_t current_uid(void);
extern int compat_copy_to_user(void *to, const void *from, int n);

static int (*p_snprintf)(char *buf, unsigned long size, const char *fmt, ...);
static unsigned long (*p_strlen)(const char *s);

struct pt_regs_min {
    uint64_t regs[31];
    uint64_t sp, pc, pstate;
};

#define PRIO_USER 2
#define IOPRIO_WHO_USER 3
#define ESRCH_NEG (-3L)
#define WILDCARD_CALLER 0xFFFFFFFFU
#define MAX_RULES 8192
#define MAX_EXEMPT 512

struct rule {
    uint32_t caller;
    uint32_t target;
};

static struct rule g_rules[MAX_RULES];
static volatile int g_nrules = 0;
static volatile int g_enabled = 0;
static volatile uint64_t g_hits = 0;
static uint32_t g_exempt[MAX_EXEMPT];
static volatile int g_nexempt = 0;

static void *s_getpriority = 0;
static void *s_setpriority = 0;
static void *s_ioprio_get = 0;

static int is_exempt(uint32_t u)
{
    int n = g_nexempt;
    for (int i = 0; i < n; i++) {
        if (g_exempt[i] == u) return 1;
    }
    return 0;
}

/* SDK sandbox caller UID (20000..29999) maps to host app UID (10000..19999). */
static uint32_t map_caller(uint32_t cu)
{
    if (cu >= 20000U && cu < 30000U) return cu - 10000U;
    return cu;
}

static int hidden_match(uint32_t cu_raw, uint32_t who)
{
    if (!g_enabled) return 0;
    if (cu_raw == 0 || cu_raw == who) return 0;

    uint32_t cu = map_caller(cu_raw);
    if (cu == who) return 0;
    /* A host app querying its own SDK sandbox UID stays visible. */
    if (cu >= 10000U && cu < 20000U && who == cu + 10000U) return 0;
    if (is_exempt(cu_raw) || (cu != cu_raw && is_exempt(cu))) return 0;

    int n = g_nrules;
    for (int i = 0; i < n; i++) {
        uint32_t c = g_rules[i].caller;
        if (c == WILDCARD_CALLER) {
            /* Global wildcard applies to regular app callers only. */
            if (cu < 10000U || cu >= 20000U) continue;
        } else if (c != cu && c != cu_raw) {
            continue;
        }
        if (g_rules[i].target == who) return 1;
    }
    return 0;
}

static uint64_t check_hidden(uint64_t uregs_ptr, uint32_t expected_which)
{
    if (!g_enabled) return 0;
    struct pt_regs_min *r = (struct pt_regs_min *)uregs_ptr;
    if (!r) return 0;
    uint32_t which = (uint32_t)r->regs[0];
    uint32_t who = (uint32_t)r->regs[1];
    if (which != expected_which || who == 0) return 0;

    if (hidden_match((uint32_t)current_uid(), who)) {
        g_hits = g_hits + 1;
        return 1;
    }
    return 0;
}

static void before_getpriority(hook_fargs1_t *fargs, void *udata)
{
    (void)udata;
    if (check_hidden(fargs->arg0, PRIO_USER)) {
        fargs->skip_origin = 1;
        fargs->ret = (uint64_t)ESRCH_NEG;
    }
}

static void before_setpriority(hook_fargs1_t *fargs, void *udata)
{
    (void)udata;
    if (check_hidden(fargs->arg0, PRIO_USER)) {
        fargs->skip_origin = 1;
        fargs->ret = (uint64_t)ESRCH_NEG;
    }
}

static void before_ioprio_get(hook_fargs1_t *fargs, void *udata)
{
    (void)udata;
    if (check_hidden(fargs->arg0, IOPRIO_WHO_USER)) {
        fargs->skip_origin = 1;
        fargs->ret = (uint64_t)ESRCH_NEG;
    }
}

static uint32_t parse_u32(const char **pp)
{
    const char *p = *pp;
    while (*p == ' ' || *p == '\t') p++;
    uint32_t v = 0;
    int any = 0;
    while (*p >= '0' && *p <= '9') {
        v = v * 10 + (uint32_t)(*p - '0');
        p++;
        any = 1;
    }
    *pp = p;
    return any ? v : 0;
}

static int str_starts(const char *s, const char *pre)
{
    while (*pre) {
        if (*s++ != *pre++) return 0;
    }
    return 1;
}

static long kfgp_init(const char *args, const char *event, void *reserved)
{
    (void)args; (void)event; (void)reserved;
    g_enabled = 0;
    g_nrules = 0;
    g_nexempt = 0;

    p_snprintf = (void *)kallsyms_lookup_name("snprintf");
    p_strlen = (void *)kallsyms_lookup_name("strlen");
    if (!p_snprintf || !p_strlen) {
        logke("kfgp: missing snprintf/strlen\n");
        return -1;
    }

    s_getpriority = (void *)kallsyms_lookup_name("__arm64_sys_getpriority");
    s_setpriority = (void *)kallsyms_lookup_name("__arm64_sys_setpriority");
    s_ioprio_get = (void *)kallsyms_lookup_name("__arm64_sys_ioprio_get");
    if (!s_getpriority || !s_setpriority || !s_ioprio_get) {
        logke("kfgp: missing sys symbols\n");
        return -2;
    }

    int e1 = hook_wrap1(s_getpriority, before_getpriority, 0, 0);
    int e2 = hook_wrap1(s_setpriority, before_setpriority, 0, 0);
    int e3 = hook_wrap1(s_ioprio_get, before_ioprio_get, 0, 0);
    logke("kfgp: init hooks gp=%d sp=%d ig=%d (loaded, default disabled)\n", e1, e2, e3);
    if (e1 || e2 || e3) {
        if (!e1) hook_unwrap_remove(s_getpriority, before_getpriority, 0, 1);
        if (!e2) hook_unwrap_remove(s_setpriority, before_setpriority, 0, 1);
        if (!e3) hook_unwrap_remove(s_ioprio_get, before_ioprio_get, 0, 1);
        return e1 ? e1 : (e2 ? e2 : e3);
    }
    return 0;
}

static long reply_to_user(char *out_msg, int outlen, const char *s)
{
    if (!out_msg || outlen <= 0 || !s) return -1;
    unsigned long slen = p_strlen(s) + 1;
    if (slen > (unsigned long)outlen) slen = (unsigned long)outlen;
    int copied = compat_copy_to_user(out_msg, s, (int)slen);
    return copied == (int)slen ? (long)(slen - 1) : -14L;
}

static long kfgp_ctl0(const char *args, char *out_msg, int outlen)
{
    if (!args) return -1;
    char kbuf[160];
    const char *p = args;
    while (*p == ' ') p++;

    if (str_starts(p, "status")) {
        p_snprintf(kbuf, sizeof(kbuf),
                   "{\"loaded\":true,\"enabled\":%d,\"rules\":%d,\"hits\":%llu,\"exempt\":%d}",
                   g_enabled, g_nrules, (unsigned long long)g_hits, g_nexempt);
        return reply_to_user(out_msg, outlen, kbuf);
    }
    if (str_starts(p, "clear")) {
        g_nrules = 0;
        g_nexempt = 0;
        if (out_msg) reply_to_user(out_msg, outlen, "ok");
        return 0;
    }
    if (str_starts(p, "enable")) {
        p += 6;
        uint32_t v = parse_u32(&p);
        g_enabled = v ? 1 : 0;
        if (out_msg) reply_to_user(out_msg, outlen, "ok");
        return 0;
    }
    if (str_starts(p, "exempt")) {
        p += 6;
        uint32_t u = parse_u32(&p);
        if (u == 0) return -2;
        if (is_exempt(u)) {
            if (out_msg) reply_to_user(out_msg, outlen, "dup");
            return 0;
        }
        int n = g_nexempt;
        if (n >= MAX_EXEMPT) return -3;
        g_exempt[n] = u;
        g_nexempt = n + 1;
        if (out_msg) reply_to_user(out_msg, outlen, "ok");
        return 0;
    }
    if (str_starts(p, "rule")) {
        p += 4;
        uint32_t c = parse_u32(&p);
        uint32_t t = parse_u32(&p);
        if (c != WILDCARD_CALLER && c == 0) return -4;
        if (t == 0) return -2;
        int n = g_nrules;
        for (int i = 0; i < n; i++) {
            if (g_rules[i].caller == c && g_rules[i].target == t) {
                if (out_msg) reply_to_user(out_msg, outlen, "dup");
                return 0;
            }
        }
        if (n >= MAX_RULES) return -3;
        g_rules[n].caller = c;
        g_rules[n].target = t;
        g_nrules = n + 1;
        if (out_msg) reply_to_user(out_msg, outlen, "ok");
        return 0;
    }
    if (str_starts(p, "test")) {
        p += 4;
        uint32_t c = parse_u32(&p);
        uint32_t t = parse_u32(&p);
        int r = hidden_match(c, t) ? 1 : 0;
        return reply_to_user(out_msg, outlen, r ? "1" : "0");
    }
    return -9;
}

static long kfgp_exit(void *reserved)
{
    (void)reserved;
    g_enabled = 0;
    g_nrules = 0;
    g_nexempt = 0;
    if (s_getpriority) hook_unwrap_remove(s_getpriority, before_getpriority, 0, 1);
    if (s_setpriority) hook_unwrap_remove(s_setpriority, before_setpriority, 0, 1);
    if (s_ioprio_get) hook_unwrap_remove(s_ioprio_get, before_ioprio_get, 0, 1);
    logke("kfgp: exit clean\n");
    return 0;
}

KPM_INIT(kfgp_init);
KPM_CTL0(kfgp_ctl0);
KPM_EXIT(kfgp_exit);
