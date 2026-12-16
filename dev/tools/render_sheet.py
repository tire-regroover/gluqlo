from PIL import Image, ImageDraw, ImageFont

FONTS = [
    ("Chakra Petch Bold (current)", "ChakraPetch-Bold.ttf"),
    ("Oxanium", "Oxanium.ttf"),
    ("Exo 2", "Exo2.ttf"),
    ("Saira", "Saira.ttf"),
    ("Rajdhani Bold", "Rajdhani-Bold.ttf"),
    ("Orbitron", "Orbitron.ttf"),
]


def load(path, size):
    f = ImageFont.truetype(path, size, layout_engine=ImageFont.Layout.RAQM)
    try:
        names = [n.decode() if isinstance(n, bytes) else n for n in f.get_variation_names()]
        if "Bold" in names:
            f.set_variation_by_name("Bold")
    except Exception:
        pass
    return f


W, ROW_H = 1800, 170
label_font = ImageFont.truetype("ChakraPetch-Bold.ttf", 18)
img = Image.new("RGB", (W, ROW_H * len(FONTS) + 10), (16, 18, 28))
d = ImageDraw.Draw(img)
for i, (label, path) in enumerate(FONTS):
    y = i * ROW_H + 8
    d.text((20, y), label, fill=(150, 150, 165), font=label_font)
    d.text((20, y + 30), "Tuesday  December 16", fill=(220, 220, 230), font=load(path, 54))
    d.text((20, y + 100), "2026", fill=(240, 240, 250), font=load(path, 64))
img.save("/tmp/fontcand/sheet3.png")
print("saved", img.size)
