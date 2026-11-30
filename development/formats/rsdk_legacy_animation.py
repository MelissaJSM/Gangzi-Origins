"""RSDKv3/v4 ANI byte format, checked against local RetroED Animationv4."""
import struct
from io import BytesIO
def load(raw):
 f=BytesIO(raw)
 def read(fmt):
  fmt='<'+fmt;b=f.read(struct.calcsize(fmt));v=struct.unpack(fmt,b);return v[0] if len(v)==1 else v
 def string():return f.read(read('B')).decode('latin1')
 sheets=[string() for _ in range(read('B'))];animations=[]
 for _ in range(read('B')):
  name=string();count,speed,loop,rotation=read('4B')
  frames=[dict(zip(['sheet','hitbox','x','y','width','height','pivot_x','pivot_y'],read('6B2b'))) for _ in range(count)]
  animations.append(dict(name=name,speed=speed,loop=loop,rotation=rotation,frames=frames))
 hitboxes=[list(read('32b')) for _ in range(read('B'))]
 assert f.tell()==len(raw),(f.tell(),len(raw))
 return dict(sheets=sheets,animations=animations,hitboxes=hitboxes)
def dump(data):
 out=BytesIO()
 def write(fmt,*v):out.write(struct.pack('<'+fmt,*v))
 def string(s):b=s.encode('latin1');write('B',len(b));out.write(b)
 write('B',len(data['sheets']))
 for s in data['sheets']:string(s)
 write('B',len(data['animations']))
 for a in data['animations']:
  string(a['name']);write('4B',len(a['frames']),a['speed'],a['loop'],a['rotation'])
  for f in a['frames']:write('6B2b',*(f[k] for k in ['sheet','hitbox','x','y','width','height','pivot_x','pivot_y']))
 write('B',len(data['hitboxes']))
 for hb in data['hitboxes']:write('32b',*hb)
 return out.getvalue()
