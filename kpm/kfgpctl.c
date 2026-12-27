#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>

#define SC_KPM_LOAD 0x1020
#define SC_KPM_UNLOAD 0x1021
#define SC_KPM_CONTROL 0x1022
#define SC_KPM_NUMS 0x1030
#define SC_KPM_LIST 0x1031
#define KPM_NAME "kfgp"
#define PRIO_USER 2

static long sc4(long cmd, long a1, long a2, long a3, long a4) {
    return syscall(45, "su", cmd, a1, a2, a3, a4);
}

static long do_ctl(const char *args, char *out, int outlen) {
    if (out && outlen > 0) memset(out, 0, outlen);
    return sc4(SC_KPM_CONTROL, (long)KPM_NAME, (long)args, (long)out, outlen);
}

static int is_loaded(void) {
    char buf[8192] = {0};
    sc4(SC_KPM_LIST, (long)buf, (long)sizeof(buf), 0, 0);
    const char *p = buf;
    while (*p) {
        while (*p == '\n' || *p == ' ' || *p == '\t') p++;
        const char *s = p;
        while (*p && *p != '\n') p++;
        size_t len = (size_t)(p - s);
        if (len == strlen(KPM_NAME) && strncmp(s, KPM_NAME, len) == 0) return 1;
    }
    return 0;
}

static int module_load(const char *kpm_path) {
    if (is_loaded()) return 0;
    struct { unsigned int magic; unsigned int size; int code; char msg[160]; } res;
    memset(&res, 0, sizeof(res));
    long r = syscall(45, "su", (long)SC_KPM_LOAD, kpm_path, "", &res, 0L);
    return (r == 0) ? 0 : -1;
}

static int module_unload(void) {
    if (!is_loaded()) return 0;
    struct { unsigned int magic; unsigned int size; int code; char msg[160]; } res;
    memset(&res, 0, sizeof(res));
    long r = syscall(45, "su", (long)SC_KPM_UNLOAD, (long)KPM_NAME, &res, 0L, 0L);
    return (r == 0) ? 0 : -1;
}

/* ---- Minimal helpers to extract package lists from HMA config.json ---- */
static char *read_file(const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return NULL;
    off_t sz = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    if (sz <= 0 || sz > 4 * 1024 * 1024) { close(fd); return NULL; }
    char *b = malloc((size_t)sz + 1);
    ssize_t n = read(fd, b, (size_t)sz);
    close(fd);
    if (n <= 0) { free(b); return NULL; }
    b[n] = '\0';
    return b;
}

/* Find "key" : { ... } or "key" : [ ... ] with balanced brackets */
static const char *find_json_value(const char *start, const char *end, const char *key) {
    size_t klen = strlen(key);
    const char *p = start;
    while (p < end) {
        const char *q = memchr(p, '"', (size_t)(end - p));
        if (!q || q + klen + 1 > end) return NULL;
        if (memcmp(q + 1, key, klen) == 0 && q[1 + klen] == '"') {
            const char *c = q + klen + 2;
            while (c < end && (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t')) c++;
            if (c < end && *c == ':') {
                c++;
                while (c < end && (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t')) c++;
                return c;
            }
        }
        p = q + 1;
    }
    return NULL;
}

static const char *skip_value(const char *p, const char *end) {
    if (p >= end) return end;
    if (*p == '{' || *p == '[') {
        char open_c = *p, close_c = (*p == '{') ? '}' : ']';
        int depth = 0;
        int in_str = 0, esc = 0;
        for (; p < end; p++) {
            char ch = *p;
            if (in_str) {
                if (esc) esc = 0;
                else if (ch == '\\') esc = 1;
                else if (ch == '"') in_str = 0;
            } else {
                if (ch == '"') in_str = 1;
                else if (ch == open_c) depth++;
                else if (ch == close_c) {
                    depth--;
                    if (depth == 0) return p + 1;
                }
            }
        }
        return end;
    }
    if (*p == '"') {
        p++;
        while (p < end && *p != '"') { if (*p == '\\') p++; p++; }
        return p < end ? p + 1 : end;
    }
    while (p < end && *p != ',' && *p != '}' && *p != ']' && *p != '\n') p++;
    return p;
}

/* Append strings from a JSON string array to list (each buf 256B), avoiding duplicates */
static int collect_str_array(const char *arr, const char *end, char (*out)[256], int count, int maxn) {
    if (!arr || *arr != '[') return count;
    const char *p = arr + 1;
    while (p < end) {
        while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t' || *p == ',')) p++;
        if (p >= end || *p == ']') break;
        if (*p == '"') {
            p++;
            const char *s = p;
            while (p < end && *p != '"') { if (*p == '\\') p++; p++; }
            size_t len = (size_t)(p - s);
            if (len > 0 && len < 250) {
                char tmp[256];
                memcpy(tmp, s, len); tmp[len] = '\0';
                int dup = 0;
                for (int i = 0; i < count; i++) if (strcmp(out[i], tmp) == 0) { dup = 1; break; }
                if (!dup && count < maxn) { strcpy(out[count], tmp); count++; }
            }
            if (p < end) p++;
        } else {
            p = skip_value(p, end);
        }
    }
    return count;
}

static uint32_t lookup_uid(const char *pkg) {
    char *b = read_file("/data/system/packages.list");
    if (!b) return 0;
    uint32_t uid = 0;
    char *save = NULL;
    for (char *line = strtok_r(b, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char name[256] = {0};
        unsigned int u = 0;
        if (sscanf(line, "%255s %u", name, &u) == 2 && strcmp(name, pkg) == 0) {
            uid = u;
            break;
        }
    }
    free(b);
    return uid;
}

static int pkg_hidden_for_caller(const char *caller_pkg, int *uid_list, int maxn) {
    /* Locate HMA config */
    char path[512] = "/data/misc/hide_my_applist/config.json";
    DIR *dp = opendir("/data/misc");
    if (dp) {
        struct dirent *de;
        while ((de = readdir(dp))) {
            if (strncmp(de->d_name, "hide_my_applist_", 16) == 0) {
                snprintf(path, sizeof(path), "/data/misc/%s/config.json", de->d_name);
                break;
            }
        }
        closedir(dp);
    }
    char *cfg = read_file(path);
    if (!cfg) return -1;
    const char *end = cfg + strlen(cfg);

    char (*pkgs)[256] = calloc(1024, 256);
    int np = 0, opp_n = 0, whitelist = 0;
    char (*opp)[256] = calloc(256, 256);

    const char *scope = find_json_value(cfg, end, "scope");
    if (scope && *scope == '{') {
        const char *ce = skip_value(scope, end);
        const char *app = find_json_value(scope, ce, caller_pkg);
        if (app && *app == '{') {
            const char *ae = skip_value(app, ce);
            const char *uw = find_json_value(app, ae, "useWhitelist");
            if (uw && strncmp(uw, "true", 4) == 0) whitelist = 1;
            np = collect_str_array(find_json_value(app, ae, "extraAppList"), ae, pkgs, np, 1024);
            opp_n = collect_str_array(find_json_value(app, ae, "extraOppositeAppList"), ae, opp, 0, 256);

            /* templates referenced by applyTemplates */
            char (*tlist)[256] = calloc(64, 256);
            int tn = collect_str_array(find_json_value(app, ae, "applyTemplates"), ae, tlist, 0, 64);
            const char *tmpl_root = find_json_value(cfg, end, "templates");
            if (tmpl_root && *tmpl_root == '{') {
                const char *tre = skip_value(tmpl_root, end);
                for (int i = 0; i < tn; i++) {
                    const char *tv = find_json_value(tmpl_root, tre, tlist[i]);
                    if (tv && *tv == '{') {
                        const char *tve = skip_value(tv, tre);
                        const char *wl = find_json_value(tv, tve, "isWhitelist");
                        if (wl && strncmp(wl, "true", 4) == 0) whitelist = 1;
                        np = collect_str_array(find_json_value(tv, tve, "appList"), tve, pkgs, np, 1024);
                    }
                }
            }
            free(tlist);
        }
    }

    int out_n = 0;
    if (!whitelist) {
        /* Blacklist mode: hide the listed packages (except opposite/allowed list) */
        for (int i = 0; i < np && out_n < maxn; i++) {
            int is_opp = 0;
            for (int j = 0; j < opp_n; j++) if (strcmp(pkgs[i], opp[j]) == 0) is_opp = 1;
            if (is_opp || strcmp(pkgs[i], caller_pkg) == 0) continue;
            uint32_t u = lookup_uid(pkgs[i]);
            if (!u) continue;
            /* only include UIDs that currently have processes (root getpriority returns >= 0) */
            if (syscall(SYS_getpriority, PRIO_USER, u) < 0) continue;
            int dup = 0;
            for (int j = 0; j < out_n; j++) if (uid_list[j] == (int)u) dup = 1;
            if (!dup) uid_list[out_n++] = (int)u;
        }
    }
    free(pkgs); free(opp); free(cfg);
    return out_n;
}

/* Merge sync across multiple space-separated caller packages/UIDs */
static int sync_multi(const char *pkg_list_str) {
    if (!is_loaded()) return -2;
    char buf[512];
    strncpy(buf, pkg_list_str, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    struct { uint32_t cuid; int uids[512]; int n; } callers[16];
    int nc = 0;
    char *save = NULL;
    for (char *tok = strtok_r(buf, " ,", &save); tok && nc < 16; tok = strtok_r(NULL, " ,", &save)) {
        char tmp[64];
        snprintf(tmp, sizeof(tmp), "%s", tok);
        int n = pkg_hidden_for_caller(tmp, (int *)callers[nc].uids, 512);
        if (n < 0) continue;
        uint32_t cuid = lookup_uid(tmp);
        if (!cuid) {
            char *ep = NULL;
            unsigned long v = strtoul(tmp, &ep, 10);
            if (!ep || *ep != '\0' || !v) continue;
            cuid = (uint32_t)v;
        }
        callers[nc].cuid = cuid;
        callers[nc].n = n;
        nc++;
    }

    char out[128], cmd[128];
    do_ctl("clear", out, sizeof(out));
    for (int i = 0; i < nc; i++) {
        for (int j = 0; j < callers[i].n; j++) {
            snprintf(cmd, sizeof(cmd), "rule %u %u", callers[i].cuid, (unsigned)callers[i].uids[j]);
            do_ctl(cmd, out, sizeof(out));
        }
    }
    if (nc > 0) do_ctl("enable 1", out, sizeof(out));
    return nc;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: kfgpctl <load <kpm>|unload|status|enable|rule|exempt|clear|sync <pkgs...>|daemon '<pkg1 pkg2>' <sec> [disable_flag]|batch <file>|probe <uid>>\n");
        return 1;
    }
    const char *cmd = argv[1];
    if (!strcmp(cmd, "load")) {
        const char *p = argc >= 3 ? argv[2] : "/data/adb/modules/kfgp/kfgp.kpm";
        int r = module_load(p);
        printf("load: %s\n", r == 0 ? "ok" : "fail");
        return r == 0 ? 0 : 3;
    }
    if (!strcmp(cmd, "unload")) {
        int r = module_unload();
        printf("unload: %s\n", r == 0 ? "ok" : "fail");
        return r == 0 ? 0 : 3;
    }
    if (!strcmp(cmd, "status")) {
        char out[512];
        if (!is_loaded()) { printf("{\"loaded\":false}\n"); return 0; }
        do_ctl("status", out, sizeof(out));
        printf("%s", out);
        return 0;
    }
    if (!strcmp(cmd, "enable") && argc >= 3) {
        char a[32]; snprintf(a, sizeof(a), "enable %s", argv[2]);
        do_ctl(a, NULL, 0);
        return 0;
    }
    if (!strcmp(cmd, "clear")) { do_ctl("clear", NULL, 0); return 0; }
    if (!strcmp(cmd, "rule") && argc >= 4) {
        char a[128];
        if (!strcmp(argv[2], "*")) snprintf(a, sizeof(a), "rule %u %s", 0xFFFFFFFFU, argv[3]);
        else snprintf(a, sizeof(a), "rule %s %s", argv[2], argv[3]);
        return do_ctl(a, NULL, 0) == 0 ? 0 : 4;
    }
    if (!strcmp(cmd, "exempt") && argc >= 3) {
        char a[64]; snprintf(a, sizeof(a), "exempt %s", argv[2]);
        return do_ctl(a, NULL, 0) == 0 ? 0 : 4;
    }
    if (!strcmp(cmd, "batch") && argc >= 3) {
        FILE *f = fopen(argv[2], "r");
        if (!f) { fprintf(stderr, "batch: cannot open %s\n", argv[2]); return 6; }
        char line[512];
        int fail = 0, ok = 0;
        while (fgets(line, sizeof(line), f)) {
            char *p = line;
            while (*p == ' ' || *p == '\t') p++;
            size_t l = strlen(p);
            while (l > 0 && (p[l-1] == '\n' || p[l-1] == '\r' || p[l-1] == ' ' || p[l-1] == '\t')) p[--l] = '\0';
            if (l == 0 || *p == '#') continue;
            char out[128];
            long r = do_ctl(p, out, sizeof(out));
            if (r < 0) { fail++; fprintf(stderr, "batch: failed (%ld): %s\n", r, p); }
            else ok++;
        }
        fclose(f);
        if (fail) { fprintf(stderr, "batch: %d ok, %d failed\n", ok, fail); return 6; }
        return 0;
    }
    if (!strcmp(cmd, "probe") && argc >= 3) {
        unsigned long uid = strtoul(argv[2], NULL, 10);
        long gp = syscall(SYS_getpriority, PRIO_USER, (int)uid);
#ifdef SYS_ioprio_get
        long io = syscall(SYS_ioprio_get, 3, (int)uid);
#else
        long io = -1;
#endif
        printf("{\"uid\":%lu,\"getpriority\":%ld,\"ioprio_get\":%ld}\n", uid, gp, io);
        return 0;
    }
    if (!strcmp(cmd, "sync") && argc >= 3) {
        char list[512] = {0};
        for (int i = 2; i < argc; i++) {
            if (i > 2) strncat(list, " ", sizeof(list) - strlen(list) - 1);
            strncat(list, argv[i], sizeof(list) - strlen(list) - 1);
        }
        int nc = sync_multi(list);
        printf("sync callers=%d\n", nc);
        return nc >= 0 ? 0 : 5;
    }
    if (!strcmp(cmd, "daemon") && argc >= 4) {
        int interval = atoi(argv[3]);
        if (interval < 5) interval = 15;
        const char *kpm = "/data/adb/modules/kfgp/kfgp.kpm";
        const char *disable_flag = (argc >= 5) ? argv[4] : NULL;
        for (;;) {
            if (!is_loaded()) module_load(kpm);
            if (is_loaded()) {
                if (disable_flag && access(disable_flag, F_OK) == 0) {
                    do_ctl("enable 0", NULL, 0);
                } else {
                    sync_multi(argv[2]);
                }
            }
            sleep((unsigned)interval);
        }
        return 0;
    }
    printf("unknown cmd\n");
    return 1;
}
