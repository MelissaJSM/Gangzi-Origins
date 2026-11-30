"""RSDKv5 SPR reader/writer for local compatibility investigation.

Format checked against RSDKModding/RetroED animationv5.hpp/cpp (commit in
research manifest). Keeps animation order, frame IDs, timing and hitboxes.
"""
import struct
from io import BytesIO

class Reader:
    def __init__(self,data):self.f=BytesIO(data)
    def read(self,fmt):
        fmt='<'+fmt;n=struct.calcsize(fmt);b=self.f.read(n)
        if len(b)!=n:raise ValueError('Truncated RSDK structure')
        v=struct.unpack(fmt,b);return v[0] if len(v)==1 else v
    def string(self):return self.f.read(self.read('B')).rstrip(b'\0').decode('latin1')

def load(data):
    r=Reader(data)
    if r.f.read(4)!=b'SPR\0':raise ValueError('Not a v5 animation')
    count=r.read('I');sheets=[r.string() for _ in range(r.read('B'))];boxes=[r.string() for _ in range(r.read('B'))];animations=[]
    for _ in range(r.read('H')):
        name=r.string();num,speed,loop,rotation=r.read('HhBB');frames=[]
        for _ in range(num):
            vals=r.read('BHHHHHHhh');frame=dict(zip(['sheet','duration','id','x','y','width','height','pivot_x','pivot_y'],vals))
            frame['hitboxes']=[list(r.read('hhhh')) for _ in boxes];frames.append(frame)
        animations.append({'name':name,'speed':speed,'loop':loop,'rotation':rotation,'frames':frames})
    assert count==sum(len(a['frames']) for a in animations)
    assert r.f.tell()==len(data),(r.f.tell(),len(data))
    return {'sheets':sheets,'hitbox_types':boxes,'frame_count':count,'animations':animations}

def dump(j):
    f=BytesIO();f.write(b'SPR\0')
    def w(fmt,*args):f.write(struct.pack('<'+fmt,*args))
    def s(text):
        b=text.encode('latin1')+b'\0';w('B',len(b));f.write(b)
    w('I',sum(len(a['frames']) for a in j['animations']));w('B',len(j['sheets']))
    for sheet in j['sheets']:s(sheet)
    w('B',len(j['hitbox_types']))
    for box in j['hitbox_types']:s(box)
    w('H',len(j['animations']))
    for a in j['animations']:
        s(a['name']);w('HhBB',len(a['frames']),a['speed'],a['loop'],a['rotation'])
        for fr in a['frames']:
            w('BHHHHHHhh',*[fr[k] for k in ['sheet','duration','id','x','y','width','height','pivot_x','pivot_y']])
            for box in fr['hitboxes']:w('hhhh',*box)
    return f.getvalue()
