"""Encode/validate the global-palette header accepted by Origins 2.0.2.2667.

Its native ImageGIF::Load tests the packed header byte for EXACTLY 0xf7 before
reading 256 RGB entries (RVA 0xf0dc5). Pillow normally emits 0x87. Both describe
256 entries; changing the color-resolution hint does not change pixels/colors.
"""
from io import BytesIO
from PIL import Image

def normalize(data: bytes) -> bytes:
    assert data[:6] in [b'GIF87a',b'GIF89a'] and (data[10]&0x87)==0x87
    before=Image.open(BytesIO(data));pixels=before.tobytes();palette=before.getpalette()
    assert before.mode=='P' and len(palette)==768 and getattr(before,'n_frames',1)==1
    out=data[:10]+bytes([0xf7])+data[11:]
    after=Image.open(BytesIO(out))
    assert after.size==before.size and after.tobytes()==pixels and after.getpalette()==palette
    return out


def indexed_bytes(array, colors, source):
    """Encode an edited indexed sheet with the source sheet's transparency."""
    frame = Image.frombytes("P", source.size, array.tobytes())
    frame.putpalette(colors.tobytes())
    out = BytesIO()
    flags = {"transparency": source.info["transparency"]} if "transparency" in source.info else {}
    frame.save(out, format="GIF", optimize=False, **flags)
    data = normalize(out.getvalue())
    with Image.open(BytesIO(data)) as test:
        assert test.size == source.size and test.tobytes() == frame.tobytes()
        assert bytes(test.getpalette()) == colors.tobytes()
        assert test.info.get("transparency") == source.info.get("transparency")
    return data
