#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>

#define SC_HELLO 0x1000
#define SC_KPM_LOAD 0x1020
#define SC_KPM_UNLOAD 0x1021
#define SC_KPM_CONTROL 0x1022
#define SC_KPM_NUMS 0x1030
#define SC_KPM_LIST 0x1031
#define KPM_NAME "kfgp"

static long sc4(long cmd, long a1, long a2, long a3, long a4) {
    return syscall(45, "su", cmd, a1, a2, a3, a4);
}

static long do_ctl(const char *args, char *out, int outlen) {
    memset(out, 0, outlen);
    return sc4(SC_KPM_CONTROL, (long)KPM_NAME, (long)args, (long)out, outlen);
}

static long query_prio_as(uint32_t run_as_uid, int which, uint32_t who) {
    pid_t pid = fork();
    if (pid == 0) {
        if (setresuid(run_as_uid, run_as_uid, run_as_uid) != 0) {
            _exit(120);
        }
        errno = 0;
        long r = syscall(SYS_getpriority, which, (int)who);
        _exit(r == -1 ? (100 + (errno % 100)) : (int)(r & 0xff));
    }
    int st = 0;
    waitpid(pid, &st, 0);
    return (st >> 8) & 0xff;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: kfgpctl <load|unload|list|nums|status|clear|enable|rule|test>\n");
        return 1;
    }
    const char *cmd = argv[1];
    if (!strcmp(cmd, "hello")) {
        printf("hello=0x%lx\n", sc4(SC_HELLO, 0, 0, 0, 0));
        return 0;
    }
    if (!strcmp(cmd, "nums")) {
        printf("nums=%ld\n", sc4(SC_KPM_NUMS, 0, 0, 0, 0));
        return 0;
    }
    if (!strcmp(cmd, "list")) {
        char buf[4096] = {0};
        long r = sc4(SC_KPM_LIST, (long)buf, (long)sizeof(buf), 0, 0);
        printf("list rc=%ld\n%s\n", r, buf);
        return 0;
    }
    if (!strcmp(cmd, "load")) {
        if (argc < 3) return 2;
        struct { unsigned int magic; unsigned int size; int code; char msg[160]; } res;
        memset(&res, 0, sizeof(res));
        long r = syscall(45, "su", (long)SC_KPM_LOAD, argv[2], "", &res, 0L);
        printf("load rc=%ld code=%d msg=%s\n", r, res.code, res.msg);
        return r == 0 ? 0 : 3;
    }
    if (!strcmp(cmd, "unload")) {
        struct { unsigned int magic; unsigned int size; int code; char msg[160]; } res;
        memset(&res, 0, sizeof(res));
        long r = syscall(45, "su", (long)SC_KPM_UNLOAD, (long)KPM_NAME, &res, 0L, 0L);
        printf("unload rc=%ld code=%d msg=%s\n", r, res.code, res.msg);
        return r == 0 ? 0 : 3;
    }
    if (!strcmp(cmd, "rule")) {
        if (argc < 4) return 2;
        char a[128];
        if (!strcmp(argv[2], "*"))
            snprintf(a, sizeof(a), "rule %u %s", 0xFFFFFFFFU, argv[3]);
        else
            snprintf(a, sizeof(a), "rule %s %s", argv[2], argv[3]);
        char out[1024];
        long rc = do_ctl(a, out, sizeof(out));
        printf("rule rc=%ld\n", rc);
        return rc == 0 ? 0 : 4;
    }
    if (!strcmp(cmd, "status") || !strcmp(cmd, "clear")) {
        char out[1024];
        long rc = do_ctl(cmd, out, sizeof(out));
        printf("rc=%ld out=%s\n", rc, out);
        return 0;
    }
    if (!strcmp(cmd, "enable")) {
        char a[64]; snprintf(a, sizeof(a), "enable %s", argv[2]);
        char out[64]; long rc = do_ctl(a, out, sizeof(out));
        printf("enable rc=%ld\n", rc);
        return 0;
    }
    if (!strcmp(cmd, "test") && argc >= 4) {
        uint32_t cu = (uint32_t)strtoul(argv[2], 0, 10);
        uint32_t tu = (uint32_t)strtoul(argv[3], 0, 10);
        long b = query_prio_as(cu, 2, tu);
        char a[128]; char out[256];
        snprintf(a, sizeof(a), "rule %u %u", cu, tu);
        do_ctl(a, out, sizeof(out));
        do_ctl("enable 1", out, sizeof(out));
        long f = query_prio_as(cu, 2, tu);
        do_ctl("enable 0", out, sizeof(out));
        do_ctl("clear", out, sizeof(out));
        printf("caller=%u target=%u baseline_code=%ld filtered_code=%ld\n", cu, tu, b, f);
        return 0;
    }
    printf("unknown cmd\n");
    return 1;
}
