"""Fit Haedoong's two character poses to the game's indexed animal cels."""
from functools import lru_cache

import numpy as np
from PIL import Image

from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


DESIGN = ROOT / "assets/characters/haedoong"
SOURCE = DESIGN / "haedoong_source.png"
# Semantic colours keep the cap, the tail and the bow distinct in all three games.
COLOURS = [(0, 0, 0), (28, 30, 55), (61, 65, 89), (102, 111, 140),
           (165, 173, 194), (216, 225, 243), (255, 254, 252), (253, 205, 196),
           (250, 108, 111), (215, 52, 65), (132, 37, 55)]
LEGACY_INKS = (0, 1, 32, 47, 46, 45, 6, 10, 28, 12, 13)
S3_INKS = (0, 1, 31, 14, 13, 12, 16, 10, 18, 6, 7)


@lru_cache(maxsize=2)
def pose_source(air):
    with Image.open(SOURCE) as strip:
        strip = strip.convert("RGBA")
    half = strip.width // 2
    layer = strip.crop((half if air else 0, 0, strip.width if air else half, strip.height))
    alpha = layer.getchannel("A")
    bounds = alpha.point(lambda x: 255 if x >= 160 else 0).getbbox()
    assert bounds
    return layer.crop(bounds)


@lru_cache(maxsize=None)
def native_pose(air, width, height):
    """Sample the source clusters, then ink the facial features on the final grid."""
    sampled = np.asarray(pose_source(air).resize((width, height), Image.Resampling.BOX))
    colour = sampled[:, :, :3].astype(np.int32)
    distances = ((colour[:, :, None] - np.array(COLOURS[1:])) ** 2).sum(axis=3)
    pixels = (distances.argmin(axis=2) + 1).astype(np.uint8)
    solid = sampled[:, :, 3] >= 112
    pixels[~solid] = 0
    padded = np.pad(solid, 1)
    above, below = padded[:-2, 1:-1], padded[2:, 1:-1]
    left, right = padded[1:-1, :-2], padded[1:-1, 2:]
    edge = solid & ~(above & below & left & right)
    pixels[edge] = 2
    pixels[edge & ~below] = 1
    pixels[edge & ~above & (colour[:, :, 0] > 137)] = 3
    def point(x, y, ink):
        px, py = round(x * (width - 1)), round(y * (height - 1))
        if solid[py, px]:
            pixels[py, px] = ink

    if air:
        eyes = ((.36, .318), (.54, .274))
        cheeks = ((.24, .378), (.68, .304))
        mouth = (.47, .393)
        knot = (.58, .564)
        pads = ((.155, .513), (.733, .387))
        bow_tips = ((.36, .619), (.74, .513))
    else:
        eyes = ((.515, .342), (.737, .342))
        cheeks = ((.34, .414), (.855, .408))
        mouth = (.632, .424)
        knot = (.595, .633)
        pads = ((.339, .884), (.813, .882))
        bow_tips = ((.343, .598), (.764, .586))
    for x, y in cheeks:
        point(x, y, 7)
    for x, y in eyes:
        point(x, y, 1)
    point(*mouth, 1)
    if air and height >= 14:
        point(mouth[0], mouth[1] + .058, 8)
    for x, y in bow_tips:
        point(x, y, 8)
    point(*knot, 10)
    for x, y in pads:
        point(x, y, 3)
    return pixels


def positioned(source, rect, phase, inks):
    px, py, w, h, x, y = rect
    original = source[y:y+h, x:x+w]
    ys, xs = np.nonzero(original)
    if not len(ys):
        raise ValueError(f"Empty animal registration {rect}")
    bottom = int(ys.max())
    air = phase == 0
    height = min(18 if air else 16, bottom + 1)
    width = min(w, 16, round(height * (.86 if air else .98)))
    # A narrow waiting cel still uses a round head and a short, seated body.
    height = min(height, round(width * (1.17 if air else 1.07)))
    pose = np.asarray(inks, np.uint8)[native_pose(air, width, height)]
    center = min(max(-px, width // 2), w - (width - width // 2))
    left = center - width // 2
    top = bottom + 1 - height
    result = np.zeros((h, w), np.uint8)
    result[top:top+height, left:left+width] = pose
    assert np.nonzero(result)[0].max() == bottom
    return result


def preview():
    size = (16, 18)
    strip = Image.new("RGBA", (size[0] * 2 + 4, size[1]))
    for n, air in enumerate((False, True)):
        pixels = native_pose(air, 16, 18 if air else 16)
        rgba = np.zeros((*pixels.shape, 4), np.uint8)
        rgba[:, :, :3] = np.array(COLOURS, np.uint8)[pixels]
        rgba[:, :, 3] = np.where(pixels, 255, 0)
        strip.paste(Image.fromarray(rgba), (n * 20, 18 - pixels.shape[0]))
    strip.save(DESIGN / "haedoong_poses.png")
    strip.resize((288, 144), Image.Resampling.NEAREST).save(DESIGN / "haedoong_poses_8x.png")


if __name__ == "__main__":
    preview()
