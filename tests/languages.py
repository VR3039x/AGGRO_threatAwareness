"""Check menu coverage and shipped catalogs. Pass filenames to check a subset."""
from configparser import ConfigParser
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1]
folder = root / 'data/SKSE/Plugins/A99RO/Languages'


def read(path):
    ini = ConfigParser(interpolation=None, delimiters=('=',))
    ini.optionxform = str
    ini.read_string(path.read_text(encoding='utf-8-sig'), source=str(path))
    assert ini.sections() == ['Strings'] and not ini.defaults(), path
    strings = dict(ini['Strings'])
    assert len(strings) == len({k.lower() for k in strings}), path
    for k, v in strings.items():
        assert re.fullmatch('[A-Za-z][A-Za-z0-9]*', k), (path, k)
        assert 0 < len(v.encode()) < 1024 and not re.search(r'[%#\x00-\x1f]', v), (path, k)
    nav = [strings[k] for k in ('Title','General','Appearance','Floating','Boss','Compatibility','Diagnostics')]
    assert len(nav) == len(set(nav)) and '/' not in ''.join(nav), path
    return strings


english = read(folder / 'English.ini')
overlay = (root / 'src/Overlay.h').read_text(encoding='utf-8')
source = {s for s in re.findall(r'"([^"\n]*)"', overlay) if s.strip() and not s.startswith('%')}
for provider in ('smf', 'flick'):
    code = (root / f'src/{provider}.cpp').read_text(encoding='utf-8')
    source.update(re.findall(r'"(Menu: [A-Z]+|Save settings)"', code))
assert len(english) == len(set(english.values())), 'English labels must be unique'
assert source == set(english.values()), source.symmetric_difference(english.values())
print(f'{len(english)} English labels match the menu')
for path in [folder / name for name in sys.argv[1:]] or sorted(folder.glob('*.ini')):
    catalog = read(path)
    assert catalog.keys() == english.keys(), (path, catalog.keys() ^ english.keys())
    print(path.name, 'OK')