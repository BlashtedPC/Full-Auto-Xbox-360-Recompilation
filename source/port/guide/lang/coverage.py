"""List on-screen-looking string literals the table does not cover: python coverage.py FILE..."""
import re, sys
from pathlib import Path

here = Path(__file__).resolve().parent
rows = [l.split('\t')[0] for l in (here / 'guide_lang.tsv').read_text(encoding='utf-8').splitlines()[1:] if l]
exact = set(rows)
patterns = [re.compile('^' + re.escape(r).replace(r'\{\}', '.+').replace(r'\{\#\}', r'\d+') + '$', re.S) for r in rows if '{' in r]
literal = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
noise = re.compile(r'REX\w*LOG|REXSYS|#include|REX_SETTING|Err\(|log\(|LOG_|XELOG|LOG[IWE]\(|static_assert|assert\(')
covered = lambda s: s in exact or any(p.match(s) for p in patterns)
out = {}
for name in sys.argv[1:]:
    for line in Path(name).read_text(encoding='utf-8', errors='replace').splitlines():
        if noise.search(line) or line.lstrip().startswith('//'):
            continue
        for s in literal.findall(line):
            # Words a player could read: a capitalised word, or two words.
            if not (re.match(r'^ ?[A-Z][a-z]', s) or re.search(r'[a-z]{2,} [a-z]{2,}', s)):
                continue
            if re.search(r'[\\/_=<>]{1}\w|::|\.(png|json|xex|ttf|txt|wav|toml|xml|so|dll)\b|^[a-z]+\.[a-z_.]+$|^[A-Z]\w*[A-Z]\w*$|^Content-|^HTTP', s):
                continue
            if not covered(s):
                out.setdefault(s, Path(name).name)
for s, name in out.items():
    print(f'{name}\t{s}')
print(len(out), 'not covered', file=sys.stderr)
