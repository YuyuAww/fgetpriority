"""Check version references and simple local Markdown links, offline."""

import re
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
READMES = ('README.md', 'README_zh-CN.md')


def read(name):
    return (ROOT / name).read_text(encoding='utf-8')


def check():
    metadata = read('magisk/module.prop')
    version = re.findall(r'^version=(v\d+\.\d+\.\d+)$', metadata, re.M)
    code = re.findall(r'^versionCode=(\d+)$', metadata, re.M)
    if len(version) != 1 or len(code) != 1:
        yield 'magisk/module.prop: expected one version and one versionCode'
        return

    heading = f'## {version[0]} (versionCode {code[0]})'
    first = next((s for s in read('changelog.md').splitlines() if s.startswith('## ')), '')
    if first != heading:
        yield f'changelog.md: expected first release heading {heading!r}'

    for name in (*READMES, 'CONTRIBUTING.md'):
        text = read(name)
        if name in READMES:
            versions = set(re.findall(r'`(v\d+\.\d+\.\d+)`', text))
            if versions != {version[0]}:
                yield f'{name}: expected `{version[0]}` as the release reference'
        for line_no, line in enumerate(text.splitlines(), 1):
            for link in re.findall(r'\]\(([^\s)]+)\)', line):
                url = urlsplit(link)
                if url.scheme or url.netloc or not url.path:
                    continue
                target = (ROOT / unquote(url.path)).resolve()
                if ROOT not in target.parents or not target.exists():
                    yield f'{name}:{line_no}: invalid local link: {link}'


if __name__ == '__main__':
    try:
        errors = list(check())
    except (OSError, ValueError) as exc:
        sys.exit(f'Documentation check failed: {exc}')
    if errors:
        sys.exit('\n'.join(errors))
    print('Documentation checks passed.')
