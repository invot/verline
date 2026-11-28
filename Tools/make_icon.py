"""Regenerate the verline icon set from the geometry in Assets/icon.svg.

The SVG is the vector master. This draws the same geometry at 1024 px with the
family's thick ring and soft glow, then writes the 256 px copy and the Windows
.ico. Requires Pillow.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
SIZE = 1024
SUPERSAMPLE = 4
CANVAS = SIZE * SUPERSAMPLE
PINK = (255, 111, 174)
DARK = (38, 38, 42)
UNIT = CANVAS / 30.0


def turn(values):
    """90 degrees counter-clockwise in the 30-unit icon space."""
    return [(y, 30.0 - x) for x, y in values]


def points(values):
    return [(x * UNIT, y * UNIT) for x, y in values]


def stroke(draw, values, colour, width=1.8):
    pts = points(values)
    pixels = max(1, int(round(width * UNIT)))
    draw.line(pts, fill=colour, width=pixels, joint="curve")
    radius = pixels / 2.0
    for x, y in pts:
        draw.ellipse([x - radius, y - radius, x + radius, y + radius], fill=colour)


canvas = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))

# Soft outer glow, like the other family icons.
glow = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
glow_draw = ImageDraw.Draw(glow)
margin = 0.004 * CANVAS
radius = 0.225 * CANVAS
glow_draw.rounded_rectangle(
    [margin, margin, CANVAS - margin, CANVAS - margin],
    radius=radius,
    outline=PINK + (150,),
    width=int(0.075 * CANVAS),
)
canvas = Image.alpha_composite(canvas, glow.filter(ImageFilter.GaussianBlur(0.02 * CANVAS)))

draw = ImageDraw.Draw(canvas)
draw.rounded_rectangle([margin, margin, CANVAS - margin, CANVAS - margin], radius=radius, fill=DARK)
draw.rounded_rectangle(
    [margin, margin, CANVAS - margin, CANVAS - margin],
    radius=radius,
    outline=PINK + (255,),
    width=int(0.030 * CANVAS),
)

# Source transient across the top, three fading echoes nested into a V.
for values, alpha in (
    (turn([(22.2, 8.6), (22.2, 21.4)]), 255),
    (turn([(19.4, 10.2), (16.0, 15.0), (19.4, 19.8)]), 242),
    (turn([(15.2, 11.2), (12.5, 15.0), (15.2, 18.8)]), 173),
    (turn([(11.4, 12.3), (9.4, 15.0), (11.4, 17.7)]), 107),
):
    layer = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
    stroke(ImageDraw.Draw(layer), values, PINK + (alpha,))
    canvas = Image.alpha_composite(canvas, layer)

icon = canvas.resize((SIZE, SIZE), Image.Resampling.LANCZOS)
icon.save(ROOT / "Assets/icon-1024.png")
icon.resize((256, 256), Image.Resampling.LANCZOS).save(ROOT / "Assets/icon-256.png")
icon.save(
    ROOT / "Source/platform/app.ico",
    sizes=[(16, 16), (20, 20), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
)
print("Wrote Assets/icon-1024.png, Assets/icon-256.png and Source/platform/app.ico")
