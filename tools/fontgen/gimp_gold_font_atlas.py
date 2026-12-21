#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
GIMP-3-Batchskript: stilisierter, goldener Font-Atlas aus einer TTF/OTF-Datei.

Aufruf (normalerweise ueber make_gold_atlas.sh):

  gimp -n -i -c --no-splash --batch-interpreter=python-fu-eval \
       -b 'exec(open(os.environ["ATLAS_SCRIPT"]).read())' --quit

Konfiguration komplett ueber Umgebungsvariablen (siehe README.md).
Alle Kommentare und Meldungen bewusst auf Deutsch.
"""

import glob
import json
import math
import os
import re
import shutil
import struct
import subprocess
import traceback

import gi

gi.require_version("Gimp", "3.0")
gi.require_version("Gegl", "0.4")
from gi.repository import Gimp, Gegl, Gio  # noqa: E402


# --------------------------------------------------------------------------- #
# Konfiguration                                                                #
# --------------------------------------------------------------------------- #

def env_str(name, default):
    return os.environ.get(name, default)


def env_int(name, default):
    try:
        return int(float(os.environ.get(name, default)))
    except (TypeError, ValueError):
        return default


def env_float(name, default):
    try:
        return float(os.environ.get(name, default))
    except (TypeError, ValueError):
        return default


def env_bool(name, default):
    val = os.environ.get(name)
    if val is None:
        return default
    return val.strip().lower() in ("1", "true", "ja", "yes", "on")


DEFAULT_CHARS = (
    "ABCDEFGHIJKLMNOPQRSTUVWXYZÄÖÜ"
    "abcdefghijklmnopqrstuvwxyzäöüß"
    "0123456789"
    "!?&.,:;-+()/'"
)

CFG = {
    "font": env_str("ATLAS_FONT", "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf"),
    "out": env_str("ATLAS_OUT", os.path.join(os.getcwd(), "gold_font_atlas.png")),
    "json": env_str("ATLAS_JSON", ""),
    "manifest": env_str("ATLAS_MANIFEST", ""),
    "sgl": env_bool("ATLAS_SGL", False),
    "chars": env_str("ATLAS_CHARS", DEFAULT_CHARS),
    "size": env_float("ATLAS_SIZE", 120),
    "cols": max(1, env_int("ATLAS_COLS", 10)),
    "cell_w": env_int("ATLAS_CELL_W", 0),
    "cell_h": env_int("ATLAS_CELL_H", 0),
    "margin": env_int("ATLAS_MARGIN", 16),
    "grid": env_bool("ATLAS_GRID", True),
    "grid_color": env_str("ATLAS_GRID_COLOR", "#38332C"),
    "bg": env_str("ATLAS_BG", "#1F1F1F"),
    "gold_light": env_str("ATLAS_GOLD_LIGHT", "#F6D98A"),
    "gold_dark": env_str("ATLAS_GOLD_DARK", "#6E3B12"),
    "outline": env_str("ATLAS_OUTLINE", "#2A1708"),
    "outline_px": env_int("ATLAS_OUTLINE_PX", 3),
    "bevel_px": env_int("ATLAS_BEVEL_PX", 3),
    "bevel_dark": env_str("ATLAS_BEVEL_DARK", "#5A310D"),
    "bevel_dark_opacity": env_float("ATLAS_BEVEL_DARK_OPACITY", 100),
    "bevel_light": env_str("ATLAS_BEVEL_LIGHT", "#FFF0B8"),
    "bevel_light_opacity": env_float("ATLAS_BEVEL_LIGHT_OPACITY", 85),
    "rim_px": env_int("ATLAS_RIM_PX", 2),
    "rim_color": env_str("ATLAS_RIM_COLOR", "#FFE9A8"),
    "rim_opacity": env_float("ATLAS_RIM_OPACITY", 35),
    "shadow": env_str("ATLAS_SHADOW", "#0B0704"),
    "shadow_opacity": env_float("ATLAS_SHADOW_OPACITY", 85),
    "shadow_dx": env_int("ATLAS_SHADOW_DX", 4),
    "shadow_dy": env_int("ATLAS_SHADOW_DY", 5),
    "shadow_blur": env_float("ATLAS_SHADOW_BLUR", 3),
}


def log(msg):
    print("[GoldAtlas] " + str(msg), flush=True)


# --------------------------------------------------------------------------- #
# Schrift ermitteln                                                            #
# --------------------------------------------------------------------------- #

def ttf_names_from_file(path):
    """Familie/Stil direkt aus der TTF-Namens-Tabelle lesen (ohne fontconfig)."""
    try:
        with open(path, "rb") as fh:
            data = fh.read()
        if data[:4] not in (b"\x00\x01\x00\x00", b"OTTO", b"true", b"ttcf"):
            return None, None, None
        num = struct.unpack_from(">H", data, 4)[0]
        offsets = {}
        for i in range(num):
            base = 12 + 16 * i
            tag = data[base:base + 4].decode("latin1")
            offsets[tag] = struct.unpack_from(">I", data, base + 8)[0]
        off = offsets.get("name")
        if off is None:
            return None, None, None
        _fmt, count, str_off = struct.unpack_from(">HHH", data, off)
        found = {}
        for i in range(count):
            rec = off + 6 + 12 * i
            _plat, _enc, _lang, nid, length, pos = struct.unpack_from(">HHHHHH", data, rec)
            if nid in (1, 2, 4):
                raw = data[off + str_off + pos: off + str_off + pos + length]
                try:
                    found[nid] = raw.decode("utf-16-be")
                except UnicodeDecodeError:
                    try:
                        found[nid] = raw.decode("latin1")
                    except UnicodeDecodeError:
                        pass
        return found.get(1), found.get(2), found.get(4)
    except Exception:
        return None, None, None


def font_identifiers(path):
    """Kandidaten fuer den GIMP-Schriftnamen aus der Datei bestimmen."""
    family = style = full = None
    try:
        out = subprocess.check_output(
            ["fc-scan", "--format", "%{family}\n%{style}\n%{fullname}\n", path],
            text=True, stderr=subprocess.DEVNULL, timeout=20,
        )
        parts = [p.strip() for p in out.splitlines()]
        family = parts[0].split(",")[0] if len(parts) > 0 and parts[0] else None
        style = parts[1].split(",")[0] if len(parts) > 1 and parts[1] else None
        full = parts[2].split(",")[0] if len(parts) > 2 and parts[2] else None
    except Exception:
        pass
    if not family:
        family, style, full = ttf_names_from_file(path)
    candidates = []
    for cand in (full, (family + " " + style) if family and style else None, family):
        if cand and cand not in candidates:
            candidates.append(cand)
    return candidates


def gimp_user_dir():
    """Konfigurationsverzeichnis der laufenden GIMP-Major-Version finden."""
    base = os.path.expanduser("~/.config/GIMP")
    dirs = []
    for d in glob.glob(os.path.join(base, "*")):
        name = os.path.basename(d)
        if os.path.isdir(d) and re.match(r"^\d+(\.\d+)?$", name):
            nums = tuple(int(x) for x in re.findall(r"\d+", name))
            dirs.append((nums, d))
    if dirs:
        return sorted(dirs)[-1][1]
    return os.path.join(base, "3.2")


def resolve_font(path):
    """Gimp.Font zu einer TTF-Datei finden, ggf. temporaer installieren."""
    if not os.path.isfile(path):
        raise FileNotFoundError("Schriftdatei nicht gefunden: " + path)
    candidates = font_identifiers(path)
    log("Schriftkandidaten: " + ", ".join(candidates))

    for cand in candidates:
        f = Gimp.Font.get_by_name(cand)
        if f is not None and f.is_valid():
            log("Schrift gefunden: " + f.get_name())
            return f, None

    # Nicht installiert: Kopie in das GIMP-Schriftverzeichnis legen.
    font_dir = os.path.join(gimp_user_dir(), "fonts")
    os.makedirs(font_dir, exist_ok=True)
    dest = os.path.join(font_dir, "atlas_tmp_" + os.path.basename(path))
    existed = os.path.exists(dest)
    shutil.copy2(path, dest)
    Gimp.fonts_refresh()

    chosen = None
    names = [f.get_name() for f in Gimp.fonts_get_list("")]
    for cand in candidates:
        for name in names:
            if name.lower() == cand.lower():
                chosen = Gimp.Font.get_by_name(name)
                break
        if chosen is not None:
            break
    if chosen is None and candidates:
        family = candidates[-1].lower()
        matches = [n for n in names if n.lower().startswith(family)]
        if matches:
            chosen = Gimp.Font.get_by_name(sorted(matches)[0])

    if chosen is None or not chosen.is_valid():
        if not existed and os.path.exists(dest):
            os.remove(dest)
        raise RuntimeError("Schrift konnte nicht in GIMP registriert werden: " + path)
    log("Schrift temporaer installiert: " + chosen.get_name())
    return chosen, (None if existed else dest)


# --------------------------------------------------------------------------- #
# Mal-Helfer                                                                   #
# --------------------------------------------------------------------------- #

def color(hexvalue):
    return Gimp.color_parse_hex(hexvalue)


def solid_layer(image, name, color_hex, opacity=100):
    """Ebene above derzeitiger Auswahl mit einer Farbe fuellen."""
    layer = Gimp.Layer.new(
        image, name, image.get_width(), image.get_height(),
        Gimp.ImageType.RGBA_IMAGE, opacity, Gimp.LayerMode.NORMAL,
    )
    image.insert_layer(layer, None, 0)
    Gimp.context_set_foreground(color(color_hex))
    layer.edit_fill(Gimp.FillType.FOREGROUND)
    return layer


def gradient_layer(image, name, light_hex, dark_hex, x2, y2):
    """Goldverlauf von oben links (hell) nach unten rechts (dunkel)."""
    layer = Gimp.Layer.new(
        image, name, image.get_width(), image.get_height(),
        Gimp.ImageType.RGBA_IMAGE, 100, Gimp.LayerMode.NORMAL,
    )
    image.insert_layer(layer, None, 0)
    Gimp.context_set_foreground(color(light_hex))
    Gimp.context_set_background(color(dark_hex))
    Gimp.context_set_gradient_fg_bg_rgb()
    Gimp.context_set_gradient_blend_color_space(Gimp.GradientBlendColorSpace.RGB_PERCEPTUAL)
    Gimp.context_set_gradient_repeat_mode(Gimp.RepeatMode.NONE)
    layer.edit_gradient_fill(
        Gimp.GradientType.LINEAR, 0.0, False, 1, 0.2, True,
        0.0, 0.0, float(x2), float(y2),
    )
    return layer


def select_glyph(image, glyph_layer, operation=Gimp.ChannelOps.REPLACE):
    image.select_item(operation, glyph_layer)
    return image.get_selection()


def inner_band(image, glyph_layer, dx, dy):
    """Auswahl der inneren Kante: Original minus verschobene Kopie."""
    sel = select_glyph(image, glyph_layer)
    sel.translate(image, dx, dy)
    sel.invert(image)
    select_glyph(image, glyph_layer, Gimp.ChannelOps.INTERSECT)


# --------------------------------------------------------------------------- #
# Eine Glyphe im Gold-Look rendern                                             #
# --------------------------------------------------------------------------- #

def render_glyph(ch, font, cfg, cell_w, cell_h):
    img = Gimp.Image.new(cell_w, cell_h, Gimp.ImageBaseType.RGB)

    # Transparente Basis, damit das Ergebnis als Ebene kopiert werden kann.
    base = Gimp.Layer.new(
        img, "Basis", cell_w, cell_h,
        Gimp.ImageType.RGBA_IMAGE, 100, Gimp.LayerMode.NORMAL,
    )
    img.insert_layer(base, None, 0)
    base.edit_fill(Gimp.FillType.TRANSPARENT)

    # Textlayer zentrieren und rasterisieren.
    tl = Gimp.TextLayer.new(img, ch, font, cfg["size"], Gimp.Unit.pixel())
    img.insert_layer(tl, None, 0)
    ox = (cell_w - tl.get_width()) // 2
    oy = (cell_h - tl.get_height()) // 2
    tl.set_offsets(ox, oy)
    tl.rasterize()

    # 1) weicher Schlagschatten, nach rechts/unten versetzt
    sel = select_glyph(img, tl)
    sel.translate(img, cfg["shadow_dx"], cfg["shadow_dy"])
    if cfg["shadow_blur"] > 0:
        sel.feather(img, cfg["shadow_blur"])
    solid_layer(img, "Schatten", cfg["shadow"], cfg["shadow_opacity"])

    # 2) dunkle Aussenkontur (Glietzerung der Glyphe)
    sel = select_glyph(img, tl)
    sel.grow(img, cfg["outline_px"])
    solid_layer(img, "Kontur", cfg["outline"])

    # 3) Goldflaeche mit diagonalem Metallverlauf
    select_glyph(img, tl)
    gradient_layer(img, "Gold", cfg["gold_light"], cfg["gold_dark"], cell_w, cell_h)

    # 4) Fase unten/rechts dunkel, oben/links hell
    b = cfg["bevel_px"]
    if b > 0:
        inner_band(img, tl, -b, -b)
        solid_layer(img, "Fase dunkel", cfg["bevel_dark"], cfg["bevel_dark_opacity"])
        inner_band(img, tl, b, b)
        solid_layer(img, "Fase hell", cfg["bevel_light"], cfg["bevel_light_opacity"])

    # 5) feine Innenkante als Streiflicht
    if cfg["rim_px"] > 0:
        sel = select_glyph(img, tl)
        sel.shrink(img, cfg["rim_px"])
        sel.invert(img)
        select_glyph(img, tl, Gimp.ChannelOps.INTERSECT)
        solid_layer(img, "Innenkante", cfg["rim_color"], cfg["rim_opacity"])

    merged = img.merge_visible_layers(Gimp.MergeType.CLIP_TO_IMAGE)
    merged.set_name("Glyph " + ch)
    img.get_selection().none(img)
    # Bild und Ebene bleiben bis zum Einfuegen in den Atlas erhalten.
    return img, merged, ox, oy


# --------------------------------------------------------------------------- #
# Hintergrund + Hilfsraster                                                    #
# --------------------------------------------------------------------------- #

def build_background(image, width, height, cfg, cell_w, cell_h):
    bg = Gimp.Layer.new(
        image, "Hintergrund", width, height,
        Gimp.ImageType.RGB_IMAGE, 100, Gimp.LayerMode.NORMAL,
    )
    image.insert_layer(bg, None, 0)
    Gimp.context_set_background(color(cfg["bg"]))
    bg.fill(Gimp.FillType.BACKGROUND)

    if not cfg["grid"]:
        return

    margin = cfg["margin"]
    xs = [margin + k * cell_w for k in range((width - 2 * margin) // cell_w + 1)]
    ys = [margin + k * cell_h for k in range((height - 2 * margin) // cell_h + 1)]
    for x in xs:
        image.select_rectangle(Gimp.ChannelOps.ADD, x, 0, 1, height)
    for y in ys:
        image.select_rectangle(Gimp.ChannelOps.ADD, 0, y, width, 1)
    # kleine Fadenkreuze an den Schnittpunkten
    for x in xs:
        for y in ys:
            image.select_rectangle(Gimp.ChannelOps.ADD, x - 3, y, 7, 1)
            image.select_rectangle(Gimp.ChannelOps.ADD, x, y - 3, 1, 7)
    solid_layer(image, "Raster", cfg["grid_color"])
    image.get_selection().none(image)


# --------------------------------------------------------------------------- #
# Hauptprogramm                                                                #
# --------------------------------------------------------------------------- #

def main():
    cfg = CFG
    font, temp_font = resolve_font(cfg["font"])

    chars = [c for c in cfg["chars"]]
    cols = cfg["cols"]
    rows = max(1, math.ceil(len(chars) / cols))
    size = cfg["size"]
    if cfg["sgl"]:
        # Fuer SGL-Schriften braucht jede Zelle genug Rand fuer Kontur,
        # Fase und Schlagschatten, damit beim spaeteren Zuschneiden nichts
        # in die Nachbarzelle hineinragt.
        pad = (max(0, cfg["outline_px"]) +
               max(abs(cfg["shadow_dx"]), abs(cfg["shadow_dy"])) +
               int(math.ceil(max(0.0, cfg["shadow_blur"]) * 3.0)) + 4)
        default_w = int(round(size * 1.15)) + 2 * pad
        default_h = int(round(size * 1.40)) + 2 * pad
        cell_w = cfg["cell_w"] or default_w
        cell_h = cfg["cell_h"] or default_h
    else:
        cell_w = cfg["cell_w"] or int(round(size * 1.15))
        cell_h = cfg["cell_h"] or int(round(size * 1.40))
    margin = cfg["margin"]
    width = cols * cell_w + 2 * margin
    height = rows * cell_h + 2 * margin

    log("Atlas: {} Spalten x {} Zeilen, {} x {} px".format(cols, rows, width, height))
    log("Zelle: {} x {} px, Schriftgroesse: {} px".format(cell_w, cell_h, int(size)))

    atlas = Gimp.Image.new(width, height, Gimp.ImageBaseType.RGB)
    if not cfg["sgl"]:
        build_background(atlas, width, height, cfg, cell_w, cell_h)

    records = []
    for i, ch in enumerate(chars):
        row, col = divmod(i, cols)
        cx = margin + col * cell_w
        cy = margin + row * cell_h
        if ch.isspace():
            # Leerzeichen haben keine sichtbare Glyphe; eine leere
            # Textauswahl wuerde in GIMP die ganze Zelle fuellen.
            gx = cx
            gy = cy
        else:
            cell_img, merged, ox, oy = render_glyph(ch, font, cfg, cell_w, cell_h)
            glyph = Gimp.Layer.new_from_drawable(merged, atlas)
            glyph.set_name("Glyph " + ch)
            # Die Zelle enthaelt den Glyphen bereits zentriert (ox/oy); die
            # Ebenenposition im Atlas darf daher nur die Zellecke sein.
            gx = cx + ox
            gy = cy + oy
            atlas.insert_layer(glyph, None, 0)
            glyph.set_offsets(cx, cy)
            cell_img.delete()
        records.append({
            "char": ch,
            "codepoint": "U+{:04X}".format(ord(ch)),
            "cell_x": cx,
            "cell_y": cy,
            "cell_width": cell_w,
            "cell_height": cell_h,
            "glyph_x": gx,
            "glyph_y": gy,
        })
        if (i + 1) % cols == 0 or i + 1 == len(chars):
            log("Glyphen: {}/{}".format(i + 1, len(chars)))

    out = os.path.abspath(cfg["out"])
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    if not Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, atlas, Gio.File.new_for_path(out), None):
        raise RuntimeError("PNG-Export fehlgeschlagen: " + out)
    log("PNG gespeichert: " + out)

    json_path = cfg["json"]
    if json_path and json_path.lower() not in ("none", "0", "false"):
        json_path = os.path.abspath(json_path)
        meta = {
            "font_file": os.path.abspath(cfg["font"]),
            "font_name": font.get_name(),
            "font_size_px": size,
            "atlas_width": width,
            "atlas_height": height,
            "cell_width": cell_w,
            "cell_height": cell_h,
            "columns": cols,
            "rows": rows,
            "glyph_count": len(records),
            "glyphs": records,
        }
        with open(json_path, "w", encoding="utf-8") as fh:
            json.dump(meta, fh, ensure_ascii=False, indent=2)
        log("Metadaten gespeichert: " + json_path)

    manifest_path = cfg["manifest"]
    if manifest_path:
        manifest_path = os.path.abspath(manifest_path)
        os.makedirs(os.path.dirname(manifest_path) or ".", exist_ok=True)
        lines = [
            "sglfont-atlas 1",
            "image {} {}".format(width, height),
            "size {}".format(size),
        ]
        for rec in records:
            lines.append(
                "glyph {} {} {} {} {} {} {}".format(
                    ord(rec["char"]),
                    rec["cell_x"], rec["cell_y"],
                    rec["cell_width"], rec["cell_height"],
                    rec["glyph_x"], rec["glyph_y"],
                ))
        with open(manifest_path, "w", encoding="utf-8") as fh:
            fh.write("\n".join(lines) + "\n")
        log("Manifest gespeichert: " + manifest_path)

    atlas.delete()

    if temp_font and os.path.exists(temp_font):
        os.remove(temp_font)
        Gimp.fonts_refresh()
        log("Temporaere Schriftkopie entfernt")

    log("Fertig.")


try:
    main()
except Exception:
    print("[GoldAtlas] FEHLER:\n" + traceback.format_exc(), flush=True)
    raise
