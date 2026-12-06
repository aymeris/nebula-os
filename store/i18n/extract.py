#!/usr/bin/env python3
"""Liste les phrases françaises de Nébula Store qui n'ont pas encore de traduction anglaise.

  python3 store/i18n/extract.py            → phrases manquantes (une par ligne, en JSON)
  python3 store/i18n/extract.py --stats    → nombre de phrases traduites / manquantes par fichier
  python3 store/i18n/extract.py --merge f  → ajoute les traductions du fichier JSON f à en.json (triées)
  python3 store/i18n/extract.py --prune    → retire de en.json les phrases qui n'existent plus dans le code

Le dictionnaire en.json associe la phrase française exacte (telle qu'à l'exécution) à sa traduction.
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'src')
DICT = os.path.join(HERE, 'en.json')
# Fichiers de l'interface graphique (les outils en ligne de commande ont leurs propres messages)
SKIP = {'nebulahelper.cpp', 'nebulacli.cpp', 'nebulasystem.cpp', 'perfhelper.cpp', 'perfcli.cpp', 'deploy.cpp',
        'i18n.cpp', 'icons.cpp', 'daylight.cpp'}
ORDER = ['mainwindow.cpp', 'widgets.cpp', 'fx.cpp', 'pages.cpp', 'data.cpp', 'backend.cpp', 'library.cpp',
         'customize.cpp', 'desktop.cpp', 'theme.cpp', 'perf.cpp', 'perfcore.cpp', 'hud.cpp', 'quicksettings.cpp',
         'welcome.cpp', 'migration.cpp', 'deploydialog.cpp', 'settingsindex.cpp', 'main.cpp']

NOT_TEXT = {'!<arch>\ndebian-binary', 'Nebula', 'Fusion', 'Inter'}

LIT = re.compile(r'(?<![A-Za-z0-9_])(?:u8)?"((?:[^"\\\n]|\\.)*)"')
ESC = {'n': '\n', 't': '\t', '"': '"', '\\': '\\', "'": "'", '0': '\0'}


def unescape(s):
    return re.sub(r'\\(.)', lambda m: ESC.get(m.group(1), m.group(1)), s)


def literals(code):
    """Littéraux, avec concaténation des littéraux adjacents ("a" "b")."""
    out = []
    pos = 0
    code = re.sub(r'R"(\w*)\((.*?)\)\1"', '""', code, flags=re.S)  # chaînes brutes (JSON, SVG) ignorées
    code = re.sub(r'^\s*//.*$', '', code, flags=re.M)
    code = re.sub(r'/\*.*?\*/', '', code, flags=re.S)
    while True:
        m = LIT.search(code, pos)
        if not m:
            break
        parts = [m.group(1)]
        end = m.end()
        while True:
            m2 = re.compile(r'\s*(?:u8)?"((?:[^"\\\n]|\\.)*)"').match(code, end)
            if not m2:
                break
            parts.append(m2.group(1))
            end = m2.end()
        out.append(unescape(''.join(parts)))
        pos = end
    return out


TEXTY = re.compile(r"[A-Za-zÀ-ÿ]")
FRENCH = re.compile(r"[à-ÿÀ-ß]|\b(le|la|les|des|du|une|un|et|ou|pour|avec|sans|sur|dans|est|pas|vos|votre|vous|de|à)\b",
                    re.I)


def wanted(s, fname, strict=False):
    """strict : pour entourer le code de L() — jamais un mot seul (souvent un nom de dossier ou une clé)."""
    t = s.strip()
    if strict and ' ' not in t:
        return False
    if len(t) < 2 or not TEXTY.search(t):
        return False
    if t in NOT_TEXT:
        return False
    if t.startswith(('/', 'http', 'org.', 'com.', 'io.', 'net.', '#', '.', '-', ':/', 'Q', 'nebula:', '%1|')):
        return False
    if re.search(r'[{};]\s*$|^\w+\s*\{|\bqlineargradient\b|rgba?\(|\bpx\b.*;', t):
        return False
    # code, pas du texte : expressions régulières, commandes, clés=valeurs, fichiers de configuration
    if (t.startswith(('^', '[^', '[Desktop', '=', '<')) or '\\' in t or re.search(r'[\x00-\x08\x0b-\x1f]', t)
            or re.match(r'^[\w.-]*=', t) or re.search(r'2>|>/dev/null|&&|\|\||\$\{|\$\(|;\s*\w+\s+-', t)
            or re.search(r'(^|\s)--?[a-z]', t) and not FRENCH.search(t)
            or ('*' in t and ' ' not in t)):
        return False
    if re.match(r'^(setsid|flatpak|fwupdmgr|fastfetch|if |pkexec|konsole|xdg-|kwriteconfig|qdbus|systemctl|sh )', t):
        return False
    if re.fullmatch(r'[a-z0-9_.\-/:*]+', t):  # identifiants, clés, commandes
        return False
    if re.fullmatch(r'[\w.\-+]+(\s[\w.\-+]+)*', t) and not FRENCH.search(t) and fname != 'data.cpp':
        # mots sans indice de français (noms propres, options…) : seulement les tables de data.cpp
        return t[:1].isupper() and (' ' in t or (t.isalpha() and len(t) >= 3))
    if fname == 'settingsindex.cpp' and t == t.lower() and ' ' in t and len(t.split()) > 4:
        return False  # mots-clés de recherche : complétés par des mots anglais, pas traduits
    return True


def collect():
    files = sorted(f for f in os.listdir(SRC) if f.endswith('.cpp') and f not in SKIP)
    files.sort(key=lambda f: ORDER.index(f) if f in ORDER else len(ORDER))
    seen, res = set(), []
    for f in files:
        code = open(os.path.join(SRC, f), encoding='utf-8').read()
        if f == 'main.cpp':  # auto-tests exclus : seulement la ligne de commande (avant runSelfTest)
            code = code[code.find('int main('):]
        for s in literals(code):
            if s not in seen and wanted(s, f):
                seen.add(s)
                res.append((f, s))
    # modes de performance : noms et descriptions lus dans perf-modes.json (traduits au chargement, perf.cpp)
    modes = os.path.join(HERE, '..', '..', 'livebuild', 'config', 'includes.chroot_after_packages', 'usr', 'share',
                         'nebula', 'perf-modes.json')
    if os.path.exists(modes):
        db = json.load(open(modes, encoding='utf-8'))
        for m in db.get('modes', []) + [db.get('custom', {})]:
            for k in ('name', 'subtitle', 'description'):
                s = m.get(k) if isinstance(m, dict) else None
                if s and s not in seen:
                    seen.add(s)
                    res.append(('perf-modes.json', s))
    return res


def load():
    return json.load(open(DICT, encoding='utf-8')) if os.path.exists(DICT) else {}


def save(d):
    with open(DICT, 'w', encoding='utf-8', newline='\n') as fh:
        json.dump(dict(sorted(d.items())), fh, ensure_ascii=False, indent=0)
        fh.write('\n')


def main():
    d = load()
    if len(sys.argv) > 2 and sys.argv[1] == '--merge':
        new = json.load(open(sys.argv[2], encoding='utf-8'))
        bad = [k for k, v in new.items() if k.count('%') != v.count('%') or not v.strip()]
        for k in bad:
            print('ignoré (%%N différents ou vide) :', json.dumps(k, ensure_ascii=False))
            del new[k]
        d.update(new)
        save(d)
        print(f'{len(new)} ajoutées, {len(d)} au total')
        return
    items = collect()
    if '--prune' in sys.argv:
        keep = {s for _, s in items}
        n = len(d)
        d = {k: v for k, v in d.items() if k in keep}
        save(d)
        print(f'{n - len(d)} retirées')
        return
    if '--stats' in sys.argv:
        per = {}
        for f, s in items:
            a = per.setdefault(f, [0, 0])
            a[0 if s in d else 1] += 1
        for f, (ok, miss) in per.items():
            print(f'{f:20} {ok:5} traduites {miss:5} manquantes')
        print('total', sum(a[0] for a in per.values()), 'traduites,', sum(a[1] for a in per.values()), 'manquantes')
        return
    only = sys.argv[1] if len(sys.argv) > 1 else None
    for f, s in items:
        if s not in d and (only is None or f == only):
            print(json.dumps(s, ensure_ascii=False))


if __name__ == '__main__':
    main()
