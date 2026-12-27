# kfgp_apply.awk - compile fgetpriority-style runtime.conf into kfgp KPM rule batch
# Usage: awk -f kfgp_apply.awk runtime.conf apps.tsv > batch.txt
# Batch commands read by: kfgpctl batch batch.txt

function emit(caller, t) {
    if (t < 10000 || t > 19999) return
    add_rule(caller, t)
    if (int(flags / 4) % 2 == 1) add_rule(caller, t + 10000)
}

function add_rule(caller, target,   key) {
    key = caller SUBSEP target
    if (key in seen) return
    seen[key] = 1
    rule_cnt++
    if (rule_cnt > 8192) { overflow = 1; return }
    print "rule " caller " " target
}

function emit_targets(p, caller,   i, u, m) {
    m = mode[p]
    if (m == "") m = "blacklist"
    if (m == "blacklist") {
        for (i = 1; i <= hide_cnt[p]; i++) {
            u = hide_list[p SUBSEP i]
            emit(caller, u)
        }
    } else if (m == "allowlist") {
        for (i = 1; i <= app_cnt; i++) {
            u = app_list[i]
            if (!((p SUBSEP u) in allow) || ((p SUBSEP u) in hide)) emit(caller, u)
        }
        for (i = 1; i <= hide_cnt[p]; i++) {
            u = hide_list[p SUBSEP i]
            emit(caller, u)
        }
    } else {
        for (i = 1; i <= app_cnt; i++) emit(caller, app_list[i])
        for (i = 1; i <= hide_cnt[p]; i++) {
            u = hide_list[p SUBSEP i]
            emit(caller, u)
        }
    }
}

BEGIN {
    cur = 0; flags = 0; c_mode = "all"; rule_cnt = 0; overflow = 0
    app_cnt = 0
}

FILENAME == ARGV[1] {
    line = $0
    sub(/\r$/, "", line)
    if (line == "" || substr(line, 1, 1) == "#") next
    n = split(line, f, /[ \t]+/)
    if (n < 2) next
    if (f[1] == "profile") {
        cur = f[2] + 0
        if (cur > 0 && !(cur in prof_used)) { prof_used[cur] = 1; prof_list[++prof_cnt] = cur }
    } else if (f[1] == "mode") {
        mode[cur] = f[2]
    } else if (f[1] == "caller_mode") {
        c_mode = f[2]
    } else if (f[1] == "flags") {
        flags = f[2] + 0
    } else if (f[1] == "allow") {
        u = f[2] + 0
        if (u >= 10000 && u <= 19999) {
            if (!((cur SUBSEP u) in allow)) {
                allow[cur SUBSEP u] = 1
                allow_list[cur SUBSEP (++allow_cnt[cur])] = u
            }
        }
    } else if (f[1] == "hide") {
        u = f[2] + 0
        if (u >= 10000 && u <= 19999) {
            if (!((cur SUBSEP u) in hide)) {
                hide[cur SUBSEP u] = 1
                hide_list[cur SUBSEP (++hide_cnt[cur])] = u
            }
        }
    } else if (f[1] == "scope") {
        u = f[2] + 0
        if (u >= 10000 && u <= 19999 && !(u in scope)) {
            scope[u] = 1
            scope_list[++scope_cnt] = u
        }
    } else if (f[1] == "exempt") {
        u = f[2] + 0
        if (u >= 10000 && u <= 19999 && !(u in exempt)) {
            exempt[u] = 1
            exempt_list[++exempt_cnt] = u
        }
    } else if (f[1] == "bind") {
        u = f[2] + 0
        if (u >= 10000 && u <= 19999) {
            if (!((cur SUBSEP u) in bound)) {
                bound[cur SUBSEP u] = 1
                bind_list[cur SUBSEP (++bind_cnt[cur])] = u
            }
        }
    }
    next
}

FILENAME == ARGV[2] {
    line = $0
    sub(/\r$/, "", line)
    if (line == "") next
    n = split(line, f, "\t")
    if (n >= 2) {
        u = f[2] + 0
        if (u >= 10000 && u <= 19999 && !(u in app_seen)) {
            app_seen[u] = 1
            app_list[++app_cnt] = u
        }
    }
    next
}

END {
    print "clear"
    for (i = 1; i <= exempt_cnt; i++) print "exempt " exempt_list[i]

    # Global profile 0
    if (c_mode == "scoped") {
        for (i = 1; i <= scope_cnt; i++) {
            u = scope_list[i]
            if (!(u in exempt)) emit_targets(0, u)
        }
    } else {
        emit_targets(0, 4294967295)
    }

    # Bound per-caller profiles
    for (i = 1; i <= prof_cnt; i++) {
        p = prof_list[i]
        for (j = 1; j <= bind_cnt[p]; j++) {
            u = bind_list[p SUBSEP j]
            if (!(u in exempt)) emit_targets(p, u)
        }
    }

    if (int(flags / 2) % 2 == 1) print "enable 1"
    else print "enable 0"
    if (overflow) print "WARN: kfgp rule limit 8192 exceeded" > "/dev/stderr"
}
