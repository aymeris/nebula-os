# ✦ Nébula OS

Un système Linux entièrement personnalisé : **beau, sombre et cosmique**, avec une
**boîte à outils / app store maison** pour installer des applications et des pilotes en un clic.
Optimisé pour une **Radeon RX 9060 XT 16 Go + Ryzen 5 4500**, mais compatible avec tout PC 64 bits.

![Fond d'écran](docs/wallpaper.png)

> **Construit et testé automatiquement.** Chaque build GitHub produit l'ISO (~4,1 Go), puis la
> démarre dans une machine virtuelle UEFI et enregistre des captures. Captures réelles du dernier test :

| Menu de démarrage | Démarrage (Plymouth) | Bureau et Nébula Store |
|---|---|---|
| ![Menu](docs/boot-reel-menu.png) | ![Plymouth](docs/boot-reel-plymouth.png) | ![Bureau](docs/boot-reel-bureau.png) |

**Télécharger l'ISO :** [dernière version](https://github.com/aymeris/nebula-os/releases/latest)
(éditions Standard, Lite et Gaming, en morceaux de moins de 2 Go à rassembler, ou par torrent ; la page
explique comment faire et vérifier l'empreinte). Les builds de développement restent dans l'onglet
[Actions](https://github.com/aymeris/nebula-os/actions) → *Artifacts* → `nebula-os-iso` (14 jours).

| | |
|---|---|
| **Base** | Debian 13 « trixie » + **noyau, Mesa et firmwares des backports** |
| **Bureau** | KDE Plasma 6, thème Nébula (couleurs, dock flottant, flou, icônes Papirus) |
| **Apps** | Nébula Store → ~170 applis sélectionnées + tout Flathub en recherche |
| **Préinstallé** | Firefox, GameMode, MangoHud, CoreCtrl ; Roblox (Sober), Steam, ProtonUp-Qt et Flatseal s'installent tout seuls au premier démarrage |
| **Installateur** | Calamares, aux couleurs de Nébula |
| **Langue** | Français, clavier AZERTY, fuseau Europe/Paris par défaut |

---

## Nouveautés

Tout reste réglable depuis Nébula Store : chaque ajout a un bouton **Retirer**, chaque automatisme
un interrupteur, chaque carte **Réinitialiser**, et tout se trouve avec **Ctrl + K**.

| Domaine | Ajouts |
|---|---|
| **Applications** | ~40 applis de plus au catalogue ; galerie de captures, liste de souhaits, historique, export / import de sa liste (`.nebula-apps`), copie sur clé USB pour installer sans Internet, ouverture des `.deb` et AppImage par double-clic, notes de la communauté (ODRS, si on l'active) |
| **Outils** | Nébula Docteur, santé du matériel, PhotoRec, iPhone et Android (écran du téléphone), Input Remapper, CoreCtrl, LACT en service système, KDE Connect, coffres-forts chiffrés, OpenSnitch, Mullvad VPN, limite de charge de la batterie, point d'accès Wi-Fi, nettoyage automatique |
| **Personnaliser** | mode sombre au coucher du soleil, fonds qui changent avec l'heure, icônes, curseurs et sons Nébula (créations originales), photo du jour sur l'écran de verrouillage, widgets de bureau (températures, mode de performance), HDR / VRR, export du thème (`.nebula-theme`) |
| **Famille et sécurité** | contrôle parental (horaires par compte enfant, filtre familial), session invité effacée à la déconnexion, notification « redémarrage nécessaire » |
| **Réseau : tester et se défendre** | test de charge de **vos** serveurs (iperf3, ab, siege, wrk), fail2ban et moniteurs de trafic (iftop, nload, nethogs, vnstat), détection d'intrusion Suricata — chaque outil retirable |
| **Windows et jeux** | assistant **Venir de Windows** (copie en lecture seule, favoris et fond d'écran), horloge et menu de démarrage pour le double démarrage, **mode console** (Steam en plein écran à la manette) |
| **Sécurité des mises à jour** | **restauration depuis le menu de démarrage** (grub-btrfs) même si le système ne démarre plus |
| **Aide** | centre d'aide hors ligne, rapport de plantage proposé (désactivé par défaut, rien n'est envoyé), [guide de contribution](CONTRIBUTING.md) |
| **Éditions** | **Standard**, **Lite** (vieux PC) et **Gaming** (mode console prêt, lanceurs de jeux) |

## Optimisé pour ta config : RX 9060 XT + Ryzen 5 4500

La RX 9060 XT utilise l'architecture **RDNA 4** (2025). Debian stable seul est trop ancien pour
elle (noyau 6.12, firmware d'avril 2025). Nébula OS installe donc d'office les versions des
**backports officiels Debian** (vérifié au moment de l'écriture : noyau **7.3**, Mesa **26.1**,
firmware AMD de **septembre 2026**). Il les **garde à jour** grâce à `/etc/apt/preferences.d/90-nebula-backports`.

| Optimisation | Où |
|---|---|
| Noyau, Mesa (Vulkan RADV, VA-API) et firmware `amdgpu` récents | hook `0500-nebula-system` |
| `amd_pstate=active` : pilote de fréquence moderne pour Ryzen Zen 2 | `etc/default/grub.d/90-nebula.cfg` |
| `amdgpu.ppfeaturemask=0xffffffff` : overclock, undervolt, ventilateurs dans **CoreCtrl** | idem |
| **GameMode** : Radeon en performances max + priorité CPU pendant les jeux | `etc/gamemode.ini` |
| Mémoire compressée **zram** (zstd, jusqu'à 8 Go) | `etc/systemd/zram-generator.conf` |
| Réglages noyau jeux / réactivité / réseau (BBR) | `etc/sysctl.d/80-nebula-gaming.conf` |
| Microcode AMD, TRIM SSD hebdomadaire, profils d'énergie | hook |

## Optimisations du système (pour tous les PC)

| Domaine | Optimisation | Fichier |
|---|---|---|
| Démarrage | Pas d'attente du réseau, pas de ModemManager ni de découverte d'imprimantes au démarrage | hook `0500-nebula-system` |
| Démarrage | Menu GRUB réduit à 2 s ; ISO compressée en **zstd** (démarrage live plus rapide que xz) | `grub.d/90-nebula.cfg`, `auto/config` |
| Arrêt | Un service bloqué n'attend plus 90 s mais **15 s** (10 s pour la session) | `systemd/system.conf.d`, `user.conf.d` |
| Réactivité | Noyau préemptible (`preempt=full`), pas de chien de garde (`nowatchdog`, modules `sp5100_tco`/`iTCO_wdt` bloqués) | `grub.d/90-nebula.cfg`, `modprobe.d/` |
| Mémoire | zram zstd, `swappiness` adapté, cache des dossiers conservé (`vfs_cache_pressure=50`) | `sysctl.d/80-nebula-gaming.conf` |
| Mémoire | **earlyoom** : si la RAM est pleine, ferme l'appli la plus gourmande au lieu de geler le PC, en épargnant le bureau | `etc/default/earlyoom` |
| Disque | Ordonnanceur adapté : aucun pour NVMe, mq-deadline pour SSD, BFQ pour disques durs | `udev/rules.d/60-nebula-ioschedulers.rules` |
| Disque | Journaux système limités à 256 Mo et compressés | `systemd/journald.conf.d` |
| KDE | Recherche de fichiers : noms seulement, sans lire le contenu (Baloo léger) ; caches, Steam et Flatpak exclus | `etc/xdg/baloofilerc` |
| KDE | Discover et PackageKit retirés (ils tournent en tâche de fond), après une simulation qui vérifie que Plasma n'est pas touché | hook |
| Store | Icônes et fiches Flathub téléchargées pendant le build : Nébula Store s'affiche **sans réseau** | hook |
| Jeux | Cache de shaders Mesa de 12 Go (au lieu de 1 Go) : moins de saccades après la première partie | `environment.d/90-nebula.conf` |
| Processeur | Profil « performances » choisi automatiquement sur un PC fixe (équilibré sur portable) | `nebula-system firstboot` |
| Réseau | TCP Fast Open : connexions plus rapides | `sysctl.d/80-nebula-gaming.conf` |
| APT | Pas de traductions téléchargées, téléchargements en parallèle : mises à jour plus rapides | `apt.conf.d/90-nebula` |

Aucune optimisation ne désactive de protection de sécurité : les correctifs contre les failles
du processeur (`mitigations`) restent actifs. Seule exception assumée : `kernel.split_lock_mitigate=0`,
qui retire une pénalité de performance dans certains jeux sur processeur Intel (sans effet sur ton Ryzen).

## Boîte à outils OSINT

Nébula OS embarque une boîte à outils de **renseignement en sources ouvertes** (enquête,
cybersécurité, journalisme). Tape `osint` dans un terminal, ou ouvre **Boîte à outils OSINT**
dans le menu, pour la liste complète avec un exemple pour chaque outil.

| Domaine | Outils |
|---|---|
| Pseudos, e-mails, téléphones | sherlock, maigret, social-analyzer, holehe, h8mail, socialscan, ghunt, gitfive, toutatis, ignorant, phoneinfoga, instaloader, crosslinked, masto, telepathy, xeuledoc |
| Domaines et infrastructure | bbot, theHarvester, recon-ng, amass, subfinder, sublist3r, knockpy, dnsx, alterx, massdns, dnsrecon, dnsenum, fierce, dnstwist, whois, whatweb, wafw00f, httpx-pd, katana, naabu, uncover, gau, waymore, waybackpy, checkdmarc, testssl.sh, sslscan, shodan, censys, nmap |
| Fichiers, images et forensique | exiftool, exiv2, mediainfo, pdfinfo, mat2, binwalk, steghide, outguess, foremost, sleuthkit, testdisk, bulk_extractor, ewf-tools, Volatility 3, yara, tesseract (OCR), zbarimg (QR), radare2, yt-dlp, gallery-dl |
| Texte, hashes et secrets | pywhat, name-that-hash, search-that-hash, hashid, gitleaks, trufflehog |
| Réseau local | arp-scan, netdiscover, p0f, tcpdump, tshark, nbtscan, ncat |
| Anonymat | Tor, torsocks, nyx, obfs4proxy, proxychains4, OnionShare, Tor Browser, WireGuard, OpenVPN |
| Défense de ton PC | lynis, rkhunter, chkrootkit, ClamAV |
| Applications (store, catégorie « OSINT & cyber ») | Gephi, QGIS, Google Earth Pro, CherryTree, DB Browser for SQLite, Wireshark, Ghidra, Cutter, ZAP, ImHex, Okteta, Angry IP Scanner, Metadata Cleaner, Collision, Frog (OCR), Decoder (QR), draw.io, Kleopatra, Cryptomator |
| Audit de sécurité *(uniquement avec autorisation)* | nuclei, nikto, sqlmap, gobuster, ffuf, wfuzz, dirb, masscan, hydra, medusa, aircrack-ng, hashcat, john |

**Installation sûre** : paquets Debian signés en priorité ; outils Python en **versions figées**,
chacun isolé avec `pipx` dans `/opt/nebula-osint` ; binaires GitHub (amass, subfinder,
phoneinfoga, httpx, dnsx, katana, naabu, uncover, alterx, nuclei, gitleaks, trufflehog, gau) en versions figées, **vérifiés par somme SHA-256** avant installation.
Le paquet PyPI nommé « theHarvester » n'étant pas l'officiel, theHarvester est installé depuis
son dépôt officiel. Pour réinstaller ou compléter : Nébula Store → Boîte à outils →
« Boîte à outils OSINT ».

Non inclus : **Maltego** (logiciel propriétaire, à télécharger sur maltego.com) et **SpiderFoot**
(ni dans Debian ni installable proprement par pipx ; il reste utilisable dans un conteneur Podman
en suivant les instructions de son dépôt officiel, smicallef/spiderfoot).

> Ces outils ne servent qu'à des informations publiques ou à des systèmes que tu as le droit
> d'analyser. Les utiliser contre quelqu'un sans autorisation peut être illégal.

## Sécurité

### Failles corrigées dans Nébula Store (audit)

| Gravité | Faille | Correction |
|---|---|---|
| **Critique** | Injection de commandes : l'installation passait l'identifiant d'appli (qui peut venir d'Internet) à un shell `sh -c` | Plus aucun shell : arguments passés directement à `flatpak`, identifiant validé (`org.exemple.Appli`) |
| Élevée | Écriture hors du cache : l'identifiant servait de nom de fichier (`../`) | Même validation stricte avant tout usage |
| Élevée | Mot de passe administrateur mémorisé 5 min ; ajout aux groupes `docker` / `libvirt` / `lpadmin` (équivalents root) | Mot de passe demandé à chaque action ; aucun groupe privilégié ; Docker remplacé par **Podman** sans privilèges |
| Moyenne | HTML venu d'Internet interprété (noms, descriptions ; `<img>` passait le filtre) | Texte brut partout ; description filtrée par liste blanche, sans attributs |
| Moyenne | Thème importé piégé → code injecté dans le script envoyé à Plasma | Chaque réglage validé par liste blanche (valeurs, bornes, couleur, fichier image réel) |
| Faible | Réseau : `http` accepté, taille illimitée, images sans limite mémoire | HTTPS vers Flathub uniquement, 8 Mo max, délai de 20 s, décodage d'image limité à 64 Mo |
| Faible | Paquet NVIDIA lu depuis la sortie d'un programme sans contrôle | Nom vérifié (`nvidia-…`) |

Ces corrections sont **vérifiées automatiquement** : `nebula-store --selftest rapport.txt` attaque le
store avec 30 vérifications sur des entrées piégées (injections, chemins, HTML, thèmes malveillants) et doit répondre « 0 échec ».
Le workflow GitHub lance ce test à chaque build.

Le binaire est aussi compilé avec les protections modernes : pile protégée, sauts contrôlés (CET),
`_FORTIFY_SOURCE=3`, exécutable à adresse aléatoire (PIE), liaison en lecture seule (RELRO).

### Durcissement du système

| Protection | Détail | Fichier |
|---|---|---|
| **Pare-feu actif** dès le premier démarrage | Tout l'entrant bloqué, sauf KDE Connect et LocalSend | `nebula-system firstboot` |
| **Correctifs de sécurité automatiques** | Dépôt « security » de Debian, chaque jour, sans redémarrage forcé | `apt.conf.d/20auto-upgrades` |
| **Applis Flatpak à jour** | Mise à jour quotidienne en arrière-plan, priorité minimale | `systemd/user/nebula-flatpak-update.*` |
| **AppArmor** | Confinement des programmes, profils supplémentaires inclus | liste des paquets |
| **Noyau durci** | Adresses du noyau cachées, eBPF et `ptrace` restreints, protections `/tmp`, ASLR maximal, anti-usurpation réseau | `sysctl.d/70-nebula-security.conf` |
| **Modules inutiles bloqués** | Protocoles réseau rares et systèmes de fichiers obsolètes (souvent touchés par des failles) | `modprobe.d/nebula-hardening.conf` |
| **sudo** | Mot de passe redemandé après 5 min, terminal isolé ; règle validée par `visudo` avant installation | `usr/share/nebula/sudoers-nebula` |
| **Firefox** | HTTPS uniquement, protection anti-pistage stricte, pas de télémétrie | `etc/firefox/policies/policies.json` |
| **Build** | Actions GitHub figées sur leur empreinte exacte, droits en lecture seule | `.github/workflows/build-iso.yml` |

**À faire à l'installation :** coche **« Chiffrer le système »** dans l'installateur (protège tes
données si le PC est volé), choisis un mot de passe solide, et laisse le **Secure Boot** activé.

**Conseils BIOS (à faire toi-même) :**
- Active le profil **XMP / EXPO** de ta RAM. Le Ryzen 5 4500 gagne beaucoup avec une RAM à 3200–3600 MHz en double canal.
- Active **Above 4G Decoding** et **Resizable BAR**, si ta carte mère le propose.
- Le Ryzen 5 4500 est limité au PCIe 3.0. La RX 9060 XT utilise 16 lignes, donc l'impact reste faible.

**Dans Steam** (clic droit sur un jeu → Propriétés → Options de lancement) :
```
gamemoderun mangohud %command%
```

![Pilotes & matériel](docs/drivers.png)

---

## Optimisation automatique pour chaque PC

À chaque démarrage, le service `nebula-autotune` analyse le PC (processeur, mémoire, cartes
graphiques, portable ou fixe, machine virtuelle) et adapte les réglages ; à la connexion,
`autotune-session` règle l'écran. Tout est visible dans **Nébula Store → Pilotes & matériel →
Optimisation automatique**. Un réglage changé à la main n'est pas écrasé tant que le matériel ne change pas.

| Détecté | Réglage automatique |
|---|---|
| PC fixe / portable | Profil d'énergie performances / équilibré ; Wi-Fi sans veille sur PC fixe |
| Quantité de RAM | Taille de la mémoire compressée (zram) et « swappiness » adaptées (≤ 6 Go, ≤ 16 Go, plus) |
| Radeon (une ou plusieurs) | GameMode vise la bonne carte (la plus grosse VRAM) en performances maximales |
| Intel ou NVIDIA | GameMode sans réglage GPU AMD (évite une erreur au lancement des jeux) |
| NVIDIA sans pilote | Notification avec un bouton « Installer le pilote » |
| Écran 120 / 144 / 165 Hz… | Fréquence maximale choisie automatiquement (même résolution), une fois par écran |
| Machine virtuelle / pas d'accélération 3D | Flou coupé et animations accélérées pour rester fluide |

Tests : `NEBULA_ROOT=/faux/système DRY_RUN=1 /usr/lib/nebula/autotune` simule un autre PC ([system-test.sh](.github/scripts/system-test.sh)).

## Modes de performance — façon « paliers de qualité »

Un clic pour choisir l'équilibre entre **autonomie**, **fluidité** et **effets visuels**. Tout s'applique
immédiatement, sans redémarrer, et reste choisi au démarrage suivant.

| Mode | Pour quoi | Processeur | Effets | Écran |
|---|---|---|---|---|
| **Ultra Éco** | Autonomie maximale | économie, sans turbo | aucun, animations instantanées | 60 Hz, veille rapide |
| **Éco** | Silencieux et frais | économie, sans turbo | légers (sans flou) | 60 Hz |
| **Équilibré** *(par défaut)* | Le meilleur compromis | équilibré | les vôtres | fréquence native |
| **Performance** | Réactivité et FPS | performance | légers | native, tearing permis (jeux) |
| **Qualité** | Ultra visuel | équilibré | tous au maximum | native |
| **Personnalisé** | Avancé | au choix | au choix | au choix |

Chaque carte montre trois jauges (consommation, fluidité, effets) et explique en clair ce qu'elle change.

- **Bascules automatiques** : Éco sur batterie, votre mode sur secteur, Ultra Éco sous 20 %, Performance
  pendant un jeu (GameMode ou Steam) puis retour au mode précédent. Un choix manuel est retenu pour la
  source d'alimentation actuelle.
- **Mesures en direct** : consommation en watts, autonomie restante, charge du processeur, de la carte
  graphique et de la mémoire.
- **Réglages rapides dans la barre** (`nebula-store --tray`) : mode actif d'un coup d'œil, choix du palier,
  Wi-Fi, Bluetooth, son, luminosité, mode nuit et mode performance en un clic.
- **Assistant d'accueil** au premier démarrage : portable, PC fixe ou PC modeste / machine virtuelle →
  mode recommandé → bascules automatiques → applications de départ (LibreOffice coché par défaut,
  ONLYOFFICE, Thunderbird, VLC au choix ; 4 étapes, relançable depuis la page).
- **Recherche des réglages** avec ses propres mots : « batterie », « lag », « lent », « flou »,
  « ventilateur », « lumière bleue »… mène directement à la bonne carte (et déplie les réglages avancés).
- **Clair / avancé** : les réglages pointus sont repliés ; « Rétablir les réglages par défaut » reste
  toujours visible et demande confirmation.
- **Adapté au PC** : sans batterie, en machine virtuelle, sous X11 ou avec une carte NVIDIA, ce qui ne
  s'applique pas est désactivé et expliqué.

**Architecture (tout en C++ / Qt 6)** — le moteur est séparé de l'interface :

| Élément | Rôle |
|---|---|
| `store/src/perfcore.*` | Moteur partagé : profils, matériel, mesures, règles automatiques, effets de session |
| `nebula-perf` (`store/src/perfcli.cpp`) | Commande utilisateur : `set`, `custom`, `auto`, `reset`, `status --json`, `daemon`, `game-start/end` |
| `nebula-perfmode-helper` (`store/src/perfhelper.cpp`) | Partie root via **pkexec + polkit** (`org.nebula.perfmode`) : profil d'énergie (power-profiles-daemon), turbo, PCIe, carte graphique, disques. Aucune commande shell, liste blanche stricte, **retour arrière** automatique si le processeur refuse |
| `/usr/share/nebula/perf-modes.json` | Les profils, lisibles et commentés |
| `nebula-perfmode.service` | Réapplique le dernier mode au démarrage |
| `store/tests/perf_tests.cpp` | 46 vérifications sur un faux `/sys` (lancées par la CI et par `build.sh`) |

```bash
nebula-perf                    # état en clair
nebula-perf set eco            # ultra-eco | eco | balanced | performance | quality | custom
nebula-perf custom effects=light refresh=60 turbo=off
nebula-perf auto on battery=eco ac=balanced low=20 games=on
nebula-perf reset              # Équilibré + bascules d'origine
```

## Personnaliser Nébula — tout se modifie

Le centre de personnalisation s'ouvre depuis **Nébula Store → Personnaliser**, depuis l'icône du dock,
ou avec `nebula-store --customize`. Chaque réglage s'applique **immédiatement** à tout le bureau
(via `kwriteconfig6`, `plasma-apply-*` et D-Bus, sans mot de passe). Un **aperçu du bureau
dessiné en direct** montre le résultat avant même de regarder l'écran.

![Personnaliser](docs/customize.png)

| Section | Ce qu'on peut changer |
|---|---|
| **Packs de personnalisation** | Une direction artistique complète en un clic (matière, couleurs, fond, disposition, animations, flou, police) : **Liquid Glass 27** (jour et nuit), Rétro Synthwave, Lagon, Sylve, Dune, Encre, Nébula Origine, Néon Gaming, Zen, Studio, Classique clair, **Cinéma**, **Aurore polaire**, **Sakura Zen**, **Bureau familier** (façon Windows), **Performance** (PC modestes) — 17 packs. Un pack ne touche jamais à vos raccourcis ni à votre explorateur |
| **Confort** | Lumière nocturne (température réglable), ouverture en un clic, coin actif (vue d'ensemble), fenêtres agrandies sans bordure |
| **Matière** | Verre Nébula, **Liquid Glass** (fenêtres, menus et boutons translucides via Kvantum) ou Breeze classique |
| **Thèmes complets** | Nébula, Aurore, Sakura, Émeraude, Solaire, Abysse, Graphite, Clair : couleur, fond et icônes en un clic |
| **Couleurs** | 13 couleurs d'accent + sélecteur libre, mode sombre ou clair. Le store se recolore aussi en direct |
| **Fond d'écran** | 9 fonds Nébula, ou n'importe quelle image (appliqué aussi à l'écran de verrouillage) |
| **Barre / HUD** | 6 dispositions : dock flottant, barre + dock (macOS), classique (Windows), latérale (Unity), épuré (GNOME), minimal. Réglages : position, taille, flottante, pleine largeur, masquage auto |
| **Fenêtres** | Boutons à gauche ou à droite, bordures, transparence des menus |
| **Animations** | Vitesse (instantané → cinématique). Ouverture : zoom, glissement 3D, fondu. Réduction : lampe magique, écrasement. Changement de bureau : glissement, fondu. Fenêtres gélatineuses, explosion à la fermeture, transparence en mouvement, secouer pour trouver le curseur |
| **Flou & transparence** | Intensité du flou, grain du verre, opacité du terminal |
| **Icônes, texte, curseur** | Papirus / Breeze (clair ou sombre), police, taille du texte, curseur et sa taille |
| **Alt+Tab** | 7 animations du sélecteur de fenêtres avec aperçu : grille de miniatures, **Cover Flow 3D**, **pile 3D**, grandes icônes, barre latérale, liste compacte, Breeze classique ; mise en avant de la fenêtre choisie |
| **Explorateur de fichiers** | Dolphin : vue icônes / détails / compact pour tous les dossiers, aperçus (photos, vidéos, PDF), fichiers cachés, chemin complet, réouverture des onglets |
| **Raccourcis clavier** | 14 raccourcis modifiables en un clic (vue d'ensemble, Alt+Tab, bureau, fermer, agrandir, verrouiller, KRunner, terminal, explorateur, **gestionnaire des tâches Ctrl+Maj+Échap**, capture Meta+Maj+S, store Meta+N, Personnaliser Meta+I). Saisie directe de la combinaison, conflits refusés, retour aux valeurs d'origine |
| **Encore plus loin** | Accès direct aux réglages KDE, export / import de ton thème en fichier, réinitialisation |

| Thème Sakura + disposition macOS | Disposition de la barre |
|---|---|
| ![Sakura](docs/theme-sakura.png) | ![Disposition](docs/customize-layout.png) |

![Fonds d'écran](docs/wallpapers.png)

### Dossiers personnels et gestionnaire des tâches
Comme sous Windows, chaque compte a ses dossiers **Bureau, Documents, Images, Musique, Vidéos,
Téléchargements** (dans la langue du système, créés à la connexion), visibles dans le panneau de
l'explorateur. **Ctrl+Maj+Échap** ouvre le gestionnaire des tâches (processus, processeur, mémoire,
réseau), aussi disponible dans la boîte à outils.

### Images, vidéos et couleurs dans le terminal
| Commande | Effet |
|---|---|
| `img photo.jpg` · `img ~/Images` · `img https://…` | Affiche une image, une galerie ou une image du web (pleine qualité dans Konsole grâce aux sixels) |
| `gif anim.gif` | GIF animé |
| `vid film.mp4` · `vid -b boucle.webm` | Vidéo dans le terminal (timg) |
| `qrc https://…` · `qrc --wifi "MaBox"` | QR code (lien, texte, partage du Wi-Fi sans afficher le mot de passe) |
| `fond photo.jpg` · `fond Lagon` · `fond --hasard` | Change le fond d'écran et l'écran de verrouillage |
| `palette` · `titre Bonjour` | Test des couleurs, grand texte en dégradé |
| `terminal-aide` | Le mode d'emploi de toutes ces commandes |

Toutes ces commandes (et `osint`) sont un seul petit programme C++ sans dépendance,
[nebula-cli](store/src/nebulacli.cpp) : démarrage instantané, aucun shell.

### Animations du bureau (par défaut)
Zoom à l'ouverture des fenêtres, lampe magique à la réduction, glissement entre bureaux virtuels,
menus qui glissent, verre dépoli partout, fenêtres translucides quand on les déplace, vue
d'ensemble (coin haut-gauche ou geste à 4 doigts). L'écran de connexion a un fond qui dérive
lentement, une carte qui monte en fondu et un fondu vers le bureau.

---

## Nébula Store — la boîte à outils

![Nébula Store](docs/discover.png)

**Interface :**
- fond en **verre dépoli** (ton fond d'écran flouté, teinté par la couleur d'accent) ;
- **changement de page en glissé avec flou de mouvement** : glisse à deux doigts sur le pavé tactile,
  utilise les boutons avant/arrière de la souris, ou les raccourcis Ctrl+Tab et Alt+← ;
- pastille de menu qui suit la page active, halos lumineux autour des cartes survolées ;
- cartes qui apparaissent en cascade, défilement fluide, bannière animée ;
- tiroir de progression qui glisse depuis le bas, notifications animées.

![Transition glissée avec flou](docs/transition.png)

- **Roblox à la une** : Roblox (Sober) et Roblox Studio (Vinegar), plus un pack Roblox & Minecraft.
- **13 catégories, 276 applications** dont tous les identifiants Flathub ont été vérifiés :
  Jeux, Émulation, Internet, Communication, Multimédia, Création, Bureautique,
  Développement, IA locale, Éducation, Sécurité, Utilitaires.
- **Recherche dans tout Flathub**, avec fiches, captures d'écran et descriptions en direct.
- **10 packs en un clic** : Roblox & Minecraft, Gaming, Émulation, Streamer, Créateur, Développeur,
  Étudiant, Bureau, Vie privée, IA locale.
- **Pilotes & matériel** : détecte la carte graphique, le processeur, le noyau et la version de Mesa,
  vérifie qu'ils conviennent et propose la bonne action :
  - **AMD** : pilotes et firmware récents, Vulkan, accélération vidéo, CoreCtrl ;
  - **NVIDIA** : pilote propriétaire recommandé par `nvidia-detect`, mode Wayland, Secure Boot ;
    modules ouverts pour les RTX 20 à RTX 50 ; CUDA et OpenCL ;
  - **AMD** (calcul) : OpenCL rusticl et ROCm ;
  - **Intel** : accélération vidéo et Vulkan ; Intel Arc / Xe : OpenCL et Level Zero ;
  - **Vulkan 64 + 32 bits** pour toutes les cartes, et **tous les firmwares** (Wi-Fi, Bluetooth, son) ;
  - **Wi-Fi Broadcom** ;
  - **Périphériques** : manettes (Xbox, PlayStation, Switch), imprimantes, scanners,
    lecteur d'empreintes, codecs.
- **Boîte à outils** : tout mettre à jour, nettoyer, firmwares (fwupd), noyau récent,
  modes performance et économie, zram, pare-feu, Timeshift, thème clair/sombre, Wine,
  optimisations gaming, polices Microsoft, Java, Docker, machines virtuelles, outils de dev.

Les applications s'installent **sans mot de passe** (Flatpak en mode utilisateur). Les actions
système passent par `pkexec` et un seul programme C++, `/usr/libexec/nebula-helper`
(`store/src/nebulahelper.cpp`), qui n'accepte qu'une liste fixe d'actions, sans commande shell.
Il ignore proprement un paquet absent au lieu d'échouer, et note ce que chaque outil ajoute :
le bouton **Retirer** du store enlève exactement ces paquets et fichiers.

| Explorer | Boîte à outils |
|---|---|
| ![Explorer](docs/explore.png) | ![Outils](docs/tools.png) |

### Code natif C++ / Qt 6

Nébula Store est écrit en **C++17 avec Qt 6**, comme KDE Plasma lui-même. Il réutilise donc
les bibliothèques déjà présentes sur le système, et le binaire ne pèse que **0,7 Mo**.

| Mesuré sous Windows (mêmes écrans) | Démarrage | Mémoire privée | Processeur au repos |
|---|---|---|---|
| Ancienne version Python (PyQt6) | 3,1 s | 112 Mo | ~9 % d'un cœur |
| **Version C++ optimisée** | **≈ 0,5 s** jusqu'au 1er affichage | **36 Mo** | **0 %** |

Ce qui rend le store léger :
- **code natif** compilé avec LTO, suppression du code mort, liaison allégée ;
- **pages construites à leur première ouverture**, et cartes ajoutées par lots de 24 pour ne jamais bloquer ;
- **icônes chargées seulement quand elles apparaissent à l'écran** ;
- **fond en verre calculé une seule fois** puis mis en cache, avec le fond d'écran décodé directement en petite taille ;
- **animations qui dorment** : la bannière n'anime que quelques secondes ou au survol, et jamais en arrière-plan.

Pour chronométrer le démarrage : `NEBULA_PROFILE=temps.txt nebula-store`.

```
store/
├── CMakeLists.txt        projet CMake (Qt6 Widgets, Svg, Network)
├── resources.qrc         logo, icône du store, fond de secours (intégrés au binaire)
└── src/
    ├── main.cpp          options de ligne de commande, fondu d'ouverture
    ├── data.cpp/.h       catalogue : ~170 applis, 12 catégories, packs, outils, réglages
    ├── theme.cpp/.h      feuille de style « verre dépoli », recolorée par l'accent
    ├── fx.cpp/.h         glissé flou, verre, pastille de menu, halos, cascade, notifications
    ├── backend.cpp/.h    file Flatpak, API Flathub, cache d'icônes, détection du matériel
    ├── desktop.cpp/.h    personnalisation KDE (kwriteconfig6, plasma-apply-*, D-Bus)
    ├── widgets.cpp/.h    cartes, bannière animée, grille fluide, défilement fluide
    ├── pages.cpp/.h      Découvrir, Explorer, Installées, Mises à jour, Outils, Pilotes…
    ├── customize.cpp/.h  centre de personnalisation et aperçu du bureau
    └── mainwindow.cpp/.h navigation animée, gestes, tiroir des opérations
```

**Compiler sous Linux (Debian 13) :**
```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-svg-dev
cmake -S store -B store/build -G Ninja && cmake --build store/build
./store/build/nebula-store --customize
```
`build.sh` le compile automatiquement et l'intègre à l'ISO.

**Compiler sous Windows (pour tester, mode démo) :** avec Visual Studio 2022 et Qt 6.8
(`msvc2022_64`), ouvre « x64 Native Tools Command Prompt » puis :
```bat
cmake -S store -B build -G Ninja -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build
```

Options : `--customize`, `--tools`, `--drivers`, `--search roblox`, `--details org.vinegarhq.Sober`,
et `--tour DOSSIER` qui parcourt toutes les pages et enregistre des captures (tests).
En mode démo, les réglages sont affichés dans la console au lieu d'être appliqués, et la page
Pilotes montre une configuration RX 9060 XT + Ryzen 5 4500 d'exemple.

Pour ajouter une application au catalogue, ajoute une ligne dans `store/src/data.cpp`.

---

## Ce qui est personnalisé (look)

| Élément | Fichier(s) |
|---|---|
| Menu de démarrage de la clé USB | `livebuild/config/includes.binary/boot/nebula/` + hook `9000-nebula-bootsplash` |
| Animation de démarrage (Plymouth) | `usr/share/plymouth/themes/nebula/` |
| Menu GRUB du système installé | `boot/grub/themes/nebula/` |
| Écran de connexion (SDDM) | `usr/share/sddm/themes/nebula/Main.qml` |
| Écran de chargement + dock flottant | `usr/share/plasma/look-and-feel/org.nebula.desktop/` |
| Couleurs, effets, flou, éclairage nocturne | `usr/share/color-schemes/Nebula.colors`, `etc/xdg/kwinrc` |
| Terminal (Konsole translucide, invite colorée, fastfetch) | `etc/skel/…`, `usr/share/nebula/bashrc` |
| Installateur | `etc/calamares/branding/nebula/` |

Tous les chemins `usr/…`, `etc/…`, `boot/…` se trouvent dans `livebuild/config/includes.chroot_after_packages/`.

![Connexion](docs/sddm.png)

### Personnaliser le contenu de l'ISO

- `livebuild/config/package-lists/nebula.list.chroot` : paquets **obligatoires**
  (tous vérifiés dans Debian 13).
- `…/usr/share/nebula/build/optional-packages.list` : paquets installés **s'ils existent**
  (pilotes, firmwares, outils).
- `…/usr/share/nebula/build/flatpaks.list` : applis Flathub **installées automatiquement au premier
  démarrage** du système installé (Roblox, Steam…). Ajoute Discord, Heroic, etc. si tu veux.

---

## Construire l'ISO

La construction demande Linux. Trois possibilités :

### 1. GitHub Actions (le plus simple depuis Windows)
Le projet est sur **https://github.com/aymeris/nebula-os**.
1. Onglet **Actions** → « Construire l'ISO Nébula OS » → **Run workflow**.
2. Choisis l'édition (**standard**, **lite** ou **gaming**), puis lance.
3. Après 30 à 90 minutes, télécharge l'ISO dans les *Artifacts* du run (`nebula-os-iso`),
   avec son empreinte `SHA256SUMS`, et les captures du test de démarrage (`boot-screenshots`).

### 2. WSL2 sous Windows
```powershell
wsl --install -d Debian
```
Puis dans Debian (copie le projet dans ton dossier Linux, pas dans `/mnt/c`) :
```bash
sudo apt update && sudo apt install -y live-build
cp -r /mnt/c/chemin/vers/nebula-os ~/ && cd ~/nebula-os
sudo ./build.sh
```

### 3. Une machine Linux avec Docker
```bash
sudo ./build.sh --docker
```

L'ISO arrive dans `out/nebula-os-amd64.hybrid.iso` (environ 4 Go). Pour une autre édition :
`sudo NEBULA_EDITION=lite ./build.sh` (ou `gaming`) → `out/nebula-os-lite-amd64.hybrid.iso`.

## Installer

- **Clé USB (8 Go minimum)** : flashe l'ISO avec [Rufus](https://rufus.ie) en mode « image DD », ou avec balenaEtcher.
- Démarre dessus (touche F8, F11 ou F12 selon ta carte mère). Profite de la session live,
  puis double-clique sur **Installer Nébula OS**. L'utilisateur live est `nebula`, sans mot de passe.
- Après l'installation : ouvre **Nébula Store → Pilotes & matériel → Tout configurer automatiquement**.

## Mises à jour et retour en arrière

**Nébula OS se met à jour tout seul.** Le store, les modes de performance et les outils sont dans
le paquet Debian `nebula-os-core`, et les fonds d'écran, couleurs et thèmes (connexion, démarrage, GRUB)
dans `nebula-os-theme`, dont la version ne change que si le thème change (les deux sont créés par
[packaging/build-debs.sh](packaging/build-debs.sh)).
La CI le publie dans un dépôt APT signé, `https://aymeris.github.io/nebula-os/`
([packaging/make-repo.sh](packaging/make-repo.sh), job `repo`). Un PC installé active ce dépôt
au démarrage ([nebula-system system-setup](store/src/nebulasystem.cpp)),
et les nouvelles versions arrivent avec les mises à jour automatiques ou par **Mises à jour** dans le store.
Le dépôt n'est publié que si le secret GitHub `NEBULA_REPO_KEY` (clé GPG privée) existe ;
sa clé publique est `packaging/nebula-archive-keyring.gpg`.

**Chaque mise à jour peut être annulée.** L'installateur formate le système en **Btrfs** par défaut,
avec des sous-volumes `@` (système), `@home` (tes fichiers), `@cache` et `@log`. Au premier démarrage,
snapper est configuré ([nebula-system snapshots](store/src/nebulasystem.cpp)) :
avant et après chaque mise à jour, un instantané du système est pris automatiquement (12 au maximum,
les plus anciens sont supprimés). Dans **Nébula Store → Boîte à outils** :

| Outil | Effet |
|---|---|
| **Annuler une mise à jour** | remet le système dans l'état d'avant la dernière mise à jour, puis demande de redémarrer. Tes fichiers (`/home`) ne bougent pas, et l'état actuel est gardé : l'annulation peut elle-même être annulée. |
| **Créer un point de restauration** | photographie le système maintenant (avant un gros changement par exemple). |

En ligne de commande : `sudo /usr/lib/nebula/snapshots status | create | undo`.
**Le PC ne démarre plus ?** Active à l'avance **Automatismes → Restauration depuis le menu de
démarrage** : les instantanés apparaissent alors au démarrage (« Instantanés Nébula OS »). Debian 13
ne fournit pas grub-btrfs : il est reconstruit depuis sa source officielle, version et empreinte
SHA-256 épinglées ([packaging/third-party.sh](packaging/third-party.sh)), et publié dans le dépôt Nébula.
Si tu choisis ext4 dans l'installateur, tout fonctionne sauf les instantanés.

## Aide, accessibilité et compatibilité

- **Centre d'aide** (Boîte à outils, Ctrl + K ou menu) : les réponses aux questions courantes,
  sans Internet. Pour proposer une idée ou du code : [CONTRIBUTING.md](CONTRIBUTING.md).

- **Signaler un problème** (Boîte à outils) : crée sur le Bureau un rapport texte avec le matériel,
  les pilotes et les erreurs récentes. Le nom de l'ordinateur, les noms d'utilisateur, les adresses
  IP et MAC, les numéros de série, les réseaux Wi-Fi et les e-mails sont retirés automatiquement
  ([nebula-system report](store/src/nebulasystem.cpp)). Rien n'est envoyé.
- **Accessibilité** (Personnaliser) : lecteur d'écran Orca, contraste élevé (noir, blanc, jaune),
  zoom de l'écran (Meta + = / Meta + -), texte jusqu'à 18 pt, grand curseur, touches rémanentes.
- **Couleurs de l'écran** (Personnaliser) : vibrance, température (froid ↔ chaud) et contraste pour
  tout l'affichage, avec aperçu avant / après et des styles prêts (Vibrant, Éclatant, Jeu, Cinéma,
  Froid, Chaud, Doux). Un profil ICC calculé en C++ ([screencolors.cpp](store/src/screencolors.cpp))
  est posé par KWin (session Wayland) ; « Naturel » rend l'écran d'origine.
- **Applications Android** (Waydroid, depuis le dépôt officiel du projet) et **logiciels d'autres
  distributions** (Distrobox + Podman, interface BoxBuddy) en un clic dans la Boîte à outils ;
  **Pika Backup** et **Déjà Dup** pour sauvegarder ses fichiers ; **Boxes** et virt-manager pour Windows.

## Régénérer les images

```powershell
cmake --build store/build --target nebula-artwork
store/build/nebula-artwork all        # ou : assets, liquidglass, packs
```

[nebula-artwork](tools/nebula-artwork.cpp) (C++ / Qt) dessine les icônes, les fonds d'écran (Nébula et
ses variantes, Liquid Glass, Rétro, Lagon, Sylve, Dune, Encre), l'écran de connexion, le démarrage,
GRUB et l'installateur, en une douzaine de secondes (fonds calculés en parallèle). C'est un outil de
développement : il n'est pas inclus dans le système, qui ne contient aucun code Python à lui.

## Limites connues

- Sans Internet pendant l'installation, le chargeur de démarrage s'installe seulement sur les PC
  **UEFI**. C'est le cas de ta carte mère AM4.
- Roblox, Steam, ProtonUp-Qt et Flatseal se téléchargent au premier démarrage du système installé
  (connexion Internet nécessaire) : Flatpak ne peut pas s'exécuter pendant la construction de l'ISO.
  Sans réseau, le téléchargement est réessayé au démarrage suivant.
- Le Secure Boot fonctionne avec le noyau signé. Le pilote NVIDIA demandera d'enrôler une clé (MOK).
