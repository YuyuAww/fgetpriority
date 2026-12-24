#!/usr/bin/env python3
import re

p = 'kernel/main.c'
s = open(p).read()

start = s.index('// override kprobe reg and unreg')
end = s.index('static size_t get_ksym_size')
old_reg = s[start:end]
s = s[:start] + '#ifdef CONFIG_KPROBES\n' + old_reg + '#endif\n\n' + s[end:]

s = s.replace('#include "routine_kp.c"', '#ifdef CONFIG_KPROBES\n#include "routine_kp.c"\n#endif')

i0 = s.index('\tint ret =\n')
i1 = s.index('\tpr_info("init: kp fallback failed!')
s = s[:i0] + '''\tint ret = getpriority_hook_init();
\tpr_info("init: raw hook ret: %d\\n", ret);
\tif (!ret)
\t\tgoto done;
#ifndef CONFIG_KPROBES
\treturn ret;
#else
\tret = getpriority_kp_init();
\tif (!ret)
\t\tgoto done;
#endif
''' + s[i1:]
s = s.replace('\tgetpriority_kp_exit();\n', '\t#ifdef CONFIG_KPROBES\n\tgetpriority_kp_exit();\n\t#endif\n')
open(p, 'w').write(s)

kh = open('kernel/kernel.h').read()
kh = kh.replace('#include <linux/kprobes.h>', '#ifdef CONFIG_KPROBES\n#include <linux/kprobes.h>\n#endif')
open('kernel/kernel.h', 'w').write(kh)
print('patched ok')
