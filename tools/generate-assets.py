#!/usr/bin/env python3
"""Génère toutes les images de Nébula OS (fonds d'écran, boot, login, installateur).

Nécessite seulement PyQt6 :  pip install PyQt6
Usage :  python tools/generate-assets.py
Les fichiers générés sont écrits directement dans l'arborescence live-build.
"""
import math
import random
import shutil
import sys
from pathlib import Path

from PyQt6.QtCore import QPointF, QRectF, Qt
from PyQt6.QtGui import (QBrush, QColor, QFont, QGuiApplication, QImage, QLinearGradient,
                         QPainter, QPainterPath, QPen, QRadialGradient)
from PyQt6.QtSvg import QSvgRenderer

ROOT = Path(__file__).resolve().parent.parent
ART = ROOT / "artwork"
IC = ROOT / "livebuild" / "config" / "includes.chroot_after_packages"
IB = ROOT / "livebuild" / "config" / "includes.binary"
STORE_ASSETS = ROOT / "store" / "assets"

VIOLET = QColor("#8b5cf6")
CYAN = QColor("#22d3ee")
PINK = QColor("#f472b6")
NIGHT = QColor("#070816")


def c(hexstr, alpha=255):
    col = QColor(hexstr)
    col.setAlpha(alpha)
    return col


def new_image(w, h, transparent=False):
    img = QImage(w, h, QImage.Format.Format_ARGB32_Premultiplied)
    img.fill(Qt.GlobalColor.transparent if transparent else NIGHT)
    return img


def painter(img):
    p = QPainter(img)
    p.setRenderHint(QPainter.RenderHint.Antialiasing)
    p.setRenderHint(QPainter.RenderHint.SmoothPixmapTransform)
    return p


def save(img, path, quality=-1):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    img.save(str(path), quality=quality)
    print("  ✓", path.relative_to(ROOT))


# ---------------------------------------------------------------- fond « nébuleuse »
def glow(p, x, y, r, col, alpha):
    g = QRadialGradient(QPointF(x, y), r)
    g.setColorAt(0.0, c(col, alpha))
    g.setColorAt(0.45, c(col, int(alpha * 0.35)))
    g.setColorAt(1.0, c(col, 0))
    p.setPen(Qt.PenStyle.NoPen)
    p.setBrush(QBrush(g))
    p.drawEllipse(QPointF(x, y), r, r)


def silk(p, w, h, base, amp, lines, colors, alpha, width, seed, f1=1.15, f2=2.3, spread=0.018):
    """Ruban soyeux : des centaines de fines courbes sinusoïdales décalées."""
    rnd = random.Random(seed)
    ph1, ph2 = rnd.uniform(0, 6.28), rnd.uniform(0, 6.28)
    grad = QLinearGradient(0, 0, w, 0)
    for i, col in enumerate(colors):
        grad.setColorAt(i / (len(colors) - 1), c(col, alpha))
    pen = QPen(QBrush(grad), width)
    pen.setCapStyle(Qt.PenCapStyle.RoundCap)
    p.setPen(pen)
    p.setBrush(Qt.BrushStyle.NoBrush)
    steps = 220
    for i in range(lines):
        t = i / lines
        path = QPainterPath()
        for s in range(steps + 1):
            x = -0.05 * w + (1.1 * w) * s / steps
            u = x / w
            env = 0.55 + 0.45 * math.sin(u * 3.1 + ph2 + t * 1.7)
            y = (base * h
                 + amp * h * math.sin(u * math.tau * f1 + ph1 + t * spread * 60) * env
                 + amp * h * 0.35 * math.sin(u * math.tau * f2 + ph2 - t * 2.2)
                 + (t - 0.5) * h * 0.09)
            if s == 0:
                path.moveTo(x, y)
            else:
                path.lineTo(x, y)
        p.drawPath(path)


def stars(p, w, h, seed, density=1.0):
    rnd = random.Random(seed)
    n = int(1500 * density * (w * h) / (3840 * 2160))
    s = w / 3840
    p.setPen(Qt.PenStyle.NoPen)
    for _ in range(n):
        x, y = rnd.uniform(0, w), rnd.uniform(0, h)
        r = rnd.choice([0.6, 0.8, 1.0, 1.0, 1.3, 1.7]) * s * 1.6
        a = rnd.randint(40, 210)
        col = rnd.choice(["#ffffff", "#ffffff", "#e0e7ff", "#cffafe", "#fae8ff"])
        p.setBrush(c(col, a))
        p.drawEllipse(QPointF(x, y), r, r)
    for _ in range(int(14 * density)):
        x, y = rnd.uniform(0, w), rnd.uniform(0, h * 0.7)
        glow(p, x, y, 22 * s * 1.6, "#e9d5ff", 90)
        p.setBrush(c("#ffffff", 240))
        p.drawEllipse(QPointF(x, y), 2.2 * s * 1.6, 2.2 * s * 1.6)


PALETTES = {
    "Nebula": {"name": "Nébula", "bg": ("#0b0b22", "#080919", "#04040c"),
               "glows": [(0.78, 0.18, 0.55, "#6d28d9", 105), (0.12, 0.85, 0.50, "#0e7490", 90),
                         (0.52, 0.62, 0.32, "#be185d", 55), (0.30, 0.25, 0.25, "#4338ca", 50)],
               "rib1": ["#06b6d4", "#8b5cf6", "#d946ef", "#f472b6"], "rib2": ["#a78bfa", "#22d3ee", "#a78bfa"]},
    "Aurora": {"name": "Aurore", "bg": ("#03141a", "#04101a", "#02070c"),
               "glows": [(0.70, 0.15, 0.55, "#0f766e", 110), (0.15, 0.80, 0.45, "#15803d", 80),
                         (0.50, 0.55, 0.30, "#0891b2", 70), (0.90, 0.70, 0.30, "#6d28d9", 45)],
               "rib1": ["#22c55e", "#14b8a6", "#22d3ee", "#a78bfa"], "rib2": ["#86efac", "#22d3ee", "#86efac"]},
    "Sakura": {"name": "Sakura", "bg": ("#1f0a1a", "#16081a", "#0b040c"),
               "glows": [(0.75, 0.20, 0.55, "#be185d", 110), (0.15, 0.85, 0.45, "#9d174d", 80),
                         (0.50, 0.55, 0.30, "#f472b6", 55), (0.30, 0.20, 0.25, "#7e22ce", 55)],
               "rib1": ["#f9a8d4", "#f472b6", "#fb7185", "#fdba74"], "rib2": ["#fbcfe8", "#f0abfc", "#fbcfe8"]},
    "Emerald": {"name": "Émeraude", "bg": ("#04150f", "#03110c", "#020806"),
                "glows": [(0.78, 0.20, 0.55, "#047857", 110), (0.12, 0.85, 0.45, "#065f46", 90),
                          (0.52, 0.62, 0.30, "#65a30d", 50), (0.30, 0.25, 0.25, "#0f766e", 60)],
                "rib1": ["#a3e635", "#34d399", "#10b981", "#2dd4bf"], "rib2": ["#6ee7b7", "#bef264", "#6ee7b7"]},
    "Solar": {"name": "Solaire", "bg": ("#1c0b05", "#140806", "#080303"),
              "glows": [(0.75, 0.25, 0.55, "#c2410c", 115), (0.15, 0.85, 0.45, "#9f1239", 85),
                        (0.50, 0.60, 0.30, "#f59e0b", 60), (0.30, 0.20, 0.25, "#7c2d12", 60)],
              "rib1": ["#fde047", "#f59e0b", "#f97316", "#f43f5e"], "rib2": ["#fed7aa", "#fb923c", "#fed7aa"]},
    "Abyss": {"name": "Abysse", "bg": ("#040b1f", "#030818", "#01030a"),
              "glows": [(0.78, 0.18, 0.55, "#1d4ed8", 110), (0.12, 0.85, 0.50, "#0e7490", 95),
                        (0.52, 0.62, 0.32, "#3730a3", 60), (0.30, 0.25, 0.25, "#0369a1", 60)],
              "rib1": ["#22d3ee", "#38bdf8", "#3b82f6", "#818cf8"], "rib2": ["#93c5fd", "#67e8f9", "#93c5fd"]},
    "Graphite": {"name": "Graphite", "bg": ("#0e0f12", "#0a0b0d", "#050506"),
                 "glows": [(0.78, 0.18, 0.55, "#334155", 110), (0.12, 0.85, 0.50, "#1e293b", 100),
                           (0.52, 0.62, 0.32, "#4c1d95", 40), (0.30, 0.25, 0.25, "#475569", 60)],
                 "rib1": ["#94a3b8", "#cbd5e1", "#e2e8f0", "#a78bfa"], "rib2": ["#64748b", "#cbd5e1", "#64748b"]},
    "NebulaLight": {"name": "Nébula clair", "light": True, "bg": ("#f5f3ff", "#ede9fe", "#e0f2fe"),
                    "glows": [(0.78, 0.18, 0.55, "#c4b5fd", 170), (0.12, 0.85, 0.50, "#a5f3fc", 160),
                              (0.52, 0.62, 0.32, "#fbcfe8", 150), (0.30, 0.25, 0.25, "#ddd6fe", 120)],
                    "rib1": ["#22d3ee", "#8b5cf6", "#d946ef", "#f472b6"], "rib2": ["#a78bfa", "#22d3ee", "#a78bfa"]},
}


def nebula_background(w, h, seed=7, ribbons=True, dim=0, palette="Nebula"):
    pal = PALETTES[palette]
    light = pal.get("light", False)
    img = new_image(w, h)
    p = painter(img)
    bg = QLinearGradient(0, 0, w * 0.3, h)
    for pos, col in zip((0.0, 0.5, 1.0), pal["bg"]):
        bg.setColorAt(pos, QColor(col))
    p.fillRect(0, 0, w, h, bg)

    p.setCompositionMode(QPainter.CompositionMode.CompositionMode_SourceOver if light
                         else QPainter.CompositionMode.CompositionMode_Plus)
    for (gx, gy, gr, col, a) in pal["glows"]:
        glow(p, w * gx, h * gy, w * gr, col, a)
    if ribbons:
        silk(p, w, h, 0.60, 0.11, 170, pal["rib1"], 30 if light else 17, 1.3 * w / 3840 * 1.6, seed)
        silk(p, w, h, 0.66, 0.07, 90, pal["rib2"], 22 if light else 12, 1.0 * w / 3840 * 1.6, seed + 3, f1=0.8, f2=1.9)
    p.setCompositionMode(QPainter.CompositionMode.CompositionMode_SourceOver)
    if not light:
        stars(p, w, h, seed)

    vig = QRadialGradient(QPointF(w / 2, h / 2), max(w, h) * 0.75)
    vig.setColorAt(0.55, c("#000000", 0))
    vig.setColorAt(1.0, c("#000000", 25 if light else 150))
    p.fillRect(0, 0, w, h, vig)
    if dim:
        p.fillRect(0, 0, w, h, c("#05050d", dim))
    p.end()
    return img


# ---------------------------------------------------------------- logo
def render_svg(svg_path, size):
    img = new_image(size, size, transparent=True)
    p = painter(img)
    QSvgRenderer(str(svg_path)).render(p, QRectF(0, 0, size, size))
    p.end()
    return img


def wordmark_logo(w, h, logo_size, text="nébula", text_px=None, color="#ece9ff"):
    img = new_image(w, h, transparent=True)
    p = painter(img)
    logo = render_svg(ART / "logo.svg", logo_size)
    p.drawImage(int((w - logo_size) / 2), 0, logo)
    f = QFont("Segoe UI"); f.setWeight(QFont.Weight.Light)
    f.setPixelSize(text_px or int(logo_size * 0.30))
    f.setLetterSpacing(QFont.SpacingType.PercentageSpacing, 112)
    p.setFont(f)
    p.setPen(QColor(color))
    p.drawText(QRectF(0, logo_size + 6, w, h - logo_size - 6), Qt.AlignmentFlag.AlignHCenter | Qt.AlignmentFlag.AlignTop, text)
    p.end()
    return img


def rounded_rect_image(w, h, r, fill, border=None, bw=2):
    img = new_image(w, h, transparent=True)
    p = painter(img)
    p.setBrush(fill)
    p.setPen(QPen(border, bw) if border else Qt.PenStyle.NoPen)
    p.drawRoundedRect(QRectF(bw / 2, bw / 2, w - bw, h - bw), r, r)
    p.end()
    return img


def main():
    app = QGuiApplication.instance() or QGuiApplication(sys.argv)  # noqa: F841 (garder une référence)
    print("Nébula OS — génération des images")

    # Icônes
    for name in ("logo", "store"):
        target = "nebula-logo" if name == "logo" else "nebula-store"
        dst = IC / f"usr/share/icons/hicolor/scalable/apps/{target}.svg"
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(ART / f"{name}.svg", dst)
        for s in (48, 128, 256):
            save(render_svg(ART / f"{name}.svg", s), IC / f"usr/share/icons/hicolor/{s}x{s}/apps/{target}.png")
    STORE_ASSETS.mkdir(parents=True, exist_ok=True)
    shutil.copy(ART / "logo.svg", STORE_ASSETS / "logo.svg")
    shutil.copy(ART / "store.svg", STORE_ASSETS / "store.svg")
    save(render_svg(ART / "logo.svg", 512), IC / "usr/share/nebula/logo.png")

    # Fonds d'écran
    wp = IC / "usr/share/wallpapers/Nebula/contents/images"
    big = nebula_background(3840, 2160)
    save(big, wp / "3840x2160.png")
    for (w, h) in ((2560, 1440), (1920, 1080), (1920, 1200), (1366, 768)):
        save(big.scaled(w, h, Qt.AspectRatioMode.KeepAspectRatioByExpanding, Qt.TransformationMode.SmoothTransformation)
             .copy(0, 0, w, h), wp / f"{w}x{h}.png")
    save(big.scaled(400, 225, transformMode=Qt.TransformationMode.SmoothTransformation),
         IC / "usr/share/wallpapers/Nebula/contents/screenshot.png")
    (IC / "usr/share/wallpapers/Nebula/metadata.json").write_text(
        '{\n  "KPlugin": {\n    "Authors": [{"Name": "Nébula OS"}],\n    "Id": "Nebula",\n'
        '    "License": "CC-BY-SA-4.0",\n    "Name": "Nébula"\n  }\n}\n', encoding="utf-8")
    # Variantes de couleurs (thèmes complets du centre de personnalisation)
    for key, pal in PALETTES.items():
        if key == "Nebula":
            continue
        img = nebula_background(2560, 1440, seed=7 + len(key), palette=key)
        save(img, IC / f"usr/share/wallpapers/{key}/contents/images/2560x1440.png")
        save(img.scaled(400, 225, transformMode=Qt.TransformationMode.SmoothTransformation),
             IC / f"usr/share/wallpapers/{key}/contents/screenshot.png")
        (IC / f"usr/share/wallpapers/{key}/metadata.json").write_text(
            '{\n  "KPlugin": {\n    "Authors": [{"Name": "Nébula OS"}],\n    "Id": "%s",\n'
            '    "License": "CC-BY-SA-4.0",\n    "Name": "%s"\n  }\n}\n' % (key, pal["name"]), encoding="utf-8")
    # Fond de secours du store (verre dépoli) si aucun fond d'écran n'est trouvé
    save(big.scaled(960, 540, transformMode=Qt.TransformationMode.SmoothTransformation),
         STORE_ASSETS / "wallpaper.jpg", quality=88)

    calm = nebula_background(3840, 2160, seed=21, ribbons=False)
    save(calm.scaled(2560, 1440, transformMode=Qt.TransformationMode.SmoothTransformation),
         IC / "usr/share/wallpapers/NebulaCalm/contents/images/2560x1440.png")
    (IC / "usr/share/wallpapers/NebulaCalm/metadata.json").write_text(
        '{\n  "KPlugin": {\n    "Authors": [{"Name": "Nébula OS"}],\n    "Id": "NebulaCalm",\n'
        '    "License": "CC-BY-SA-4.0",\n    "Name": "Nébula — Calme"\n  }\n}\n', encoding="utf-8")

    # Écran de connexion (SDDM)
    save(big.scaled(2560, 1440, transformMode=Qt.TransformationMode.SmoothTransformation),
         IC / "usr/share/sddm/themes/nebula/background.jpg", quality=92)
    save(render_svg(ART / "logo.svg", 160), IC / "usr/share/sddm/themes/nebula/logo.png")

    # Look-and-feel Plasma
    lnf = IC / "usr/share/plasma/look-and-feel/org.nebula.desktop/contents"
    save(big.scaled(1920, 1080, transformMode=Qt.TransformationMode.SmoothTransformation),
         lnf / "previews/fullscreenpreview.jpg", quality=90)
    save(big.scaled(400, 225, transformMode=Qt.TransformationMode.SmoothTransformation), lnf / "previews/preview.png")
    save(wordmark_logo(360, 330, 240), lnf / "splash/images/logo.png")

    # Plymouth
    ply = IC / "usr/share/plymouth/themes/nebula"
    save(wordmark_logo(360, 330, 240), ply / "logo.png")
    save(rounded_rect_image(14, 14, 7, c("#c4b5fd")), ply / "dot.png")
    save(rounded_rect_image(320, 48, 24, c("#ffffff", 26), c("#a78bfa", 160)), ply / "entry.png")
    save(rounded_rect_image(10, 10, 5, c("#ffffff")), ply / "bullet.png")

    # GRUB (système installé)
    grub = IC / "boot/grub/themes/nebula"
    save(nebula_background(1920, 1080, ribbons=True, dim=70), grub / "background.png")
    save(render_svg(ART / "logo.svg", 120), grub / "logo.png")
    sel = rounded_rect_image(48, 48, 14, c("#8b5cf6", 90), c("#a78bfa", 200), 2)
    tiles = {"nw": (0, 0, 16, 16), "n": (16, 0, 16, 16), "ne": (32, 0, 16, 16),
             "w": (0, 16, 16, 16), "c": (16, 16, 16, 16), "e": (32, 16, 16, 16),
             "sw": (0, 32, 16, 16), "s": (16, 32, 16, 16), "se": (32, 32, 16, 16)}
    for k, (x, y, w, h) in tiles.items():
        save(sel.copy(x, y, w, h), grub / f"select_{k}.png")
    term = rounded_rect_image(48, 48, 14, c("#0b0b22", 230), c("#8b5cf6", 120), 2)
    for k, (x, y, w, h) in tiles.items():
        save(term.copy(x, y, w, h), grub / f"terminal_box_{k}.png")

    # Menu de démarrage du live (ISO)
    for (w, h, name) in ((1920, 1080, "splash-1920.png"), (800, 600, "splash-800.png"), (640, 480, "splash-640.png")):
        img = nebula_background(w, h, ribbons=True, dim=90)
        p = painter(img)
        size = int(h * 0.16)
        p.drawImage(int((w - size) / 2), int(h * 0.10), render_svg(ART / "logo.svg", size))
        f = QFont("Segoe UI"); f.setWeight(QFont.Weight.Light)
        f.setPixelSize(int(h * 0.045))
        f.setLetterSpacing(QFont.SpacingType.PercentageSpacing, 115)
        p.setFont(f)
        p.setPen(QColor("#ece9ff"))
        p.drawText(QRectF(0, h * 0.10 + size + 6, w, h * 0.08), Qt.AlignmentFlag.AlignHCenter, "Nébula OS")
        p.end()
        save(img, IB / "boot/nebula" / name)

    # Installateur (Calamares)
    cal = IC / "etc/calamares/branding/nebula"
    save(render_svg(ART / "logo.svg", 256), cal / "logo.png")
    welcome = nebula_background(1200, 520, seed=11)
    p = painter(welcome)
    p.drawImage(int(600 - 110), 70, render_svg(ART / "logo.svg", 220))
    f = QFont("Segoe UI"); f.setWeight(QFont.Weight.Light)
    f.setPixelSize(64)
    f.setLetterSpacing(QFont.SpacingType.PercentageSpacing, 112)
    p.setFont(f)
    p.setPen(QColor("#ffffff"))
    p.drawText(QRectF(0, 310, 1200, 90), Qt.AlignmentFlag.AlignHCenter, "Nébula OS")
    p.end()
    save(welcome, cal / "welcome.png")
    save(nebula_background(1200, 700, seed=5, dim=40), cal / "slide-bg.png")

    print("Terminé.")


if __name__ == "__main__":
    main()
