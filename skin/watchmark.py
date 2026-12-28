"""Watchmark artwork, adapted for the standalone generator 2026-12-29."""
from pathlib import Path
from build import build


def watchmark(player):
    ink = '101318'
    color = 'ff5045' if player else 'c8c8c4'
    blade = [(3,-11),(11,-5),(10,4),(5,9),(6,1),(6,-3)]
    face = [(5,-8),(9.5,-4.5),(8.5,3.5),(6.5,6),(7.5,-3.5)]
    parts = []
    for side in (1,-1):
        for fill, points in [(ink,blade),(color,face)]:
            parts.append((fill,[(side*x,side*y) for x,y in points]))
    if player:
        for fill,w,h in [(ink,6,10),(color,4.5,8)]:
            parts.append((fill,[(0,-h),(w,0),(0,h),(-w,0)]))
    return parts


if __name__ == '__main__':
    target = Path(__file__).resolve().parents[1]/'out/Watchmark/Interface/A99RO/A99RO.swf'
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(build(watchmark))
    print(target)
