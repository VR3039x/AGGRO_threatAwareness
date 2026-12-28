"""Build optional, mutually exclusive MO2 overlays outside the default mod."""
from argparse import ArgumentParser
from math import cos, radians, sin
from pathlib import Path

from build import build


def polar(radius, angles):
    return [(radius*sin(radians(a)), -radius*cos(radians(a))) for a in angles]


def quadrants(player, stage=1):
    angles = range(0, 73, 12)  # Six edges per arc, matching Native.
    arc = polar(11.25, angles) + polar(8.75, reversed(angles))
    half = range(0, 181, 12)
    rim = polar(12.2, half) + polar(7.8, reversed(half))
    return segmented(player, rim, arc, stage)


def faceted(player, stage=1):
    rim = [(0,-12),(12,0),(0,12),(0,6.5),(6.5,0),(0,-6.5)]
    facet = [(-4,-6.5),(0,-10.5),(4,-6.5),(2.5,-5),(0,-7.5),(-2.5,-5)]
    return segmented(player, rim, facet, stage)


def segmented(player, rim, segment, stage):
    if not isinstance(stage, int) or not 1 <= stage <= 4:
        raise ValueError('Expected 1 to 4 illuminated segments')
    ink = '101318'
    parts = [(ink,rim), (ink,[(-x,-y) for x,y in rim])]
    active = 'ff5045' if player else ('c8c8c4','ffc15a','ff9b53','ff764c')[stage-1]
    for i in range(4):
        color = active if player or i < stage else '55595e'
        parts.append((color,segment))
        segment = [(-y,x) for x,y in segment]
    if player:
        for radius, color in [(4.6,ink),(3.4,'ff5045')]:
            parts.append((color,polar(radius,range(0,360,30))))
    return parts


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    root = parser.parse_args().output
    for name, draw in [('Quadrants',quadrants), ('Faceted Diamond',faceted)]:
        target = root/name/'Interface/A99RO/A99RO.swf'
        target.parent.mkdir(parents=True,exist_ok=True)
        target.write_bytes(build(draw))
        print(target)