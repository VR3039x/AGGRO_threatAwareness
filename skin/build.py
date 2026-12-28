"""Build the external AGGRO AS2 symbol library with Python 3, no dependencies."""
from pathlib import Path
from struct import pack


def artwork(player):
    # Clockwise polygons, pixels relative to the center. Open silver or red with a core.
    ink = '101318'
    color = 'ff5045' if player else 'c8c8c4'
    wing = [(0,-12),(12,0),(0,12),(0,8),(7,0),(0,-8)]
    facets = [(0,-10),(10,0),(0,10),(0,8),(8,0),(0,-8)]
    parts = []
    for direction in (1,-1):
        for fill, points in [(ink,wing),(color,facets)]:
            parts.append((fill, [(x*direction,y*direction) for x,y in points]))
    if player:
        parts += [(ink,[(0,-6),(5,0),(0,6),(-5,0)]), (color,[(0,-4),(3,0),(0,4),(-3,0)])]
    return parts


def bits(n, width):
    assert -(1 << (width-1)) <= n < (1 << width)
    return format(n % (1 << width), f'0{width}b')


def padded(s):
    return int(s+'0'*(-len(s)%8),2).to_bytes((len(s)+7)//8,'big')


def rect(*bounds):
    return padded(bits(16,5)+''.join(bits(v*20,16) for v in bounds))


def tag(kind, data=b''):
    return pack('<H',kind*64+min(63,len(data))) + (pack('<I',len(data)) if len(data)>=63 else b'') + data


def shape(cid, color, points):
    # DefineShape3, one solid fill on the right, no line styles.
    points = [(round(x*20), round(y*20)) for x,y in points]
    x,y = points[0]
    records = '000101'+bits(11,5)+bits(x,11)+bits(y,11)+'1'
    for a,b in points[1:]+points[:1]:
        dx,dy = a-x,b-y
        assert -1024 <= dx < 1024 and -1024 <= dy < 1024
        records += '11'+bits(9,4)+'1'+bits(dx,11)+bits(dy,11)
        x,y = a,b
    return tag(32,pack('<H',cid)+rect(-16,16,-16,16)+b'\x01\x00'+bytes.fromhex(color)+
               b'\xff\x00\x10'+padded(records+'000000'))


def build(draw=artwork, names=('aggroOther','aggroPlayer'), width=1280):
    data = rect(0,width,0,720)+pack('<HH',24*256,1)
    exports = pack('<H',len(names))
    cid = 0
    for index, name in enumerate(names):
        commands = b''
        for depth,(color,points) in enumerate(draw(index),1):
            cid += 1
            data += shape(cid,color,points)
            commands += tag(26,pack('<BHHB',6,depth,cid,0))
        cid += 1
        data += tag(39,pack('<HH',cid,1)+commands+tag(1)+tag(0))
        exports += pack('<H',cid)+name.encode()+b'\0'
    data += tag(56,exports)+tag(1)+tag(0)
    return b'FWS\x07'+pack('<I',len(data)+8)+data


if __name__ == '__main__':
    target = Path(__file__).resolve().parents[1]/'data/Interface/A99RO/A99RO.swf'
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_bytes(build())
    print(target)