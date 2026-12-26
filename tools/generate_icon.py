"""Génère l'icône de Hors-champ (res/app.ico) et ses aperçus.

Dépendance de développement uniquement : Pillow + numpy.
Usage : python tools/generate_icon.py
"""

from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
RES = ROOT / "res"
DOCS = ROOT / "docs" / "captures"
S = 1024  # maître, redescendu aux tailles demandées


def vertical_gradient(size, top, bottom):
    arr = np.zeros((size, size, 4), dtype=np.uint8)
    t = np.linspace(0.0, 1.0, size, dtype=np.float32)[:, None, None]
    c0 = np.array(top[:3], dtype=np.float32)[None, None, :]
    c1 = np.array(bottom[:3], dtype=np.float32)[None, None, :]
    rgb = c0 * (1.0 - t) + c1 * t
    arr[:, :, :3] = np.repeat(rgb, size, axis=1).astype(np.uint8)
    arr[:, :, 3] = 255
    return Image.fromarray(arr, "RGBA")


def rounded_mask(size, box, radius):
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle(box, radius=radius, fill=255)
    return mask


def scaled(box):
    return tuple(int(round(v * S / 1024.0)) for v in box)


def rounded_rect_layer(size, box, radius, fill):
    layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    ImageDraw.Draw(layer).rounded_rectangle(box, radius=radius, fill=fill)
    return layer


def make_master():
    # Fond : carré aux coins très arrondis, bleu nuit profond.
    bg = vertical_gradient(S, (34, 43, 61, 255), (13, 17, 27, 255))
    bg_mask = rounded_mask(S, scaled((18, 18, 1006, 1006)), scaled((226,))[0])
    canvas = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    canvas.paste(bg, (0, 0), bg_mask)

    # Liseré supérieur très discret pour donner du relief.
    shine = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    shine_mask = rounded_mask(S, scaled((26, 26, 998, 998)), scaled((218,))[0])
    edge = Image.new("L", (S, S), 0)
    ImageDraw.Draw(edge).rounded_rectangle(scaled((30, 30, 994, 994)), radius=scaled((214,))[0],
                                           outline=255, width=max(2, scaled((8,))[0]))
    # On ne garde que la moitié haute du liseré.
    fade = Image.new("L", (S, S), 0)
    ImageDraw.Draw(fade).rectangle((0, 0, S, S // 2), fill=255)
    from PIL import ImageChops
    edge = ImageChops.multiply(edge, fade)
    edge = ImageChops.multiply(edge, shine_mask)
    shine.paste((160, 181, 220, 255), (0, 0), edge.point(lambda v: int(v * 0.35)))
    canvas = Image.alpha_composite(canvas, shine)

    # Calque avant : écran, puis fenêtre en évasion.
    fg = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    draw = ImageDraw.Draw(fg)

    # Écran : léger verre bleuté puis contour crème.
    screen_box = scaled((144, 296, 766, 784))
    glass = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(glass).rounded_rectangle(screen_box, radius=scaled((96,))[0],
                                            fill=(121, 159, 206, 36))
    fg = Image.alpha_composite(fg, glass)
    draw = ImageDraw.Draw(fg)
    draw.rounded_rectangle(screen_box, radius=scaled((96,))[0], outline=(246, 239, 229, 255),
                           width=scaled((58,))[0])

    # Découpe autour de la fenêtre pour créer une vraie respiration.
    tile_box = scaled((588, 128, 898, 406))
    clearance = scaled((30,))[0]
    cut_box = (tile_box[0] - clearance, tile_box[1] - clearance,
               tile_box[2] + clearance, tile_box[3] + clearance)
    draw.rounded_rectangle(cut_box, radius=scaled((102,))[0], fill=(0, 0, 0, 0))

    # Fenêtre : dégradé ambre, coins généreux.
    tile_mask_box = scaled((588, 128, 898, 406))
    tile_mask_radius = scaled((72,))[0]
    tile_mask = rounded_mask(S, tile_mask_box, tile_mask_radius)
    amber = vertical_gradient(S, (249, 190, 132, 255), (231, 138, 82, 255))
    fg.paste(amber, (0, 0), tile_mask)

    # Deux lignes intérieures discrètes : la fenêtre se lit comme une fenêtre.
    lines = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ld = ImageDraw.Draw(lines)
    ld.rounded_rectangle(scaled((646, 188, 802, 218)), radius=scaled((15,))[0],
                         fill=(255, 249, 239, 215))
    ld.rounded_rectangle(scaled((646, 250, 842, 272)), radius=scaled((11,))[0],
                         fill=(255, 249, 239, 105))
    fg = Image.alpha_composite(fg, lines)

    # La fenêtre doit rester au-dessus du vide découpé : on recompose.
    canvas = Image.alpha_composite(canvas, fg)
    return canvas


def main():
    DOCS.mkdir(parents=True, exist_ok=True)
    master = make_master()
    sizes = [(16, 16), (20, 20), (24, 24), (32, 32), (40, 40), (48, 48), (64, 64),
             (128, 128), (256, 256)]
    RES.mkdir(parents=True, exist_ok=True)
    master.save(RES / "app.ico", format="ICO", sizes=sizes)
    master.save(DOCS / "icone-hors-champ.png", format="PNG")
    for size in (16, 32, 48):
        master.resize((size, size), Image.Resampling.LANCZOS).save(
            DOCS / f"icone-{size}.png", format="PNG")
    print(f"Icone écrite : {RES / 'app.ico'} ({len(sizes)} tailles)")


if __name__ == "__main__":
    main()
