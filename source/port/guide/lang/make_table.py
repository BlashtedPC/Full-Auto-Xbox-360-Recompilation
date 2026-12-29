"""guide_lang.tsv (shared with UNO, copied unchanged) + fa_extra.tsv (Full Auto's own lines) ->
guide_lang_table.inc and guide_lang_codes.inc. fa_tr/<code>.txt holds one language for fa_extra.tsv's lines,
as "<line number>\\t<translation>". A line with no translation yet shows in English."""
from pathlib import Path

here = Path(__file__).resolve().parent


def read(name):
    lines = (here / name).read_text(encoding='utf-8').splitlines()
    return lines[0].split('\t'), [l.split('\t') for l in lines[1:] if l]


def holes(text):
    return text.count('{}') + text.count('{#}')


codes, shared = read('guide_lang.tsv')
extra_codes, extra = read('fa_extra.tsv')
assert codes[0] == 'en' and extra_codes == codes and len(set(codes)) == len(codes)
for path in sorted((here / 'fa_tr').glob('*.txt')):
    column = codes.index(path.stem)
    for line in path.read_text(encoding='utf-8').splitlines():
        if line:
            number, text = line.split('\t')
            extra[int(number) - 1][column] = text

seen, out, bad, missing = set(), [], [], 0
for cells in shared + extra:
    if len(cells) != len(codes) or any(c and holes(c) != holes(cells[0]) for c in cells):
        bad.append(cells[:2])
        continue
    if cells[0] in seen:
        continue
    seen.add(cells[0])
    missing += sum(not c for c in cells)
    out.append('  {{' + ', '.join('"' + (c or cells[0]).replace('\\', '\\\\').replace('"', '\\"') + '"' for c in cells) + '}},')
if bad:
    raise SystemExit('bad rows: %r' % bad)
(here / 'guide_lang_table.inc').write_text('\n'.join(out) + '\n', encoding='utf-8', newline='\n')
(here / 'guide_lang_codes.inc').write_text(
    'inline constexpr std::array<std::string_view, %d> kCodes{%s};\n' % (len(codes), ', '.join('"%s"' % c for c in codes)),
    encoding='utf-8', newline='\n')
print(len(out), 'strings,', len(codes), 'languages,', missing, 'cells still English')
