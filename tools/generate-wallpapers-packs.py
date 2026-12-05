#!/usr/bin/env python3
"""Génère les fonds d'écran des packs Rétro, Lagon, Sylve, Dune et Encre (créations originales).

Nécessite : pip install pillow numpy
Usage :     python tools/generate-wallpapers-packs.py
"""
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
WALL = ROOT / "livebuild/config/includes.chroot_after_packages/usr/share/wallpapers"
W, H = 2560, 1440
Y, X = np.mgrid[0:H, 0:W].astype(np.float32)
U, V = X / W, Y / H  # coordonnées 0..1


def rgb(h):
    h = h.lstrip("#")
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], np.float32) / 255.0


def vgrad(stops):
    """Dégradé vertical : liste de (position 0..1, couleur)."""
    img = np.zeros((H, W, 3), np.float32)
    for (p0, c0), (p1, c1) in zip(stops, stops[1:]):
        t = np.clip((V - p0) / max(p1 - p0, 1e-6), 0, 1)[..., None]
        m = ((V >= p0) & (V <= p1))[..., None]
        img = np.where(m, rgb(c0) * (1 - t) + rgb(c1) * t, img)
    return img


def over(img, mask, color, alpha=1.0):
    m = np.clip(mask, 0, 1)[..., None] * alpha
    return img * (1 - m) + (rgb(color) if isinstance(color, str) else color) * m


def soft(mask, radius):
    pil = Image.fromarray((np.clip(mask, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius))
    return np.asarray(pil, np.float32) / 255.0


def ridge(base, amp, freqs, seed):
    """Ligne d'horizon ondulée (somme de sinus) en fraction de hauteur."""
    rng = np.random.default_rng(seed)
    y = np.full(W, base, np.float32)
    for f in freqs:
        y += amp / f * np.sin(np.arange(W) / W * 2 * math.pi * f + rng.uniform(0, 6.28)).astype(np.float32)
    return y


def below(line):
    return (V >= line[None, :]).astype(np.float32)


def grain(img, a=0.01, seed=1):
    return np.clip(img + np.random.default_rng(seed).normal(0, a, img.shape).astype(np.float32), 0, 1)


def retro():
    img = vgrad([(0, "#0b0221"), (0.35, "#2b0b4f"), (0.58, "#a4277a"), (0.62, "#1a0533"), (1, "#05010f")])
    # soleil à bandes
    cx, cy, r = 0.5, 0.50, 0.17
    d = np.hypot((U - cx) * W / H, V - cy)
    sun = (d < r).astype(np.float32) * (V < 0.6)
    stripes = (np.sin((V - 0.40) * 140) > -0.2) | (V < 0.46)
    sg = np.clip((V - (cy - r)) / (2 * r), 0, 1)[..., None]
    suncol = rgb("#ffd166") * (1 - sg) + rgb("#ff2e88") * sg
    img = over(img, soft((d < r + 0.04) * (V < 0.6), 60), "#ff3d9a", 0.45)
    img = img * (1 - (sun * stripes)[..., None]) + suncol * (sun * stripes)[..., None]
    # sol en grille perspective
    floor = V > 0.6
    z = 1.0 / np.maximum(V - 0.6, 1e-3)
    gx = np.abs(((U - 0.5) * z * 0.9) % 1 - 0.5)
    gz = np.abs((z * 0.12) % 1 - 0.5)
    line = ((gx > 0.47) | (gz > 0.46)) & floor
    img = over(img, soft(line.astype(np.float32), 1.2), "#ff4fd8", 0.9)
    img = over(img, soft(line.astype(np.float32), 8), "#ff4fd8", 0.35)
    # montagnes
    m = below(ridge(0.585, 0.05, [3, 7, 13], 4)) * (V < 0.6)
    img = over(img, m, "#14052b", 0.95)
    return grain(img, 0.012, 2)


def lagon():
    img = vgrad([(0, "#03121f"), (0.45, "#063d55"), (1, "#0aa5a0")])
    for i, (base, col, a) in enumerate([(0.42, "#0b5d73", .55), (0.55, "#0e7c86", .6), (0.68, "#13a39b", .65),
                                        (0.80, "#2cc5b2", .7), (0.90, "#7ee8d6", .55)]):
        y = ridge(base, 0.03, [2, 5, 11], 10 + i)
        mask = soft(below(y), 6)
        img = over(img, mask, col, a)
        crest = soft(np.exp(-((V - y[None, :]) * H / 3) ** 2), 2)
        img = over(img, crest, "#d9fff7", 0.25)
    glow = np.exp(-(((U - 0.7) / 0.25) ** 2 + ((V - 0.15) / 0.2) ** 2))
    img = over(img, glow, "#bdfcff", 0.25)
    return grain(img, 0.008, 3)


def sylve():
    img = vgrad([(0, "#0d1f17"), (0.5, "#2f5b43"), (0.75, "#a9c7a0"), (1, "#e7efe0")])
    img = over(img, np.exp(-(((U - 0.32) / 0.18) ** 2 + ((V - 0.38) / 0.16) ** 2)), "#f6f2d4", 0.55)
    layers = [(0.48, "#5d8a6c", 0.04), (0.58, "#3f6b50", 0.05), (0.68, "#284d39", 0.05), (0.80, "#163325", 0.06),
              (0.92, "#0a1d14", 0.05)]
    for i, (base, col, amp) in enumerate(layers):
        y = ridge(base, amp, [2, 6, 17, 41], 20 + i)
        img = over(img, soft(below(y), 1.5), col, 1.0)
        mist = np.clip(1 - np.abs(V - y[None, :] - 0.02) / 0.05, 0, 1)
        img = over(img, soft(mist, 20), "#dfeadb", 0.18)
    return grain(img, 0.01, 4)


def dune():
    img = vgrad([(0, "#f7d9b0"), (0.45, "#f3b98a"), (1, "#c96f4a")])
    img = over(img, np.exp(-(((U - 0.75) / 0.12) ** 2 + ((V - 0.22) / 0.12) ** 2)), "#fff6e2", 0.8)
    for i, (base, col) in enumerate([(0.52, "#e9a273"), (0.64, "#d98a5c"), (0.76, "#c27148"), (0.88, "#9e5536")]):
        y = ridge(base, 0.06, [1.5, 3, 7], 30 + i)
        mask = below(y)
        shade = np.clip((V - y[None, :]) * 6, 0, 1)
        layer = rgb(col) * (1 - 0.25 * shade[..., None])
        img = img * (1 - mask[..., None]) + layer * mask[..., None]
        img = over(img, soft(np.exp(-((V - y[None, :]) * H / 2.5) ** 2), 1), "#ffe3c4", 0.45)
    return grain(img, 0.012, 5)


def encre():
    img = vgrad([(0, "#0b0b0d"), (1, "#18181c")])
    lines = np.zeros((H, W), np.float32)
    for k in range(46):
        y = 0.18 + k * 0.014 + 0.08 * np.sin(U * 5.0 + k * 0.17) * np.exp(-((U - 0.55) / 0.35) ** 2)
        lines = np.maximum(lines, np.exp(-((V - y) * H / 1.3) ** 2) * (0.35 + 0.65 * math.sin(k / 46 * math.pi)))
    img = over(img, soft(lines, 0.6), "#e9e9ee", 0.85)
    return grain(img, 0.01, 6)


def save(img, name, title):
    d = WALL / name / "contents"
    (d / "images").mkdir(parents=True, exist_ok=True)
    pil = Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8))
    pil.save(d / "images/2560x1440.png", optimize=True)
    pil.resize((400, 225), Image.LANCZOS).save(d / "screenshot.png", optimize=True)
    (WALL / name / "metadata.json").write_text(json.dumps({"KPlugin": {
        "Authors": [{"Name": "Nébula OS"}], "Id": name, "License": "CC-BY-SA-4.0", "Name": title}},
        ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("✓", name)


if __name__ == "__main__":
    save(retro(), "Retro", "Rétro")
    save(lagon(), "Lagon", "Lagon")
    save(sylve(), "Sylve", "Sylve")
    save(dune(), "Dune", "Dune")
    save(encre(), "Encre", "Encre")
