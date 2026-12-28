"""AGGRO Dragon Claw, modified 2026-12-29. See README.md for license and editing."""
from pathlib import Path
from build import build


NAMES = ('aggroOther', 'aggroPlayer', 'aggroMemory', 'aggroPulse')


def artwork(index):
    pulse = NAMES[index] == 'aggroPulse'
    # Align the 2x underlay with the 1.45x core so the tips extend the same three cuts.
    if pulse:
        parts = []
        for i in (-1, 0, 1):
            for color, w in [('101318', 1.95), ('ff7560', 1.45)]:
                length = (10 if i else 12) - (1.95 - w)
                points = [(3, -length), (w, 0), (-4, length), (-w-.5, 1), (-w+.5, -4)]
                parts.append((color, [(i*4.2+x, y) for x, y in points]))
        return parts
    player = NAMES[index] == 'aggroPlayer'
    width = 2.1 if index == 0 else 1.65
    parts = []
    for i in ((0,), (-1, 0, 1), (-1, 1))[index]:
        for color, w in [('101318', 3), ('ff5045' if player else 'c8c8c4', width)]:
            length = (10 if i else 12) - (3 - w)
            points = [(3, -length), (w, 0), (-4, length), (-w-1, 1), (-w, -4)]
            parts.append((color, [(i*6+x, y) for x, y in points]))
    return parts


if __name__ == '__main__':
    assert [len(artwork(i)) for i in range(4)] == [2, 6, 4, 6]
    movie = build(artwork, NAMES)
    assert all(movie.count(name.encode()+b'\0') == 1 for name in NAMES)
    target = Path(__file__).resolve().parents[1]/'out/DragonClaw/Interface/A99RO/A99RO.swf'
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(movie)
    print(target)