#!/usr/bin/env python3
"""Génère les fonds d'écran du pack « Liquid Glass 27 » (jour et nuit).

Création originale : dégradés doux et formes de verre qui réfractent le fond,
avec reflet spéculaire sur le bord. Aucune image tierce n'est utilisée.

Nécessite : pip install pillow numpy
Usage :     python tools/generate-liquidglass.py
"""
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
WALL = ROOT / "livebuild/config/includes.chroot_after_packages/usr/share/wallpapers"
W, H = 2560, 1440

Y, X = np.mgrid[0:H, 0:W].astype(np.float32)


def hexrgb(h):
    h = h.lstrip("#")
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], np.float32) / 255.0


def background(base, blobs):
    """Fond : couleur de base + grandes taches de couleur gaussiennes."""
    img = np.ones((H, W, 3), np.float32) * hexrgb(base)
    for cx, cy, r, col, a in blobs:
        d2 = ((X - cx * W) ** 2 + (Y - cy * H) ** 2) / (r * W) ** 2
        w = (np.exp(-d2) * a)[..., None]
        img = img * (1 - w) + hexrgb(col) * w
    return img


def superellipse(cx, cy, rx, ry, n=4.0):
    """Distance signée approximative à une forme « squircle » (coins continus façon verre)."""
    dx = np.abs(X - cx) / rx
    dy = np.abs(Y - cy) / ry
    return (dx ** n + dy ** n) ** (1.0 / n) - 1.0


def glass(img, sdf, tint, light, strength=1.0):
    """Applique une lentille de verre : réfraction, flou, teinte, reflet et ombre.
    sdf : distance sans unité, -1 au centre, 0 sur le bord, > 0 dehors."""
    inside = np.clip(-sdf * 2.5, 0, 1)                   # 1 vers le centre, 0 au bord
    mask = np.clip(-sdf / 0.004, 0, 1)                   # bord anti-crénelé
    soft = np.clip(1 - np.abs(sdf) / 0.07, 0, 1)         # anneau du bord
    # réfraction : on échantillonne le fond déplacé vers le centre près des bords
    gy, gx = np.gradient(sdf)
    push = (1 - inside) ** 2 * 90 * strength
    sx = np.clip(X + gx / (np.hypot(gx, gy) + 1e-6) * push, 0, W - 1).astype(np.int32)
    sy = np.clip(Y + gy / (np.hypot(gx, gy) + 1e-6) * push, 0, H - 1).astype(np.int32)
    blurred = np.asarray(Image.fromarray((img * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(28)),
                         np.float32) / 255.0
    refr = blurred[sy, sx]
    k = 0.06 if light else 0.18
    refr = refr * (1 - k) + hexrgb(tint) * k + (0.015 if light else 0.03)
    # reflet spéculaire : bord haut-gauche lumineux, bord bas-droit plus discret
    lightdir = (-gx - gy) / (np.hypot(gx, gy) + 1e-6)
    rim = soft ** 3 * (0.55 + 0.45 * lightdir) * (0.55 if light else 0.75)
    out = refr + rim[..., None]
    # ombre portée douce sous le verre
    shadow = np.clip(1 - np.maximum(sdf, 0) / 0.25, 0, 1) ** 2 * (1 - mask)
    shadow = np.asarray(Image.fromarray((shadow * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(40)),
                        np.float32) / 255.0
    base = img * (1 - shadow[..., None] * (0.10 if light else 0.25))
    m = mask[..., None]
    return np.clip(base * (1 - m) + out * m, 0, 1)


def grain(img, amount=0.008):
    rng = np.random.default_rng(27)
    return np.clip(img + rng.normal(0, amount, img.shape).astype(np.float32), 0, 1)


def render(light):
    if light:
        img = background("#eef3ff", [
            (0.15, 0.20, 0.45, "#a5c8ff", 0.95), (0.85, 0.15, 0.40, "#ffc6e5", 0.85),
            (0.70, 0.85, 0.50, "#9ff0e6", 0.80), (0.25, 0.90, 0.35, "#c9b6ff", 0.85),
            (0.52, 0.48, 0.22, "#f4f0ff", 0.45)])
        tints = ["#ffffff", "#e6f0ff", "#fff0f8"]
    else:
        img = background("#05060f", [
            (0.18, 0.25, 0.40, "#1a4dff", 0.95), (0.85, 0.20, 0.38, "#9b30ff", 0.85),
            (0.72, 0.88, 0.45, "#00c2c7", 0.70), (0.25, 0.92, 0.30, "#ff2d75", 0.55),
            (0.50, 0.50, 0.30, "#0a0d24", 0.80)])
        tints = ["#9fb6ff", "#c79bff", "#7fe8e3"]
    # trois formes de verre : une grande capsule, un squircle, une bulle
    shapes = [
        (superellipse(W * 0.38, H * 0.52, W * 0.20, H * 0.16, 2.6), tints[0], 1.0),
        (superellipse(W * 0.70, H * 0.34, W * 0.11, W * 0.11, 4.5), tints[1], 0.9),
        (np.hypot(X - W * 0.63, Y - H * 0.75) / (W * 0.06) - 1.0, tints[2], 0.8),
    ]
    for sdf, tint, strength in shapes:
        img = glass(img, sdf, tint, light, strength)
    return grain(img)


def save(img, name, title):
    d = WALL / name / "contents"
    (d / "images").mkdir(parents=True, exist_ok=True)
    pil = Image.fromarray((img * 255).astype(np.uint8))
    pil.save(d / "images/2560x1440.png", optimize=True)
    pil.resize((400, 225), Image.LANCZOS).save(d / "screenshot.png", optimize=True)
    (WALL / name / "metadata.json").write_text(json.dumps({"KPlugin": {
        "Authors": [{"Name": "Nébula OS"}], "Id": name, "License": "CC-BY-SA-4.0", "Name": title}},
        ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("✓", name)


if __name__ == "__main__":
    save(render(True), "LiquidGlass", "Liquid Glass")
    save(render(False), "LiquidGlassDark", "Liquid Glass Nuit")
