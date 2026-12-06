// Fichier GÉNÉRÉ à partir du catalogue Nébula — ne pas modifier à la main sans raison.
#include "data.h"
#include "i18n.h"

#include <iterator>

const QVector<Category>& categories() {
    static const QVector<Category> v = {
        {"games", "Jeux", "gamepad", "#f43f5e", "#8b5cf6"},
        {"emulation", "Émulation", "joystick", "#f97316", "#eab308"},
        {"internet", "Internet", "globe", "#0ea5e9", "#22d3ee"},
        {"communication", "Communication", "message", "#8b5cf6", "#6366f1"},
        {"multimedia", "Multimédia", "play", "#ec4899", "#f97316"},
        {"graphics", "Création", "palette", "#d946ef", "#8b5cf6"},
        {"office", "Bureautique", "file", "#10b981", "#22d3ee"},
        {"development", "Développement", "code", "#6366f1", "#0ea5e9"},
        {"ai", "IA", "sparkles", "#a855f7", "#ec4899"},
        {"education", "Éducation", "book", "#eab308", "#22c55e"},
        {"osint", L("OSINT & cyber"), "scan", "#0ea5e9", "#22c55e"},
        {"security", "Sécurité", "shield", "#ef4444", "#8b5cf6"},
        {"utilities", "Utilitaires", "cpu", "#14b8a6", "#84cc16"},
    };
    return v;
}

const QVector<App>& apps() {
    static const QVector<App> v = {
        {"org.vinegarhq.Sober", L("Roblox (Sober)"), L("Jouez à Roblox sur Linux, avec de meilleures performances"), "games", true},
        {"org.vinegarhq.Vinegar", L("Roblox Studio (Vinegar)"), L("Créez vos propres jeux Roblox avec Roblox Studio"), "games", false},
        {"com.valvesoftware.Steam", "Steam", L("La plus grande plateforme de jeux PC, avec Proton pour les jeux Windows"), "games", true},
        {"com.heroicgameslauncher.hgl", L("Heroic Games Launcher"), L("Vos jeux Epic Games, GOG et Amazon Prime Gaming"), "games", true},
        {"net.lutris.Lutris", "Lutris", L("Battle.net, EA, Ubisoft… tous vos jeux réunis"), "games", false},
        {"com.usebottles.bottles", "Bottles", L("Lancez des jeux et logiciels Windows facilement"), "games", false},
        {"org.prismlauncher.PrismLauncher", L("Prism Launcher"), L("Minecraft Java avec mods et multi-instances"), "games", true},
        {"com.mojang.Minecraft", L("Minecraft (officiel)"), L("Le lanceur officiel de Minecraft Java Edition"), "games", true},
        {"io.mrarm.mcpelauncher", L("Minecraft Bedrock"), L("Jouez à Minecraft Bedrock Edition sur Linux"), "games", false},
        {"net.davidotek.pupgui2", "ProtonUp-Qt", L("Installez Proton-GE et Wine-GE en un clic"), "games", false},
        {"com.vysp3r.ProtonPlus", "ProtonPlus", L("Gérez les versions de Proton et Wine"), "games", false},
        {"io.github.radiolamp.mangojuice", "MangoJuice", L("Configurez l'affichage des FPS (MangoHud)"), "games", false},
        {"io.itch.itch", "itch.io", L("Des milliers de jeux indépendants"), "games", false},
        {"com.valvesoftware.SteamLink", L("Steam Link"), L("Streamez vos jeux depuis un autre PC"), "games", false},
        {"com.moonlight_stream.Moonlight", "Moonlight", L("Jouez en streaming depuis un PC NVIDIA / Sunshine"), "games", false},
        {"dev.lizardbyte.app.Sunshine", "Sunshine", L("Transformez ce PC en serveur de cloud gaming"), "games", false},
        {"sh.ppy.osu", "osu!", L("Le jeu de rythme culte"), "games", false},
        {"org.luanti.luanti", "Luanti", L("Jeu bac à sable façon Minecraft, libre"), "games", false},
        {"net.supertuxkart.SuperTuxKart", "SuperTuxKart", L("Course de karts libre et déjantée"), "games", false},
        {"org.supertuxproject.SuperTux", "SuperTux", L("Plateformes classique avec Tux"), "games", false},
        {"com.play0ad.zeroad", L("0 A.D."), L("Stratégie en temps réel historique"), "games", false},
        {"org.openttd.OpenTTD", "OpenTTD", L("Bâtissez un empire du transport"), "games", false},
        {"com.github.Anuken.Mindustry", "Mindustry", L("Usines, tours de défense et stratégie"), "games", false},
        {"org.xonotic.Xonotic", "Xonotic", L("FPS arena ultra-rapide"), "games", false},
        {"net.veloren.airshipper", "Veloren", L("RPG multijoueur en voxels"), "games", false},
        {"org.libretro.RetroArch", "RetroArch", L("Émulateur tout-en-un pour toutes les consoles rétro"), "emulation", true},
        {"org.DolphinEmu.dolphin-emu", "Dolphin", L("GameCube et Wii en haute définition"), "emulation", false},
        {"net.pcsx2.PCSX2", "PCSX2", L("PlayStation 2"), "emulation", false},
        {"net.rpcs3.RPCS3", "RPCS3", L("PlayStation 3"), "emulation", false},
        {"org.ppsspp.PPSSPP", "PPSSPP", L("PlayStation Portable"), "emulation", false},
        {"info.cemu.Cemu", "Cemu", L("Wii U"), "emulation", false},
        {"net.kuribo64.melonDS", "melonDS", L("Nintendo DS"), "emulation", false},
        {"io.mgba.mGBA", "mGBA", L("Game Boy, Color et Advance"), "emulation", false},
        {"app.xemu.xemu", "xemu", L("Xbox originale"), "emulation", false},
        {"org.flycast.Flycast", "Flycast", L("Dreamcast, Naomi et Atomiswave"), "emulation", false},
        {"com.snes9x.Snes9x", "Snes9x", L("Super Nintendo"), "emulation", false},
        {"org.mamedev.MAME", "MAME", L("Bornes d'arcade"), "emulation", false},
        {"org.scummvm.ScummVM", "ScummVM", L("Jeux d'aventure point & click classiques"), "emulation", false},
        {"org.mozilla.firefox", "Firefox", L("Le navigateur libre, rapide et respectueux de la vie privée"), "internet", true},
        {"com.google.Chrome", L("Google Chrome"), L("Le navigateur web de Google"), "internet", true},
        {"com.brave.Browser", "Brave", L("Navigateur rapide qui bloque publicités et traqueurs"), "internet", true},
        {"com.microsoft.Edge", L("Microsoft Edge"), L("Le navigateur de Microsoft"), "internet", false},
        {"com.opera.Opera", "Opera", L("Navigateur avec VPN intégré"), "internet", false},
        {"com.vivaldi.Vivaldi", "Vivaldi", L("Navigateur ultra-personnalisable"), "internet", false},
        {"app.zen_browser.zen", L("Zen Browser"), L("Navigateur élégant basé sur Firefox"), "internet", false},
        {"io.gitlab.librewolf-community", "LibreWolf", L("Firefox renforcé pour la vie privée"), "internet", false},
        {"org.chromium.Chromium", "Chromium", L("La base libre de Google Chrome"), "internet", false},
        {"org.mozilla.Thunderbird", "Thunderbird", L("Client mail, agenda et contacts"), "internet", false},
        {"org.qbittorrent.qBittorrent", "qBittorrent", L("Client BitTorrent léger et sans publicité"), "internet", false},
        {"com.transmissionbt.Transmission", "Transmission", L("Client BitTorrent simple"), "internet", false},
        {"org.localsend.localsend_app", "LocalSend", L("Partagez des fichiers avec vos appareils (comme AirDrop)"), "internet", false},
        {"com.nextcloud.desktopclient.nextcloud", "Nextcloud", L("Synchronisez vos fichiers avec votre cloud"), "internet", false},
        {"com.dropbox.Client", "Dropbox", L("Stockage en ligne Dropbox"), "internet", false},
        {"org.jdownloader.JDownloader", "JDownloader", L("Gestionnaire de téléchargements"), "internet", false},
        {"org.filezillaproject.Filezilla", "FileZilla", L("Transferts FTP / SFTP"), "internet", false},
        {"com.discordapp.Discord", "Discord", L("Discutez par texte, voix et vidéo avec vos communautés"), "communication", true},
        {"dev.vencord.Vesktop", "Vesktop", L("Discord plus rapide, avec partage d'écran audio"), "communication", false},
        {"com.rtosta.zapzap", L("ZapZap (WhatsApp)"), L("WhatsApp sur votre ordinateur"), "communication", true},
        {"org.telegram.desktop", "Telegram", L("Messagerie rapide et synchronisée"), "communication", false},
        {"org.signal.Signal", "Signal", L("Messagerie chiffrée de bout en bout"), "communication", false},
        {"com.slack.Slack", "Slack", L("Messagerie d'équipe"), "communication", false},
        {"us.zoom.Zoom", "Zoom", L("Visioconférences et réunions"), "communication", false},
        {"com.github.IsmaelMartinez.teams_for_linux", L("Teams for Linux"), L("Client pour Microsoft Teams"), "communication", false},
        {"im.riot.Riot", "Element", L("Messagerie sécurisée et décentralisée (Matrix)"), "communication", false},
        {"com.mattermost.Desktop", "Mattermost", L("Messagerie d'équipe libre"), "communication", false},
        {"com.spotify.Client", "Spotify", L("Musique et podcasts en streaming"), "multimedia", true},
        {"org.videolan.VLC", "VLC", L("Le lecteur qui lit absolument tout"), "multimedia", true},
        {"com.obsproject.Studio", L("OBS Studio"), L("Enregistrement d'écran et streaming Twitch / YouTube"), "multimedia", true},
        {"io.mpv.Mpv", "mpv", L("Lecteur vidéo minimaliste et puissant"), "multimedia", false},
        {"io.github.celluloid_player.Celluloid", "Celluloid", L("Lecteur vidéo moderne basé sur mpv"), "multimedia", false},
        {"org.kde.kdenlive", "Kdenlive", L("Montage vidéo professionnel"), "multimedia", true},
        {"org.shotcut.Shotcut", "Shotcut", L("Éditeur vidéo simple et complet"), "multimedia", false},
        {"org.openshot.OpenShot", "OpenShot", L("Montage vidéo facile"), "multimedia", false},
        {"fr.handbrake.ghb", "HandBrake", L("Convertisseur vidéo"), "multimedia", false},
        {"org.audacityteam.Audacity", "Audacity", L("Enregistrement et édition audio"), "multimedia", false},
        {"tv.kodi.Kodi", "Kodi", L("Centre multimédia pour votre salon"), "multimedia", false},
        {"com.stremio.Stremio", "Stremio", L("Films et séries en streaming"), "multimedia", false},
        {"com.github.iwalton3.jellyfin-media-player", "Jellyfin", L("Lecteur pour votre serveur Jellyfin"), "multimedia", false},
        {"tv.plex.PlexDesktop", "Plex", L("Lecteur pour votre serveur Plex"), "multimedia", false},
        {"io.freetubeapp.FreeTube", "FreeTube", L("YouTube sans publicité ni pistage"), "multimedia", false},
        {"org.nickvision.tubeconverter", "Parabolic", L("Téléchargez des vidéos et de la musique"), "multimedia", false},
        {"org.strawberrymusicplayer.strawberry", "Strawberry", L("Lecteur et gestionnaire de musique"), "multimedia", false},
        {"com.mastermindzh.tidal-hifi", L("TIDAL Hi-Fi"), L("Client pour TIDAL"), "multimedia", false},
        {"com.github.wwmm.easyeffects", L("Easy Effects"), L("Égaliseur et effets audio pour tout le système"), "multimedia", false},
        {"org.ardour.Ardour", "Ardour", L("Studio d'enregistrement numérique (DAW)"), "multimedia", false},
        {"io.lmms.LMMS", "LMMS", L("Composez de la musique électronique"), "multimedia", false},
        {"org.musescore.MuseScore", "MuseScore", L("Écriture de partitions"), "multimedia", false},
        {"org.mixxx.Mixxx", "Mixxx", L("Logiciel de DJ"), "multimedia", false},
        {"org.gimp.GIMP", "GIMP", L("Retouche photo et création graphique"), "graphics", true},
        {"org.kde.krita", "Krita", L("Peinture numérique et illustration"), "graphics", true},
        {"org.inkscape.Inkscape", "Inkscape", L("Dessin vectoriel professionnel"), "graphics", false},
        {"org.blender.Blender", "Blender", L("Modélisation, animation et rendu 3D"), "graphics", true},
        {"com.github.PintaProject.Pinta", "Pinta", L("Dessin et retouche simples, façon Paint.NET"), "graphics", false},
        {"org.kde.kolourpaint", "KolourPaint", L("Le Paint de KDE"), "graphics", false},
        {"org.darktable.Darktable", "darktable", L("Développement de photos RAW"), "graphics", false},
        {"com.rawtherapee.RawTherapee", "RawTherapee", L("Traitement de photos RAW"), "graphics", false},
        {"org.kde.digikam", "digiKam", L("Gestion de photothèque"), "graphics", false},
        {"org.upscayl.Upscayl", "Upscayl", L("Agrandissez vos images grâce à l'IA"), "graphics", false},
        {"org.freecad.FreeCAD", "FreeCAD", L("Conception 3D paramétrique (CAO)"), "graphics", false},
        {"com.ultimaker.cura", L("UltiMaker Cura"), L("Préparez vos impressions 3D"), "graphics", false},
        {"com.orama_interactive.Pixelorama", "Pixelorama", L("Pixel art et animations"), "graphics", false},
        {"org.synfig.SynfigStudio", L("Synfig Studio"), L("Animation 2D"), "graphics", false},
        {"net.scribus.Scribus", "Scribus", L("Mise en page et PAO"), "graphics", false},
        {"com.icons8.Lunacy", "Lunacy", L("Design d'interfaces gratuit, alternative à Figma"), "graphics", false},
        {"org.libreoffice.LibreOffice", "LibreOffice", L("Suite bureautique complète compatible Office"), "office", true},
        {"org.onlyoffice.desktopeditors", "ONLYOFFICE", L("Documents, tableurs et présentations façon Office"), "office", false},
        {"com.wps.Office", L("WPS Office"), L("Suite bureautique très proche de Microsoft Office"), "office", false},
        {"md.obsidian.Obsidian", "Obsidian", L("Prise de notes en Markdown, reliées entre elles"), "office", true},
        {"com.logseq.Logseq", "Logseq", L("Notes et tâches en plan"), "office", false},
        {"net.cozic.joplin_desktop", "Joplin", L("Notes et listes synchronisées"), "office", false},
        {"io.github.alainm23.planify", "Planify", L("Listes de tâches et projets"), "office", false},
        {"org.zotero.Zotero", "Zotero", L("Gérez vos sources et bibliographies"), "office", false},
        {"com.github.xournalpp.xournalpp", "Xournal++", L("Notes manuscrites et annotation de PDF"), "office", false},
        {"com.calibre_ebook.calibre", "Calibre", L("Bibliothèque de livres numériques"), "office", false},
        {"com.github.johnfactotum.Foliate", "Foliate", L("Liseuse de livres numériques"), "office", false},
        {"org.kde.okular", "Okular", L("Lecteur de PDF et de documents"), "office", false},
        {"com.visualstudio.code", L("Visual Studio Code"), L("L'éditeur de code de Microsoft"), "development", true},
        {"com.vscodium.codium", "VSCodium", L("VS Code sans télémétrie"), "development", false},
        {"dev.zed.Zed", "Zed", L("Éditeur de code ultra-rapide"), "development", false},
        {"com.sublimetext.three", L("Sublime Text"), L("Éditeur de texte élégant"), "development", false},
        {"com.jetbrains.IntelliJ-IDEA-Community", L("IntelliJ IDEA CE"), L("IDE Java et Kotlin"), "development", false},
        {"com.jetbrains.PyCharm-Community", L("PyCharm CE"), L("IDE Python"), "development", false},
        {"com.google.AndroidStudio", L("Android Studio"), L("Développez des applications Android"), "development", false},
        {"io.github.shiftey.Desktop", L("GitHub Desktop"), L("Git en toute simplicité"), "development", false},
        {"com.axosoft.GitKraken", "GitKraken", L("Client Git graphique"), "development", false},
        {"org.gnome.meld", "Meld", L("Comparez fichiers et dossiers"), "development", false},
        {"io.dbeaver.DBeaverCommunity", "DBeaver", L("Client universel de bases de données"), "development", false},
        {"com.getpostman.Postman", "Postman", L("Testez et documentez vos API"), "development", false},
        {"com.usebruno.Bruno", "Bruno", L("Client d'API libre et hors ligne"), "development", false},
        {"io.podman_desktop.PodmanDesktop", L("Podman Desktop"), L("Gérez vos conteneurs graphiquement"), "development", false},
        {"org.godotengine.Godot", "Godot", L("Moteur de jeux 2D et 3D libre"), "development", true},
        {"com.unity.UnityHub", L("Unity Hub"), L("Le moteur de jeux Unity"), "development", false},
        {"cc.arduino.IDE2", L("Arduino IDE"), L("Programmez vos cartes Arduino"), "development", false},
        {"io.neovim.nvim", "Neovim", L("L'éditeur Vim modernisé"), "development", false},
        {"com.jeffser.Alpaca", "Alpaca", L("Discutez avec des IA qui tournent sur votre PC (Ollama)"), "ai", true},
        {"io.gpt4all.gpt4all", "GPT4All", L("Assistant IA local et privé"), "ai", false},
        {"io.github.qwersyk.Newelle", "Newelle", L("Assistant IA connecté à votre bureau"), "ai", false},
        {"net.mkiol.SpeechNote", L("Speech Note"), L("Dictée vocale, lecture et traduction hors ligne"), "ai", false},
        {"org.stellarium.Stellarium", "Stellarium", L("Un planétarium sur votre écran"), "education", true},
        {"org.kde.gcompris", "GCompris", L("Plus de 100 activités éducatives pour enfants"), "education", false},
        {"net.ankiweb.Anki", "Anki", L("Mémorisez tout avec les cartes à répétition"), "education", false},
        {"org.geogebra.GeoGebra", "GeoGebra", L("Mathématiques : géométrie, algèbre, graphiques"), "education", false},
        {"edu.mit.Scratch", "Scratch", L("Apprenez à programmer en vous amusant"), "education", false},
        {"org.tuxpaint.Tuxpaint", L("Tux Paint"), L("Dessin pour les enfants"), "education", false},
        {"org.kde.marble", "Marble", L("Globe virtuel et atlas"), "education", false},
        {"org.kde.kalzium", "Kalzium", L("Le tableau périodique des éléments"), "education", false},
        {"com.github.flxzt.rnote", "Rnote", L("Notes manuscrites et croquis au stylet"), "education", false},
        {"org.wireshark.Wireshark", "Wireshark", L("Analyse du trafic réseau, paquet par paquet"), "osint", true},
        {"org.zaproxy.ZAP", "ZAP", L("Audit de sécurité des sites web (OWASP)"), "osint", false},
        {"org.ghidra_sre.Ghidra", "Ghidra", L("Rétro-ingénierie de programmes (NSA, libre)"), "osint", false},
        {"net.werwolv.ImHex", "ImHex", L("Éditeur hexadécimal pour analyser des fichiers"), "osint", false},
        {"org.angryip.ipscan", L("Angry IP Scanner"), L("Scanner rapide de réseau local"), "osint", false},
        {"fr.romainvigier.MetadataCleaner", L("Metadata Cleaner"), L("Supprime les métadonnées de vos fichiers"), "osint", false},
        {"org.onionshare.OnionShare", "OnionShare", L("Partage de fichiers anonyme via Tor"), "osint", false},
        {"com.jgraph.drawio.desktop", "draw.io", L("Cartes de liens et schémas d'enquête"), "osint", false},
        {"org.kde.kleopatra", "Kleopatra", L("Chiffrement et signatures GPG"), "osint", false},
        {"org.cryptomator.Cryptomator", "Cryptomator", L("Coffres chiffrés pour vos fichiers"), "osint", false},
        {"org.gephi.Gephi", "Gephi", L("Graphes de liens entre personnes, comptes et domaines"), "osint", true},
        {"org.qgis.qgis", "QGIS", L("Cartographie et géolocalisation (GEOINT)"), "osint", false},
        {"com.google.EarthPro", L("Google Earth Pro"), L("Images satellite, historique et mesures pour la géolocalisation"), "osint", false},
        {"net.giuspen.cherrytree", "CherryTree", L("Carnet d'enquête hiérarchique, chiffrable"), "osint", false},
        {"org.sqlitebrowser.sqlitebrowser", L("DB Browser for SQLite"), L("Ouvrez les bases SQLite (navigateurs, applis, téléphones)"), "osint", false},
        {"re.rizin.cutter", "Cutter", L("Rétro-ingénierie graphique (Rizin)"), "osint", false},
        {"org.kde.okteta", "Okteta", L("Éditeur hexadécimal de KDE"), "osint", false},
        {"dev.geopjr.Collision", "Collision", L("Vérifie les empreintes MD5 / SHA d'un fichier"), "osint", false},
        {"com.github.tenderowl.frog", "Frog", L("Copie le texte d'une capture d'écran (OCR)"), "osint", false},
        {"com.belmoussaoui.Decoder", "Decoder", L("Lit et crée des QR codes"), "osint", false},
        {"com.bitwarden.desktop", "Bitwarden", L("Gestionnaire de mots de passe"), "security", true},
        {"org.keepassxc.KeePassXC", "KeePassXC", L("Coffre-fort de mots de passe hors ligne"), "security", false},
        {"me.proton.Pass", L("Proton Pass"), L("Mots de passe et alias e-mail"), "security", false},
        {"com.protonvpn.www", L("Proton VPN"), L("VPN gratuit et sans publicité"), "security", false},
        {"org.torproject.torbrowser-launcher", L("Tor Browser"), L("Naviguez de façon anonyme"), "security", false},
        {"net.mullvad.MullvadBrowser", L("Mullvad Browser"), L("Navigateur anti-pistage"), "security", false},
        {"com.belmoussaoui.Authenticator", "Authenticator", L("Codes de double authentification (2FA)"), "security", false},
        {"com.github.tchx84.Flatseal", "Flatseal", L("Gérez les permissions des applications"), "utilities", true},
        {"io.github.flattool.Warehouse", "Warehouse", L("Gérez finement vos applications Flatpak"), "utilities", false},
        {"io.missioncenter.MissionCenter", L("Mission Center"), L("Processeur, mémoire, disque et GPU en direct"), "utilities", true},
        {"net.nokyan.Resources", "Resources", L("Moniteur système moderne"), "utilities", false},
        {"com.leinardi.gwe", "GreenWithEnvy", L("Overclocking et ventilateurs des cartes NVIDIA"), "utilities", false},
        {"org.openrgb.OpenRGB", "OpenRGB", L("Contrôlez les LED RGB de votre PC"), "utilities", false},
        {"org.freedesktop.Piper", "Piper", L("Configurez votre souris gaming"), "utilities", false},
        {"io.github.peazip.PeaZip", "PeaZip", L("Compression et extraction d'archives"), "utilities", false},
        {"org.kde.filelight", "Filelight", L("Visualisez ce qui occupe votre disque"), "utilities", false},
        {"org.bleachbit.BleachBit", "BleachBit", L("Nettoyez fichiers temporaires et traces"), "utilities", false},
        {"com.github.qarmin.czkawka", "Czkawka", L("Trouvez les fichiers en double"), "utilities", false},
        {"it.mijorus.gearlever", L("Gear Lever"), L("Gérez vos fichiers AppImage"), "utilities", false},
        {"io.gitlab.adhami3310.Impression", "Impression", L("Créez des clés USB démarrables"), "utilities", false},
        {"org.raspberrypi.rpi-imager", L("Raspberry Pi Imager"), L("Installez un système sur Raspberry Pi"), "utilities", false},
        {"org.gnome.Boxes", "Boxes", L("Machines virtuelles en toute simplicité"), "utilities", false},
        {"org.gnome.World.PikaBackup", L("Pika Backup"), L("Sauvegardez vos fichiers en un clic, sur disque externe ou en ligne"), "utilities", true},
        {"io.github.dvlv.boxbuddyrs", "BoxBuddy", L("Gérez vos conteneurs Distrobox (logiciels d'autres distributions)"), "utilities", false},
        {"com.rustdesk.RustDesk", "RustDesk", L("Bureau à distance libre"), "utilities", false},
        {"com.anydesk.Anydesk", "AnyDesk", L("Bureau à distance"), "utilities", false},
        {"io.openrct2.OpenRCT2", "OpenRCT2", L("Construisez et gérez votre parc d'attractions"), "games", false},
        {"org.openmw.OpenMW", "OpenMW", L("Moteur libre pour jouer à Morrowind"), "games", false},
        {"com.github.k4zmu2a.spacecadetpinball", L("Space Cadet Pinball"), L("Le flipper culte, en version libre"), "games", false},
        {"net.openra.OpenRA", "OpenRA", L("Stratégie en temps réel façon années 90 (C&C, Dune 2000)"), "games", false},
        {"io.github.endless_sky.endless_sky", L("Endless Sky"), L("Exploration spatiale, commerce et combats"), "games", false},
        {"net.wz2100.wz2100", L("Warzone 2100"), L("Stratégie en temps réel post-apocalyptique"), "games", false},
        {"tw.ddnet.ddnet", "DDraceNetwork", L("Course coopérative multijoueur en 2D"), "games", false},
        {"org.zdoom.GZDoom", "GZDoom", L("Moteur moderne pour les jeux Doom et leurs mods"), "games", false},
        {"com.atlauncher.ATLauncher", "ATLauncher", L("Lanceur Minecraft avec des centaines de modpacks"), "games", false},
        {"net.runelite.RuneLite", "RuneLite", L("Client amélioré pour Old School RuneScape"), "games", false},
        {"com.etlegacy.ETLegacy", L("ET: Legacy"), L("Jeu de tir en équipe Wolfenstein: Enemy Territory"), "games", false},
        {"net.sourceforge.ExtremeTuxRacer", L("Extreme Tux Racer"), L("Dévalez les pentes avec Tux"), "games", false},
        {"com.teeworlds.Teeworlds", "Teeworlds", L("Jeu de tir multijoueur en 2D rapide et fun"), "games", false},
        {"org.azahar_emu.Azahar", "Azahar", L("Émulateur Nintendo 3DS"), "emulation", false},
        {"io.github.ryubing.Ryujinx", "Ryujinx", L("Émulateur Nintendo Switch"), "emulation", false},
        {"net.shadps4.shadPS4", "shadPS4", L("Émulateur PlayStation 4 (expérimental)"), "emulation", false},
        {"com.github.Rosalie241.RMG", L("Rosalie's Mupen GUI"), L("Émulateur Nintendo 64"), "emulation", false},
        {"org.gnome.Epiphany", L("Web (Epiphany)"), L("Navigateur léger et simple"), "internet", false},
        {"io.github.ungoogled_software.ungoogled_chromium", L("Ungoogled Chromium"), L("Chromium sans les services Google"), "internet", false},
        {"de.haeckerfelix.Fragments", "Fragments", L("Client BitTorrent simple et élégant"), "internet", false},
        {"org.kde.falkon", "Falkon", L("Navigateur léger de KDE"), "internet", false},
        {"org.squidowl.halloy", "Halloy", L("Client IRC moderne"), "communication", false},
        {"chat.revolt.RevoltDesktop", "Revolt", L("Alternative libre à Discord"), "communication", false},
        {"com.viber.Viber", "Viber", L("Messages et appels gratuits"), "communication", false},
        {"org.kde.neochat", "NeoChat", L("Client Matrix de KDE"), "communication", false},
        {"dev.geopjr.Tuba", "Tuba", L("Client Mastodon et Fediverse"), "communication", false},
        {"im.fluffychat.Fluffychat", "FluffyChat", L("Messagerie Matrix simple et colorée"), "communication", false},
        {"org.jitsi.jitsi-meet", L("Jitsi Meet"), L("Visioconférences libres et chiffrées"), "communication", false},
        {"io.github.seadve.Kooha", "Kooha", L("Enregistreur d'écran ultra simple"), "multimedia", false},
        {"com.github.rafostar.Clapper", "Clapper", L("Lecteur vidéo moderne"), "multimedia", false},
        {"org.kde.elisa", "Elisa", L("Lecteur de musique de KDE"), "multimedia", false},
        {"org.kde.haruna", "Haruna", L("Lecteur vidéo de KDE (basé sur mpv)"), "multimedia", false},
        {"com.github.neithern.g4music", "Gapless", L("Lecteur de musique sans coupure entre les titres"), "multimedia", false},
        {"org.tenacityaudio.Tenacity", "Tenacity", L("Éditeur audio multipiste"), "multimedia", false},
        {"io.bassi.Amberol", "Amberol", L("Lecteur de musique minimaliste"), "multimedia", false},
        {"org.fooyin.fooyin", "fooyin", L("Lecteur audio personnalisable pour grandes collections"), "multimedia", false},
        {"io.github.jliljebl.Flowblade", "Flowblade", L("Montage vidéo non linéaire"), "multimedia", false},
        {"org.pitivi.Pitivi", "Pitivi", L("Montage vidéo simple"), "multimedia", false},
        {"com.github.KRTirtho.Spotube", "Spotube", L("Client musical libre, sans publicité"), "multimedia", false},
        {"com.github.libresprite.LibreSprite", "LibreSprite", L("Pixel art et animations de sprites"), "graphics", false},
        {"com.boxy_svg.BoxySVG", L("Boxy SVG"), L("Éditeur de dessins vectoriels SVG"), "graphics", false},
        {"com.github.huluti.Curtail", "Curtail", L("Compresse vos images sans perte visible"), "graphics", false},
        {"org.kde.gwenview", "Gwenview", L("Visionneuse d'images de KDE"), "graphics", false},
        {"com.github.maoschanz.drawing", "Dessin", L("Logiciel de dessin simple"), "graphics", false},
        {"org.gnome.Loupe", "Loupe", L("Visionneuse d'images rapide"), "graphics", false},
        {"org.gnome.Evolution", "Evolution", L("Courriel, agenda et contacts"), "office", false},
        {"io.github.mrvladus.List", "Errands", L("Listes de tâches"), "office", false},
        {"com.notesnook.Notesnook", "Notesnook", L("Notes chiffrées de bout en bout"), "office", false},
        {"net.xmind.XMind", "Xmind", L("Cartes mentales et brainstorming"), "office", false},
        {"org.kde.ghostwriter", "Ghostwriter", L("Écriture Markdown sans distraction"), "office", false},
        {"org.gnome.TextEditor", L("Éditeur de texte"), L("Éditeur de texte simple"), "office", false},
        {"io.typora.Typora", "Typora", L("Éditeur Markdown en direct"), "office", false},
        {"org.standardnotes.standardnotes", L("Standard Notes"), L("Notes chiffrées et synchronisées"), "office", false},
        {"org.gnome.Calendar", "Agenda", L("Calendrier simple et clair"), "office", false},
        {"org.freeplane.App", "Freeplane", L("Cartes mentales avancées"), "office", false},
        {"org.kde.kate", "Kate", L("Éditeur de code avancé de KDE"), "development", false},
        {"com.github.marhkb.Pods", "Pods", L("Gérez vos conteneurs Podman"), "development", false},
        {"me.iepure.devtoolbox", L("Dev Toolbox"), L("Encodeurs, formateurs et outils du développeur"), "development", false},
        {"io.httpie.Httpie", "HTTPie", L("Testez vos API facilement"), "development", false},
        {"com.mongodb.Compass", L("MongoDB Compass"), L("Interface graphique pour MongoDB"), "development", false},
        {"rest.insomnia.Insomnia", "Insomnia", L("Client API REST et GraphQL"), "development", false},
        {"re.sonny.Workbench", "Workbench", L("Prototypage d'interfaces GTK"), "development", false},
        {"org.kde.kdevelop", "KDevelop", L("EDI complet pour C++, Python…"), "development", false},
        {"com.jetbrains.WebStorm", "WebStorm", L("EDI JavaScript et TypeScript"), "development", false},
        {"com.jetbrains.CLion", "CLion", L("EDI C et C++"), "development", false},
        {"ai.jan.Jan", "Jan", L("Assistant IA qui tourne sur votre PC, hors ligne"), "ai", false},
        {"org.kde.kstars", "KStars", L("Planétarium et astronomie"), "education", false},
        {"org.kde.ktouch", "KTouch", L("Apprenez à taper au clavier"), "education", false},
        {"net.sourceforge.Klavaro", "Klavaro", L("Cours de dactylographie"), "education", false},
        {"org.kde.parley", "Parley", L("Révisez votre vocabulaire"), "education", false},
        {"org.kde.minuet", "Minuet", L("Éducation musicale et oreille"), "education", false},
        {"io.github.vikdevelop.SaveDesktop", "SaveDesktop", L("Sauvegardez et restaurez votre personnalisation du bureau"), "utilities", false},
        {"com.github.hluk.copyq", "CopyQ", L("Historique du presse-papiers"), "utilities", false},
        {"org.gnome.DejaDup", L("Déjà Dup"), L("Sauvegardes simples et chiffrées"), "utilities", false},
        {"com.github.ADBeveridge.Raider", "Raider", L("Supprime définitivement vos fichiers"), "utilities", false},
        {"io.github.pwr_solaar.solaar", "Solaar", L("Souris et claviers Logitech"), "utilities", false},
        {"org.gnome.Calculator", "Calculatrice", L("Calculatrice scientifique"), "utilities", false},
        {"org.kde.isoimagewriter", L("ISO Image Writer"), L("Écrivez une ISO sur clé USB"), "utilities", false},
        {"org.gnome.baobab", L("Analyseur de disque"), L("Voyez ce qui prend de la place"), "utilities", false},
        {"io.github.giantpinkrobots.flatsweep", "Flatsweep", L("Nettoie les restes d'applications désinstallées"), "utilities", false},
        {"page.codeberg.libre_menu_editor.LibreMenuEditor", L("Éditeur de menu"), L("Modifiez les entrées du menu des applications"), "utilities", false},
        {"org.gnome.World.Secrets", "Secrets", L("Gestionnaire de mots de passe (KeePass)"), "security", false},
        {"io.ente.auth", L("Ente Auth"), L("Codes de double authentification, sauvegardés et chiffrés"), "security", false},
        {"com.yubico.yubioath", L("Yubico Authenticator"), L("Codes 2FA avec une clé YubiKey"), "security", false},
        {"com.belmoussaoui.Obfuscate", "Obfuscate", L("Floutez les infos sensibles d'une capture"), "security", false},
        // ── Lot A (IDs vérifiés sur Flathub le 2026-12-06)
        {"net.retrodeck.retrodeck", "RetroDECK", L("Menu façon console (ES-DE) pour tous vos émulateurs"), "emulation", true},
        {"com.steamgriddb.steam-rom-manager", L("Steam ROM Manager"), L("Ajoute vos jeux rétro à Steam, avec leurs jaquettes"), "emulation", false},
        {"io.github.Faugus.faugus-launcher", L("Faugus Launcher"), L("Lanceur simple de jeux Windows avec Proton"), "games", false},
        {"io.github.antimicrox.antimicrox", "AntiMicroX", L("Utilisez une manette comme clavier et souris"), "games", false},
        {"io.github.ilya_zlobintsev.LACT", "LACT", L("Réglages et surveillance de la carte graphique (AMD, NVIDIA, Intel)"), "games", false},
        {"org.kde.knights", "Knights", L("Jeu d'échecs de KDE, seul ou contre l'ordinateur"), "games", false},
        {"org.gnome.Aisleriot", "Aisleriot", L("Solitaires : Klondike, FreeCell et plus de 80 autres"), "games", false},
        {"net.blockbench.Blockbench", "Blockbench", L("Modèles 3D low-poly pour Minecraft et Roblox"), "graphics", false},
        {"org.flameshot.Flameshot", "Flameshot", L("Captures d'écran annotées (flèches, texte, flou)"), "graphics", false},
        {"com.github.finefindus.eyedropper", "Eyedropper", L("Pipette : la couleur de n'importe quel pixel de l'écran"), "graphics", false},
        {"fr.natron.Natron", "Natron", L("Compositing et effets visuels par nœuds"), "graphics", false},
        {"org.kicad.KiCad", "KiCad", L("Schémas électroniques et circuits imprimés"), "graphics", false},
        {"org.openscad.OpenSCAD", "OpenSCAD", L("Modélisation 3D par code, idéale pour l'impression 3D"), "graphics", false},
        {"com.sweethome3d.Sweethome3d", L("Sweet Home 3D"), L("Aménagez votre logement en 2D et en 3D"), "graphics", false},
        {"org.librecad.librecad", "LibreCAD", L("Dessin technique 2D (DAO), compatible DXF"), "graphics", false},
        {"org.gnome.gitlab.YaLTeR.VideoTrimmer", L("Video Trimmer"), L("Coupez le début et la fin d'une vidéo, sans la recompresser"), "multimedia", false},
        {"com.bitwig.BitwigStudio", L("Bitwig Studio"), L("Studio de musique professionnel (payant, version d'essai)"), "multimedia", false},
        {"org.hydrogenmusic.Hydrogen", "Hydrogen", L("Boîte à rythmes et séquenceur de batterie"), "multimedia", false},
        {"org.rncbc.qpwgraph", "qpwgraph", L("Branchez à la souris les entrées et sorties audio (PipeWire)"), "multimedia", false},
        {"de.haeckerfelix.Shortwave", "Shortwave", L("Des milliers de radios du monde entier"), "multimedia", false},
        {"org.kde.kasts", "Kasts", L("Écoutez et téléchargez vos podcasts"), "multimedia", false},
        {"org.ferdium.Ferdium", "Ferdium", L("Toutes vos messageries web dans une seule fenêtre"), "communication", false},
        {"network.loki.Session", "Session", L("Messagerie chiffrée sans numéro de téléphone"), "communication", false},
        {"io.gitlab.news_flash.NewsFlash", "NewsFlash", L("Lecteur de flux RSS rapide et soigné"), "internet", false},
        {"com.github.zocker_160.SyncThingy", L("Syncthing (SyncThingy)"), L("Synchronisez vos dossiers entre vos appareils, sans cloud"), "internet", false},
        {"com.hunterwittenborn.Celeste", "Celeste", L("Synchronisation avec Google Drive, Dropbox, OneDrive…"), "internet", false},
        {"org.remmina.Remmina", "Remmina", L("Bureau à distance (RDP, VNC, SSH)"), "internet", false},
        {"app.organicmaps.desktop", L("Organic Maps"), L("Cartes hors ligne, sans pistage"), "internet", false},
        {"com.github.jeromerobert.pdfarranger", L("PDF Arranger"), L("Fusionnez, découpez et réorganisez des PDF"), "office", false},
        {"org.kde.skanpage", "Skanpage", L("Numérisez des documents en PDF de plusieurs pages"), "office", false},
        {"org.kde.kmymoney", "KMyMoney", L("Gérez vos comptes et votre budget"), "office", false},
        {"org.kde.merkuro", "Merkuro", L("Agenda, contacts et tâches de KDE"), "office", false},
        {"org.texstudio.TeXstudio", "TeXstudio", L("Éditeur LaTeX complet, avec aperçu"), "education", false},
        {"org.thonny.Thonny", "Thonny", L("Apprendre Python simplement, pas à pas"), "education", false},
        {"org.kiwix.desktop", "Kiwix", L("Wikipédia et d'autres sites, entièrement hors ligne"), "education", false},
        {"com.gitlab.davem.ClamTk", "ClamTk", L("Antivirus ClamAV pour analyser fichiers et clés USB"), "security", false},
        {"dev.deedles.Trayscale", "Trayscale", L("Tailscale (réseau privé entre vos appareils) dans la barre des tâches"), "security", false},
        {"io.github.jonmagon.kdiskmark", "KDiskMark", L("Mesurez la vitesse de vos disques"), "utilities", false},
        {"io.github.thetumultuousunicornofdarkness.cpu-x", "CPU-X", L("Tout sur votre processeur, carte mère et mémoire"), "utilities", false},
    };
    return v;
}

const QVector<Pack>& packs() {
    static const QVector<Pack> v = {
        {"roblox", L("Pack Roblox & Minecraft"), L("Roblox, Roblox Studio, Minecraft (Java, Bedrock, Prism), Luanti et Blockbench"), "cube", "#ef4444", "#22c55e", QStringList{"org.vinegarhq.Sober", "org.vinegarhq.Vinegar", "com.mojang.Minecraft", "org.prismlauncher.PrismLauncher", "io.mrarm.mcpelauncher", "org.luanti.luanti", "net.blockbench.Blockbench"}, ""},
        {"gaming", L("Pack Gaming"), L("Steam, Heroic, Lutris, Bottles, ProtonUp-Qt + GameMode, MangoHud et manettes"), "gamepad", "#f43f5e", "#8b5cf6", QStringList{"com.valvesoftware.Steam", "com.heroicgameslauncher.hgl", "net.lutris.Lutris", "com.usebottles.bottles", "net.davidotek.pupgui2", "io.github.radiolamp.mangojuice"}, "gaming"},
        {"emulation", L("Pack Émulation"), L("RetroDECK, RetroArch, Dolphin, PCSX2, RPCS3, PPSSPP, Cemu, melonDS, mGBA + Steam ROM Manager"), "joystick", "#f97316", "#eab308", QStringList{"net.retrodeck.retrodeck", "com.steamgriddb.steam-rom-manager", "org.libretro.RetroArch", "org.DolphinEmu.dolphin-emu", "net.pcsx2.PCSX2", "net.rpcs3.RPCS3", "org.ppsspp.PPSSPP", "info.cemu.Cemu", "net.kuribo64.melonDS", "io.mgba.mGBA"}, ""},
        {"streamer", L("Pack Streamer"), L("OBS Studio, Discord, Vesktop, Easy Effects et Kdenlive"), "video", "#8b5cf6", "#ec4899", QStringList{"com.obsproject.Studio", "com.discordapp.Discord", "dev.vencord.Vesktop", "com.github.wwmm.easyeffects", "org.kde.kdenlive"}, ""},
        {"creator", L("Pack Créateur"), L("GIMP, Krita, Inkscape, Blender, Kdenlive, Audacity et Flameshot"), "palette", "#d946ef", "#f97316", QStringList{"org.gimp.GIMP", "org.kde.krita", "org.inkscape.Inkscape", "org.blender.Blender", "org.kde.kdenlive", "org.audacityteam.Audacity", "org.flameshot.Flameshot"}, ""},
        {"dev", L("Pack Développeur"), L("VS Code, GitHub Desktop, DBeaver, Postman + git, compilateurs, Python, Java"), "code", "#6366f1", "#22d3ee", QStringList{"com.visualstudio.code", "io.github.shiftey.Desktop", "io.dbeaver.DBeaverCommunity", "com.getpostman.Postman"}, "dev"},
        {"student", L("Pack Étudiant"), L("LibreOffice, Zotero, Anki, Xournal++, Obsidian, GeoGebra, Kiwix et PDF Arranger"), "book", "#eab308", "#22c55e", QStringList{"org.libreoffice.LibreOffice", "org.zotero.Zotero", "net.ankiweb.Anki", "com.github.xournalpp.xournalpp", "md.obsidian.Obsidian", "org.geogebra.GeoGebra", "org.kiwix.desktop", "com.github.jeromerobert.pdfarranger"}, ""},
        {"office", L("Pack Bureau"), L("LibreOffice, Thunderbird, Obsidian, Bitwarden, PDF Arranger, Skanpage + polices Microsoft"), "file", "#10b981", "#0ea5e9", QStringList{"org.libreoffice.LibreOffice", "org.mozilla.Thunderbird", "md.obsidian.Obsidian", "com.bitwarden.desktop", "com.github.jeromerobert.pdfarranger", "org.kde.skanpage"}, "ms-fonts"},
        {"privacy", L("Pack Vie privée"), L("Bitwarden, Proton VPN, Tor Browser, Signal + pare-feu activé"), "shield", "#ef4444", "#8b5cf6", QStringList{"com.bitwarden.desktop", "com.protonvpn.www", "org.torproject.torbrowser-launcher", "org.signal.Signal"}, "firewall"},
        {"osint", L("Pack OSINT"), L("Gephi, QGIS, Google Earth, CherryTree, Wireshark, Tor + 130 outils en ligne de commande (bbot, sherlock, maigret…)"), "scan", "#0ea5e9", "#22c55e", QStringList{"org.wireshark.Wireshark", "org.gephi.Gephi", "org.qgis.qgis", "com.google.EarthPro", "net.giuspen.cherrytree", "org.sqlitebrowser.sqlitebrowser", "fr.romainvigier.MetadataCleaner", "org.onionshare.OnionShare", "com.jgraph.drawio.desktop", "org.torproject.torbrowser-launcher", "com.github.tenderowl.frog"}, "osint"},
        {"ai", L("Pack IA locale"), L("Alpaca (Ollama), GPT4All et Speech Note — tout tourne sur votre PC"), "sparkles", "#a855f7", "#ec4899", QStringList{"com.jeffser.Alpaca", "io.gpt4all.gpt4all", "net.mkiol.SpeechNote"}, ""},
    };
    return v;
}

const QVector<Tool>& tools() {
    static const QVector<Tool> v = {
        {"install", L("Installer Nébula OS"), L("Installez le système sur votre disque dur"), "drive", "#8b5cf6", "#22d3ee", "system", "", "install-debian || pkexec calamares", true},
        {"update", L("Tout mettre à jour"), L("Système, pilotes et applications en une seule fois"), "refresh", "#8b5cf6", "#22d3ee", "system", "update-all", "", false},
        {"undo-update", L("Annuler une mise à jour"), L("Revient au système d'avant la dernière mise à jour, sans toucher à vos fichiers"), "history", "#f43f5e", "#f59e0b", "system", "snapshot-undo", "", false},
        {"report", L("Signaler un problème"), L("Rapport anonyme sur le Bureau, à joindre à une demande d'aide"), "lifebuoy", "#0ea5e9", "#8b5cf6", "system", "report", "", false},
        {"restore-point", L("Créer un point de restauration"), L("Photographie le système maintenant, pour pouvoir y revenir"), "shield", "#22c55e", "#14b8a6", "system", "snapshot-create", "", false},
        {"clean", L("Nettoyer le système"), L("Libère de l'espace : caches, paquets et runtimes inutiles"), "eraser", "#14b8a6", "#22d3ee", "system", "clean", "", false},
        {"firmware", L("Mise à jour des firmwares"), L("BIOS, SSD, docks… via LVFS (fwupd)"), "chip", "#64748b", "#22d3ee", "system", "", "fwupdmgr refresh --force; fwupdmgr get-updates; fwupdmgr update -y --no-reboot-check", false},
        {"taskmgr", L("Gestionnaire des tâches"), L("Processus, mémoire, processeur, réseau… (Ctrl+Maj+Échap)"), "activity", "#22c55e", "#0ea5e9", "system", "", "setsid -f plasma-systemmonitor >/dev/null 2>&1", false},
        {"files", L("Explorateur de fichiers"), L("Documents, Images, Musique, Vidéos, Téléchargements (Meta+E)"), "folder", "#f59e0b", "#ef4444", "system", "", "setsid -f dolphin \"$HOME\" >/dev/null 2>&1", false},
        {"terminal-images", L("Images dans le terminal"), L("Commandes img, gif, vid, qrc, fond et palette : le mode d'emploi"), "image", "#ec4899", "#8b5cf6", "system", "", "setsid -f konsole --hold -e terminal-aide >/dev/null 2>&1", false},
        {"kernel", L("Noyau Linux récent"), L("Noyau des backports Debian : meilleur support du matériel récent"), "layers", "#6366f1", "#d946ef", "system", "kernel-backports", "", false},
        {"performance", L("Mode performance"), L("Bascule le processeur en mode performances maximales"), "zap", "#f59e0b", "#ef4444", "system", "", "powerprofilesctl set performance && powerprofilesctl get", false},
        {"battery", L("Mode économie"), L("Prolonge l'autonomie sur portable"), "battery", "#22c55e", "#14b8a6", "system", "", "powerprofilesctl set power-saver && powerprofilesctl get", false},
        {"zram", L("Mémoire compressée"), L("Plus de RAM disponible grâce à la compression (zram)"), "cpu", "#0ea5e9", "#22c55e", "system", "zram", "", false},
        {"firewall", "Pare-feu", L("Déjà actif par défaut : réapplique les règles de protection"), "shield", "#f43f5e", "#f97316", "system", "firewall", "", false},
        {"backup", "Sauvegardes", L("Timeshift : revenez en arrière en cas de problème"), "history", "#f59e0b", "#f43f5e", "system", "backup", "", false},
        {"theme", L("Clair / sombre"), L("Bascule entre le thème Nébula sombre et Breeze clair"), "moon", "#a78bfa", "#f472b6", "system", "", "if grep -q 'ColorScheme=Nebula' ~/.config/kdeglobals 2>/dev/null; then plasma-apply-colorscheme BreezeLight; else plasma-apply-colorscheme Nebula; fi", false},
        {"repair", L("Réparer Flatpak"), L("Répare les installations et ajoute Flathub"), "wrench", "#64748b", "#8b5cf6", "system", "", "flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo && flatpak repair --user && flatpak update --appstream --user", false},
        {"vault", L("Coffres-forts chiffrés"), L("Plasma Vault : des dossiers protégés par mot de passe (préinstallé, retirable)"), "lock", "#6366f1", "#22d3ee", "system", "vault", "", false},
        {"opensnitch", "OpenSnitch", L("Pare-feu applicatif : vous décidez quel programme a le droit d'aller sur Internet"), "shield", "#ef4444", "#f59e0b", "system", "opensnitch", "", false},
        {"doctor", L("Nébula Docteur"), L("Vérifie disque, paquets, Flatpak et services, puis propose les réparations (rien n'est forcé)"), "lifebuoy", "#22c55e", "#0ea5e9", "system", "doctor", "", false},
        {"health", L("Santé batterie et disques"), L("Usure de la batterie et état SMART de chaque disque"), "activity", "#f59e0b", "#22c55e", "system", "health", "", false},
        {"photorec", L("Récupérer des fichiers effacés"), L("PhotoRec et TestDisk : photos, documents et partitions perdus"), "history", "#0ea5e9", "#a855f7", "system", "photorec", "", false},
        {"help-center", L("Centre d'aide"), L("Les réponses aux questions courantes, disponibles sans Internet"), "help", "#0ea5e9", "#22d3ee", "system", "", "nebula:help", false},
        {"migrate", L("Venir de Windows"), L("Copiez documents, images, musique, bureau, favoris et fond d'écran depuis Windows (lecture seule)"), "folder", "#0ea5e9", "#8b5cf6", "system", "", "nebula:migrate", false},
        {"deploy", L("Préparer un déploiement"), L("Installez plusieurs PC à l'identique : compte, fuseau, applications et apparence sur une clé USB"), "usb", "#0ea5e9", "#34d399", "system", "", "nebula:deploy", false},
        {"backup-files", L("Sauvegarder vos fichiers"), L("Pika Backup ou Déjà Dup : copies programmées de vos documents (disque externe ou en ligne)"), "history", "#22c55e", "#6366f1", "system", "", "nebula:search:Sauvegarde", false},
        {"info", L("Infos système"), L("Matériel, pilotes, températures et version du système"), "info", "#22d3ee", "#6366f1", "system", "", "fastfetch --pipe; echo; inxi -Gxx 2>/dev/null; sensors 2>/dev/null || true", false},
        {"lact", L("LACT (service système)"), L("Réglages de la carte graphique réappliqués à chaque démarrage : fréquences, ventilateurs, limite de puissance"), "cpu", "#ef4444", "#f59e0b", "drivers", "lact", "", false},
        {"drivers-auto", L("Pilotes automatiques"), L("Détecte la carte graphique et installe les bons pilotes"), "sparkles", "#8b5cf6", "#22d3ee", "drivers", "drivers-auto", "", false},
        {"nvidia", L("Pilote NVIDIA"), L("Pilote propriétaire recommandé pour votre carte (nvidia-detect)"), "monitor", "#76b900", "#22c55e", "drivers", "nvidia", "", false},
        {"amd", L("Pilotes AMD Radeon"), L("Vulkan, accélération vidéo, CoreCtrl et outils AMD"), "monitor", "#ed1c24", "#f97316", "drivers", "amd", "", false},
        {"nvidia-open", L("NVIDIA RTX 20 à 50 (open)"), L("Modules noyau ouverts NVIDIA, obligatoires pour les RTX 50 (Blackwell)"), "monitor", "#76b900", "#0ea5e9", "drivers", "nvidia-open", "", false},
        {"nvidia-cuda", L("NVIDIA CUDA"), L("CUDA et OpenCL NVIDIA pour Blender, l'IA locale et le montage"), "chip", "#76b900", "#a855f7", "drivers", "nvidia-cuda", "", false},
        {"amd-compute", L("AMD ROCm / OpenCL"), L("Calcul GPU Radeon : Blender, Darktable, IA locale (ROCm, rusticl)"), "chip", "#ed1c24", "#a855f7", "drivers", "amd-compute", "", false},
        {"intel", L("Pilotes Intel"), L("Accélération vidéo Intel (VA-API) et Vulkan"), "monitor", "#0071c5", "#22d3ee", "drivers", "intel", "", false},
        {"intel-compute", L("Intel Arc / calcul GPU"), L("Intel Arc, Xe et iGPU : OpenCL, oneAPI Level Zero, encodage vidéo"), "chip", "#0071c5", "#a855f7", "drivers", "intel-compute", "", false},
        {"vulkan", L("Vulkan complet (64 + 32 bits)"), L("Vulkan pour toutes les cartes, y compris les jeux 32 bits et Proton"), "layers", "#a41e22", "#f43f5e", "drivers", "vulkan", "", false},
        {"firmware-all", L("Tous les firmwares"), L("Wi-Fi, Bluetooth, son et GPU : Realtek, Intel, MediaTek, Atheros, Broadcom…"), "wifi", "#64748b", "#22d3ee", "drivers", "firmware-all", "", false},
        {"broadcom", L("Wi-Fi Broadcom"), L("Pilote pour les puces Wi-Fi Broadcom anciennes"), "wifi", "#0ea5e9", "#6366f1", "drivers", "broadcom-wifi", "", false},
        {"controllers", L("Manettes de jeu"), L("Xbox, PlayStation, Switch, Steam Controller…"), "gamepad", "#f43f5e", "#8b5cf6", "drivers", "controllers", "", false},
        {"printers", "Imprimantes", L("Pilotes pour la plupart des imprimantes (HP, Canon, Epson, Brother…)"), "printer", "#0ea5e9", "#6366f1", "drivers", "printers", "", false},
        {"scanner", "Scanners", L("Prise en charge des scanners et application Skanlite"), "scan", "#14b8a6", "#0ea5e9", "drivers", "scanner", "", false},
        {"fingerprint", L("Lecteur d'empreintes"), L("Déverrouillez votre session avec votre doigt"), "fingerprint", "#a78bfa", "#6366f1", "drivers", "fingerprint", "", false},
        {"codecs", L("Codecs multimédia"), L("Lecture de tous les formats audio et vidéo (H.264, H.265, AAC…)"), "play", "#ec4899", "#f97316", "drivers", "codecs", "", false},
        {"console", L("Mode console"), L("Steam en plein écran à la manette, comme une console de salon (session à l'écran de connexion)"), "gamepad", "#f43f5e", "#22d3ee", "gaming", "console", "", false},
        {"gaming", L("Optimisations gaming"), L("GameMode, MangoHud, Vulkan 32 bits et règles pour manettes"), "zap", "#f43f5e", "#8b5cf6", "gaming", "gaming", "", false},
        {"input-remapper", L("Input Remapper"), L("Réattribuez les boutons de la souris, du clavier et des manettes"), "gamepad", "#a855f7", "#22d3ee", "gaming", "input-remapper", "", false},
        {"corectrl", "CoreCtrl", L("Profils carte graphique et processeur, appliqués automatiquement à chaque jeu"), "chip", "#ed1c24", "#f59e0b", "gaming", "corectrl", "", false},
        {"wine", "Wine", L("Lancez des programmes Windows (.exe) directement"), "wine", "#7c3aed", "#ef4444", "gaming", "wine", "", false},
        {"ms-fonts", L("Polices Microsoft"), L("Arial, Times New Roman, Verdana… pour vos documents Office"), "type", "#0ea5e9", "#22c55e", "software", "ms-fonts", "", false},
        {"java", "Java", L("Environnement Java pour les applications et jeux qui en ont besoin"), "coffee", "#f97316", "#ef4444", "software", "java", "", false},
        {"docker", L("Conteneurs (Podman)"), L("Compatible Docker, sans privilèges administrateur : plus sûr"), "box", "#0ea5e9", "#2563eb", "software", "docker", "", false},
        {"virtualization", L("Machines virtuelles"), L("KVM et virt-manager pour lancer Windows ou d'autres systèmes"), "layers", "#6366f1", "#d946ef", "software", "virtualization", "", false},
        {"waydroid", L("Applications Android"), L("Waydroid : lancez des applications Android sur le bureau"), "phone", "#22c55e", "#84cc16", "software", "waydroid", "", false},
        {"distrobox", L("Logiciels d'autres distributions"), L("Distrobox : Arch, Fedora, Ubuntu… dans un conteneur, sans risque pour le système"), "box", "#0ea5e9", "#6366f1", "software", "distrobox", "", false},
        {"kdeconnect", L("KDE Connect"), L("Téléphone et PC ensemble : notifications, fichiers, presse-papiers (préinstallé, retirable)"), "phone", "#0ea5e9", "#22c55e", "software", "kdeconnect", "", false},
        {"mullvad", L("Mullvad VPN"), L("VPN respectueux de la vie privée (dépôt officiel signé ; abonnement Mullvad nécessaire)"), "globe", "#f59e0b", "#6366f1", "software", "mullvad", "", false},
        {"android-mirror", L("Écran du téléphone Android"), L("scrcpy : affichez et pilotez votre téléphone depuis le PC (câble USB, débogage USB)"), "phone", "#22c55e", "#0ea5e9", "software", "android-mirror", "", false},
        {"iphone", L("iPhone et iPad"), L("Photos et fichiers de vos appareils Apple dans l'explorateur"), "phone", "#64748b", "#0ea5e9", "software", "iphone", "", false},
        {"davinci", L("DaVinci Resolve (guide)"), L("Montage vidéo pro : téléchargez l'installeur officiel de Blackmagic, puis installez-le dans Distrobox"), "video", "#f97316", "#ef4444", "software", "", "xdg-open https://www.blackmagicdesign.com/products/davinciresolve", false},
        {"osint", L("Boîte à outils OSINT"), L("Plus de 130 outils : bbot, sherlock, maigret, holehe, theHarvester, amass, httpx, katana, exiftool, Volatility, Tor… (versions vérifiées)"), "scan", "#0ea5e9", "#22c55e", "software", "osint", "", false},
        {"dev-tools", L("Outils de développement"), L("git, compilateurs, Python, Node.js"), "code", "#6366f1", "#22d3ee", "software", "dev", "", false},
        {"loadtest", L("Test de charge"), L("iperf3, ab, siege et wrk : mesurez la tenue de VOS serveurs et de votre réseau"), "activity", "#0ea5e9", "#6366f1", "network", "loadtest", "", false},
        {"netdefense", L("Défense réseau"), L("fail2ban bloque les essais de mots de passe ; iftop, nload, nethogs et vnstat montrent le trafic"), "shield", "#22c55e", "#0ea5e9", "network", "netdefense", "", false},
        {"ids", L("Détection d'intrusion"), L("Suricata analyse le trafic de ce PC et note les attaques connues (règles libres, mises à jour)"), "scan", "#ef4444", "#8b5cf6", "network", "ids", "", false},
    };
    return v;
}

const QHash<QString, QString>& iconPaths() {
    static const QHash<QString, QString> v = {
        {"compass", L("<circle cx=\"12\" cy=\"12\" r=\"10\"/><polygon points=\"16.2 7.8 14.1 14.1 7.8 16.2 9.9 9.9\"/>")},
        {"grid", L("<rect x=\"3\" y=\"3\" width=\"7\" height=\"7\" rx=\"1.5\"/><rect x=\"14\" y=\"3\" width=\"7\" height=\"7\" rx=\"1.5\"/><rect x=\"3\" y=\"14\" width=\"7\" height=\"7\" rx=\"1.5\"/><rect x=\"14\" y=\"14\" width=\"7\" height=\"7\" rx=\"1.5\"/>")},
        {"package", L("<path d=\"M21 8l-9-5-9 5v8l9 5 9-5z\"/><path d=\"M3 8l9 5 9-5\"/><path d=\"M12 13v8\"/>")},
        {"refresh", L("<path d=\"M21 12a9 9 0 1 1-2.6-6.4L21 8\"/><path d=\"M21 3v5h-5\"/>")},
        {"toolbox", L("<rect x=\"2\" y=\"7\" width=\"20\" height=\"13\" rx=\"2\"/><path d=\"M8 7V5a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2\"/><path d=\"M2 13h20\"/><path d=\"M10 12v3h4v-3\"/>")},
        {"search", L("<circle cx=\"11\" cy=\"11\" r=\"7\"/><path d=\"M21 21l-4.3-4.3\"/>")},
        {"globe", L("<circle cx=\"12\" cy=\"12\" r=\"10\"/><path d=\"M2 12h20\"/><path d=\"M12 2a15 15 0 0 1 0 20a15 15 0 0 1 0-20z\"/>")},
        {"message", L("<path d=\"M21 15a2 2 0 0 1-2 2H7l-4 4V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z\"/>")},
        {"play", L("<circle cx=\"12\" cy=\"12\" r=\"10\"/><polygon points=\"10 8 16 12 10 16\"/>")},
        {"palette", L("<path d=\"M12 2a10 10 0 1 0 0 20c1.4 0 2-1 2-2 0-.6-.3-1-.6-1.4-.3-.4-.6-.8-.6-1.4 0-1.1.9-2 2-2h2.4A4.8 4.8 0 0 0 22 10.4C22 5.7 17.5 2 12 2z\"/><circle cx=\"7.5\" cy=\"10.5\" r=\"1.2\"/><circle cx=\"10.5\" cy=\"6.8\" r=\"1.2\"/><circle cx=\"15\" cy=\"7\" r=\"1.2\"/>")},
        {"file", L("<path d=\"M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z\"/><path d=\"M14 2v6h6\"/><path d=\"M8 13h8M8 17h6\"/>")},
        {"gamepad", L("<rect x=\"2\" y=\"6\" width=\"20\" height=\"12\" rx=\"6\"/><path d=\"M6.5 12h4M8.5 10v4\"/><circle cx=\"15.5\" cy=\"11\" r=\".8\"/><circle cx=\"17.5\" cy=\"13\" r=\".8\"/>")},
        {"code", L("<path d=\"M16 18l6-6-6-6\"/><path d=\"M8 6l-6 6 6 6\"/>")},
        {"cpu", L("<rect x=\"5\" y=\"5\" width=\"14\" height=\"14\" rx=\"2\"/><rect x=\"9\" y=\"9\" width=\"6\" height=\"6\" rx=\"1\"/><path d=\"M9 2v3M15 2v3M9 19v3M15 19v3M2 9h3M2 15h3M19 9h3M19 15h3\"/>")},
        {"sparkles", L("<path d=\"M12 3l1.9 5.1L19 10l-5.1 1.9L12 17l-1.9-5.1L5 10l5.1-1.9z\"/><path d=\"M19 15l.8 2.2L22 18l-2.2.8L19 21l-.8-2.2L16 18l2.2-.8z\"/>")},
        {"shield", L("<path d=\"M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z\"/><path d=\"M9 12l2 2 4-4\"/>")},
        {"printer", L("<path d=\"M6 9V2h12v7\"/><rect x=\"2\" y=\"9\" width=\"20\" height=\"9\" rx=\"2\"/><rect x=\"6\" y=\"14\" width=\"12\" height=\"8\" rx=\"1\"/>")},
        {"moon", L("<path d=\"M21 12.8A9 9 0 1 1 11.2 3a7 7 0 0 0 9.8 9.8z\"/>")},
        {"drive", L("<rect x=\"2\" y=\"12\" width=\"20\" height=\"8\" rx=\"2\"/><path d=\"M5.5 5.5L2 12h20l-3.5-6.5A2 2 0 0 0 16.7 4H7.3a2 2 0 0 0-1.8 1.5z\"/><path d=\"M6 16h.01M10 16h.01\"/>")},
        {"history", L("<path d=\"M3 12a9 9 0 1 0 2.6-6.4L3 8\"/><path d=\"M3 3v5h5\"/><path d=\"M12 7v5l4 2\"/>")},
        {"info", L("<circle cx=\"12\" cy=\"12\" r=\"10\"/><path d=\"M12 16v-4M12 8h.01\"/>")},
        {"trash", L("<path d=\"M3 6h18\"/><path d=\"M19 6l-1 14a2 2 0 0 1-2 2H8a2 2 0 0 1-2-2L5 6\"/><path d=\"M10 11v6M14 11v6\"/><path d=\"M8 6V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2\"/>")},
        {"download", L("<path d=\"M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4\"/><path d=\"M7 10l5 5 5-5\"/><path d=\"M12 15V3\"/>")},
        {"monitor", L("<rect x=\"2\" y=\"3\" width=\"20\" height=\"14\" rx=\"2\"/><path d=\"M8 21h8M12 17v4\"/>")},
        {"eraser", L("<path d=\"M20 20H7l-4-4a2 2 0 0 1 0-2.8L13.2 3a2 2 0 0 1 2.8 0L21 8a2 2 0 0 1 0 2.8L11 20\"/><path d=\"M6 11l7 7\"/>")},
        {"wrench", L("<path d=\"M14.7 6.3a1 1 0 0 0 0 1.4l1.6 1.6a1 1 0 0 0 1.4 0l3.8-3.8a6 6 0 0 1-7.9 7.9l-6.9 6.9a2.1 2.1 0 0 1-3-3l6.9-6.9a6 6 0 0 1 7.9-7.9z\"/>")},
        {"layers", L("<polygon points=\"12 2 2 7 12 12 22 7 12 2\"/><path d=\"M2 17l10 5 10-5\"/><path d=\"M2 12l10 5 10-5\"/>")},
        {"check", L("<path d=\"M20 6L9 17l-5-5\"/>")},
        {"x", L("<path d=\"M18 6L6 18M6 6l12 12\"/>")},
        {"arrow-left", L("<path d=\"M19 12H5M12 19l-7-7 7-7\"/>")},
        {"phone", L("<rect x=\"6\" y=\"2\" width=\"12\" height=\"20\" rx=\"2.5\"/><path d=\"M11 18h2\"/>")},
        {"lifebuoy", L("<circle cx=\"12\" cy=\"12\" r=\"9\"/><circle cx=\"12\" cy=\"12\" r=\"4\"/><path d=\"M5.6 5.6l3.6 3.6M14.8 14.8l3.6 3.6M18.4 5.6l-3.6 3.6M9.2 14.8l-3.6 3.6\"/>")},
        {"accessibility", L("<circle cx=\"12\" cy=\"4.5\" r=\"1.8\"/><path d=\"M4 8.5l8 1.5 8-1.5M12 10v5M12 15l-3.5 6M12 15l3.5 6\"/>")},
        {"arrow-right",L("<path d=\"M5 12h14M12 5l7 7-7 7\"/>")},
        {"sidebar", L("<rect x=\"3\" y=\"4\" width=\"18\" height=\"16\" rx=\"3\"/><path d=\"M9 4v16\"/>")},
        {"help", L("<circle cx=\"12\" cy=\"12\" r=\"9\"/><path d=\"M9.5 9.5a2.5 2.5 0 1 1 3.5 2.3c-.6.3-1 .9-1 1.6v.6M12 17h.01\"/>")},
        {"terminal", L("<path d=\"M4 17l6-6-6-6\"/><path d=\"M12 19h8\"/>")},
        {"copy", L("<rect x=\"9\" y=\"9\" width=\"13\" height=\"13\" rx=\"2\"/><path d=\"M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1\"/>")},
        {"upload", L("<path d=\"M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4\"/><path d=\"M17 8l-5-5-5 5\"/><path d=\"M12 3v12\"/>")},
        {"usb", L("<rect x=\"7\" y=\"10\" width=\"10\" height=\"12\" rx=\"2\"/><path d=\"M9 10V3h6v7\"/><path d=\"M11 6h0M13 6h0\"/>")},
        {"heart", L("<path d=\"M19 14c1.5-1.5 3-3.2 3-5.5A5.5 5.5 0 0 0 16.5 3c-1.8 0-3 .5-4.5 2-1.5-1.5-2.7-2-4.5-2A5.5 5.5 0 0 0 2 8.5c0 2.3 1.5 4 3 5.5l7 7z\"/>")},
        {"music", L("<path d=\"M9 18V5l12-2v13\"/><circle cx=\"6\" cy=\"18\" r=\"3\"/><circle cx=\"18\" cy=\"16\" r=\"3\"/>")},
        {"star", L("<polygon points=\"12 2 15.1 8.3 22 9.3 17 14.1 18.2 21 12 17.8 5.8 21 7 14.1 2 9.3 8.9 8.3 12 2\"/>")},
        {"zap", L("<polygon points=\"13 2 3 14 12 14 11 22 21 10 12 10 13 2\"/>")},
        {"bluetooth", L("<path d=\"M7 7l10 10-5 5V2l5 5L7 17\"/>")},
        {"volume", L("<path d=\"M11 5L6 9H2v6h4l5 4z\"/><path d=\"M15.5 8.5a5 5 0 0 1 0 7\"/><path d=\"M19 5a10 10 0 0 1 0 14\"/>")},
        {"volume-off", L("<path d=\"M11 5L6 9H2v6h4l5 4z\"/><path d=\"M22 9l-6 6\"/><path d=\"M16 9l6 6\"/>")},
        {"sun", L("<circle cx=\"12\" cy=\"12\" r=\"4\"/><path d=\"M12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4\"/>")},
        {"settings", L("<circle cx=\"12\" cy=\"12\" r=\"3\"/><path d=\"M12 2v3M12 19v3M4.2 4.2l2.1 2.1M17.7 17.7l2.1 2.1M2 12h3M19 12h3M4.2 19.8l2.1-2.1M17.7 6.3l2.1-2.1\"/>")},
        {"joystick", L("<rect x=\"3\" y=\"15\" width=\"18\" height=\"6\" rx=\"2\"/><path d=\"M12 15V9\"/><circle cx=\"12\" cy=\"6\" r=\"3\"/><path d=\"M7 18h.01M17 18h.01\"/>")},
        {"book", L("<path d=\"M4 19.5A2.5 2.5 0 0 1 6.5 17H20V3H6.5A2.5 2.5 0 0 0 4 5.5z\"/><path d=\"M4 19.5A2.5 2.5 0 0 0 6.5 22H20v-5\"/>")},
        {"cube", L("<path d=\"M21 16V8l-9-5-9 5v8l9 5z\"/><path d=\"M3.3 7L12 12l8.7-5M12 22V12\"/>")},
        {"video", L("<rect x=\"2\" y=\"6\" width=\"14\" height=\"12\" rx=\"2\"/><path d=\"M16 10l6-4v12l-6-4z\"/>")},
        {"chip", L("<rect x=\"4\" y=\"4\" width=\"16\" height=\"16\" rx=\"2\"/><path d=\"M9 9h6v6H9z\"/><path d=\"M2 10h2M2 14h2M20 10h2M20 14h2M10 2v2M14 2v2M10 20v2M14 20v2\"/>")},
        {"battery", L("<rect x=\"2\" y=\"7\" width=\"17\" height=\"10\" rx=\"2\"/><path d=\"M22 11v2\"/><path d=\"M6 11v2M10 11v2\"/>")},
        {"wifi", L("<path d=\"M2 8.8a15 15 0 0 1 20 0\"/><path d=\"M5 12.6a10 10 0 0 1 14 0\"/><path d=\"M8.5 16.4a5 5 0 0 1 7 0\"/><path d=\"M12 20h.01\"/>")},
        {"scan", L("<path d=\"M3 7V5a2 2 0 0 1 2-2h2M17 3h2a2 2 0 0 1 2 2v2M21 17v2a2 2 0 0 1-2 2h-2M7 21H5a2 2 0 0 1-2-2v-2\"/><path d=\"M7 12h10\"/>")},
        {"fingerprint", L("<path d=\"M12 10a2 2 0 0 0-2 2c0 1 .1 2.5-.3 4.5\"/><path d=\"M14 13.1c0 2.5 0 5-.6 7.9\"/><path d=\"M17.3 21c.3-1.3.7-3.5.7-6V12a6 6 0 0 0-11.6-2.1\"/><path d=\"M2 12a10 10 0 0 1 18-6\"/><path d=\"M21.8 16c.2-2 .1-5.4 0-6\"/><path d=\"M5 19.5c.3-1 1-2.6 1-4.5V12\"/>")},
        {"wine", L("<path d=\"M8 22h8M12 15v7\"/><path d=\"M7 2h10l1 6a6 6 0 0 1-12 0z\"/>")},
        {"type", L("<path d=\"M4 7V4h16v3\"/><path d=\"M9 20h6M12 4v16\"/>")},
        {"coffee", L("<path d=\"M17 8h1a4 4 0 1 1 0 8h-1\"/><path d=\"M3 8h14v9a4 4 0 0 1-4 4H7a4 4 0 0 1-4-4z\"/><path d=\"M6 2v2M10 2v2M14 2v2\"/>")},
        {"folder", L("<path d=\"M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z\"/>")},
        {"command", L("<rect x=\"2\" y=\"6\" width=\"20\" height=\"12\" rx=\"2\"/><path d=\"M6 10h.01M10 10h.01M14 10h.01M18 10h.01M7 14h10\"/>")},
        {"activity", L("<path d=\"M22 12h-4l-3 9L9 3l-3 9H2\"/>")},
        {"image", L("<rect x=\"3\" y=\"3\" width=\"18\" height=\"18\" rx=\"2\"/><circle cx=\"9\" cy=\"9\" r=\"2\"/><path d=\"M21 15l-5-5L5 21\"/>")},
        {"lock", L("<rect x=\"4\" y=\"11\" width=\"16\" height=\"10\" rx=\"2\"/><path d=\"M8 11V7a4 4 0 0 1 8 0v4\"/><path d=\"M12 15v2\"/>")},
        {"clock", L("<circle cx=\"12\" cy=\"12\" r=\"9\"/><path d=\"M12 7v5l3 2\"/>")},
        {"user", L("<circle cx=\"12\" cy=\"8\" r=\"4\"/><path d=\"M4 21c0-4 3.6-6.5 8-6.5s8 2.5 8 6.5\"/>")},
        {"box", L("<path d=\"M21 8l-9-5-9 5 9 5z\"/><path d=\"M3 8v8l9 5 9-5V8\"/><path d=\"M7.5 5.5l9 5\"/>")},
    };
    return v;
}

const QVector<Choice>& openEffects() {
    static const QVector<Choice> v = {
        {QVariant(QString("scale")), "Zoom"},
        {QVariant(QString("glide")), L("Glissement 3D")},
        {QVariant(QString("fade")), "Fondu"},
        {QVariant(QString("none")), "Aucun"},
    };
    return v;
}

const QVector<Choice>& minimizeEffects() {
    static const QVector<Choice> v = {
        {QVariant(QString("magiclamp")), L("Lampe magique")},
        {QVariant(QString("squash")), "Écrasement"},
        {QVariant(QString("minimizeanimation")), "Classique"},
        {QVariant(QString("none")), "Aucun"},
    };
    return v;
}

const QVector<Choice>& desktopEffects() {
    static const QVector<Choice> v = {
        {QVariant(QString("slide")), "Glissement"},
        {QVariant(QString("fadedesktop")), "Fondu"},
        {QVariant(QString("none")), "Aucun"},
    };
    return v;
}

const QVector<Choice>& iconThemes() {
    static const QVector<Choice> v = {
        {QVariant(QString("Nebula")), "Nébula"},
        {QVariant(QString("Papirus-Dark")), L("Papirus sombre")},
        {QVariant(QString("Papirus")), L("Papirus clair")},
        {QVariant(QString("breeze-dark")), L("Breeze sombre")},
        {QVariant(QString("breeze")), L("Breeze clair")},
    };
    return v;
}

const QVector<Choice>& cursors() {
    static const QVector<Choice> v = {
        {QVariant(QString("breeze_cursors")), "Breeze"},
        {QVariant(QString("Breeze_Light")), L("Breeze clair")},
        {QVariant(QString("Bibata-Modern-Classic")), "Bibata"},
        {QVariant(QString("Bibata-Modern-Ice")), L("Bibata blanc")},
        {QVariant(QString("Bibata-Modern-Amber")), L("Bibata ambre")},
        {QVariant(QString("DMZ-White")), "DMZ"},
    };
    return v;
}

const QVector<Speed>& speeds() {
    static const QVector<Speed> v = {
        {"Instantané", 0.0},
        {L("Très rapide"), 0.35},
        {"Rapide", 0.6},
        {"Équilibré", 0.8},
        {"Normal", 1.0},
        {"Doux", 1.4},
        {"Cinématique", 2.0},
    };
    return v;
}

const QStringList& accents() {
    static const QStringList v = QStringList{"#8b5cf6", "#6366f1", "#0a84ff", "#3b82f6", "#0ea5e9", "#14b8a6", "#10b981", "#84cc16", "#eab308", "#f97316", "#ef4444", "#ec4899", "#d946ef", "#94a3b8"};
    return v;
}

const QStringList& fonts() {
    static const QStringList v = QStringList{"Inter", L("Noto Sans"), L("DejaVu Sans"), L("JetBrains Mono")};
    return v;
}

const QVector<LayoutInfo>& layouts() {
    static const QVector<LayoutInfo> v = {
        {"dock", L("Dock flottant"), L("Le style Nébula : un dock centré qui flotte en bas")},
        {"macos", L("Barre + dock"), L("Barre fine en haut avec menu global, dock en bas")},
        {"windows", "Classique", L("Une barre des tâches pleine largeur, comme Windows")},
        {"unity", "Latérale", L("Lanceur vertical à gauche et barre en haut")},
        {"gnome", "Épuré", L("Une seule barre en haut, horloge au centre")},
        {"minimal", "Minimal", L("Un dock qui se cache tout seul : rien que vos fenêtres")},
        {"island", "Îlot", L("Barre d'état transparente en haut, dock de verre qui flotte en bas")},
    };
    return v;
}

const QVector<Preset>& presets() {
    static const QVector<Preset> v = {
        {"nebula", "Nébula", "#8b5cf6", "dark", "Nebula", "Papirus-Dark"},
        {"aurora", "Aurore", "#14b8a6", "dark", "Aurora", "Papirus-Dark"},
        {"sakura", "Sakura", "#ec4899", "dark", "Sakura", "Papirus-Dark"},
        {"emerald", "Émeraude", "#10b981", "dark", "Emerald", "Papirus-Dark"},
        {"solar", "Solaire", "#f97316", "dark", "Solar", "Papirus-Dark"},
        {"abyss", "Abysse", "#3b82f6", "dark", "Abyss", "Papirus-Dark"},
        {"graphite", "Graphite", "#94a3b8", "dark", "Graphite", "breeze-dark"},
        {"light", "Clair", "#8b5cf6", "light", "NebulaLight", "Papirus"},
    };
    return v;
}

const QVector<QPair<QString, QString>>& kcms() {
    static const QVector<QPair<QString, QString>> v = {
        {L("Effets de bureau"), "kcm_kwin_effects"},
        {L("Thèmes globaux"), "kcm_lookandfeel"},
        {"Écrans", "kcm_kscreen"},
        {L("Raccourcis clavier"), "kcm_keys"},
        {L("Bordures d'écran et gestes"), "kcm_kwinscreenedges"},
        {L("Démarrage et arrêt"), "kcm_autostart"},
    };
    return v;
}

const QHash<QString, QString>& settingMessages() {
    static const QHash<QString, QString> v = {
        {"accent", L("Couleur d'accent appliquée")},
        {"material", L("Matière des fenêtres appliquée (rouvrez les applications)")},
        {"mode", L("Mode de couleur appliqué")},
        {"wallpaper", L("Fond d'écran appliqué")},
        {"layout", L("Nouvelle disposition du bureau")},
        {"panel_position", L("Barre déplacée")},
        {"panel_size", L("Taille de la barre modifiée")},
        {"panel_floating", L("Barre mise à jour")},
        {"panel_fill", L("Barre mise à jour")},
        {"panel_autohide", L("Barre mise à jour")},
        {"buttons_left", L("Boutons des fenêtres déplacés")},
        {"borders", L("Bordures modifiées")},
        {"menu_opacity", L("Transparence des menus réglée (nouvelles fenêtres)")},
        {"anim_speed", L("Vitesse des animations réglée")},
        {"open_effect", L("Animation d'ouverture changée")},
        {"minimize_effect", L("Animation de réduction changée")},
        {"desktop_effect", L("Transition entre bureaux changée")},
        {"blur", L("Intensité du flou réglée")},
        {"noise", L("Grain du flou réglé")},
        {"terminal_opacity", L("Transparence du terminal réglée")},
        {"icons", L("Thème d'icônes appliqué")},
        {"font", L("Police appliquée (nouvelles fenêtres)")},
        {"font_size", L("Taille du texte appliquée")},
        {"cursor", L("Curseur appliqué")},
        {"cursor_size", L("Taille du curseur appliquée (prochaine session)")},
        {"wobbly", L("Effet mis à jour")},
        {"night_light", L("Lumière nocturne mise à jour")},
        {"switcher", L("Style d'Alt+Tab appliqué")},
        {"switcher_highlight", L("Alt+Tab mis à jour")},
        {"files_view", L("Affichage de l'explorateur modifié (rouvrez Dolphin)")},
        {"files_hidden", L("Explorateur mis à jour (rouvrez Dolphin)")},
        {"files_previews", L("Explorateur mis à jour (rouvrez Dolphin)")},
        {"files_fullpath", L("Explorateur mis à jour (rouvrez Dolphin)")},
        {"files_tabs", L("Explorateur mis à jour (rouvrez Dolphin)")},
        {"night_temp", L("Température de la lumière nocturne réglée")},
        {"screen_vibrance", L("Couleurs de l'écran mises à jour")},
        {"screen_temp", L("Couleurs de l'écran mises à jour")},
        {"screen_contrast", L("Couleurs de l'écran mises à jour")},
        {"single_click", L("Ouverture des fichiers mise à jour")},
        {"hot_corner", L("Coin actif mis à jour")},
        {"screen_reader", L("Lecteur d'écran mis à jour")},
        {"high_contrast", L("Contraste mis à jour")},
        {"zoom", L("Zoom de l'écran mis à jour (Meta + = / Meta + -)")},
        {"sticky_keys", L("Touches rémanentes mises à jour")},
        {"slow_keys", L("Touches lentes mises à jour")},
        {"bounce_keys", L("Touches rebond mises à jour")},
        {"mouse_keys", L("Souris au clavier mise à jour")},
        {"visual_bell", L("Alerte visuelle mise à jour")},
        {"invert", L("Inversion des couleurs mise à jour (Meta + Ctrl + I)")},
        {"locate_pointer", L("Repérage du pointeur mis à jour (Meta + Ctrl)")},
        {"borderless_max", L("Bordures des fenêtres agrandies mises à jour")},
        {"translucent_move", L("Effet mis à jour")},
        {"dim_inactive", L("Effet mis à jour")},
        {"shake_cursor", L("Effet mis à jour")},
        {"fall_apart", L("Effet mis à jour")},
        {"auto_dark", L("Mode sombre automatique mis à jour")},
        {"dark_from", L("Heure du mode sombre enregistrée")},
        {"dark_to", L("Heure du mode clair enregistrée")},
        {"wallpaper_cycle", L("Fond d'écran au fil de la journée mis à jour")},
        {"sound_theme", L("Sons du système appliqués")},
        {"lock_potd", L("Écran de verrouillage mis à jour")},
        {"potd_provider", L("Source de la photo du jour changée")},
        {"widget_monitor", L("Widget Moniteur mis à jour")},
        {"widget_perf", L("Widget Mode de performance mis à jour")},
    };
    return v;
}

QVariantMap defaultSettings() {
    QVariantMap m;
    m.insert("pack", QVariant(QString("nebula")));
    m.insert("preset", QVariant(QString("nebula")));
    m.insert("material", QVariant(QString("nebula")));
    m.insert("accent", QVariant(QString("#8b5cf6")));
    m.insert("mode", QVariant(QString("dark")));
    m.insert("wallpaper", QVariant(QString("Nebula")));
    m.insert("layout", QVariant(QString("dock")));
    m.insert("panel_position", QVariant(QString("bottom")));
    m.insert("panel_size", QVariant(52));
    m.insert("panel_floating", QVariant(true));
    m.insert("panel_fill", QVariant(false));
    m.insert("panel_autohide", QVariant(false));
    m.insert("buttons_left", QVariant(false));
    m.insert("borders", QVariant(QString("None")));
    m.insert("menu_opacity", QVariant(85));
    m.insert("anim_speed", QVariant(3));
    m.insert("open_effect", QVariant(QString("scale")));
    m.insert("minimize_effect", QVariant(QString("magiclamp")));
    m.insert("desktop_effect", QVariant(QString("slide")));
    m.insert("wobbly", QVariant(false));
    m.insert("translucent_move", QVariant(true));
    m.insert("dim_inactive", QVariant(false));
    m.insert("shake_cursor", QVariant(true));
    m.insert("fall_apart", QVariant(false));
    m.insert("blur", QVariant(12));
    m.insert("noise", QVariant(3));
    m.insert("terminal_opacity", QVariant(86));
    m.insert("icons", QVariant(QString("Papirus-Dark")));
    m.insert("font", QVariant(QString("Inter")));
    m.insert("font_size", QVariant(10));
    m.insert("cursor", QVariant(QString("breeze_cursors")));
    m.insert("cursor_size", QVariant(24));
    m.insert("night_light", QVariant(false));
    m.insert("night_temp", QVariant(4500));
    m.insert("screen_vibrance", QVariant(100));  // couleurs de l'écran : d'origine
    m.insert("screen_temp", QVariant(6500));
    m.insert("screen_contrast", QVariant(100));
    m.insert("single_click", QVariant(false));
    m.insert("hot_corner", QVariant(true));
    // accessibilité
    m.insert("screen_reader", QVariant(false));
    m.insert("high_contrast", QVariant(false));
    m.insert("zoom", QVariant(false));
    m.insert("sticky_keys", QVariant(false));
    m.insert("slow_keys", QVariant(false));
    m.insert("bounce_keys", QVariant(false));
    m.insert("mouse_keys", QVariant(false));
    m.insert("visual_bell", QVariant(false));
    m.insert("invert", QVariant(false));
    m.insert("locate_pointer", QVariant(false));
    m.insert("borderless_max", QVariant(false));
    m.insert("switcher", QVariant(QString("thumbnail_grid")));
    m.insert("switcher_highlight", QVariant(true));
    m.insert("files_view", QVariant(0));
    m.insert("files_hidden", QVariant(false));
    m.insert("files_previews", QVariant(true));
    m.insert("files_fullpath", QVariant(false));
    m.insert("files_tabs", QVariant(true));
    // jour et nuit, sons, écran de verrouillage, widgets (lot D)
    m.insert("auto_dark", QVariant(QString("off")));
    m.insert("dark_from", QVariant(19));
    m.insert("dark_to", QVariant(7));
    m.insert("wallpaper_cycle", QVariant(false));
    m.insert("sound_theme", QVariant(QString("ocean")));
    m.insert("lock_potd", QVariant(false));
    m.insert("potd_provider", QVariant(QString("bing")));
    m.insert("widget_monitor", QVariant(false));
    m.insert("widget_perf", QVariant(false));
    for (const ShortcutDef& sc : shortcutDefs()) m.insert("sc_" + sc.id, QVariant(sc.def));
    return m;
}

const QVector<ShortcutDef>& shortcutDefs() {
    static const QVector<ShortcutDef> v = {
        {"overview", L("Vue d'ensemble (toutes les fenêtres)"), "kwin", "Overview", "KWin", L("Toggle Overview"), "Meta+W"},
        {"alttab", L("Passer d'une fenêtre à l'autre"), "kwin", L("Walk Through Windows"), "KWin", L("Walk Through Windows"), "Alt+Tab"},
        {"desktop", L("Afficher le bureau"), "kwin", L("Show Desktop"), "KWin", L("Peek at Desktop"), "Meta+D"},
        {"close", L("Fermer la fenêtre"), "kwin", L("Window Close"), "KWin", L("Close Window"), "Alt+F4"},
        {"maximize", L("Agrandir la fenêtre"), "kwin", L("Window Maximize"), "KWin", L("Maximize Window"), "Meta+PgUp"},
        {"minimize", L("Réduire la fenêtre"), "kwin", L("Window Minimize"), "KWin", L("Minimize Window"), "Meta+PgDown"},
        {"lock", L("Verrouiller la session"), "ksmserver", L("Lock Session"), "ksmserver", L("Lock Session"), "Meta+L"},
        {"search", L("Recherche (KRunner)"), "org.kde.krunner.desktop", "_launch", "KRunner", "Launch", "Alt+Space"},
        {"terminal", L("Ouvrir le terminal"), "org.kde.konsole.desktop", "_launch", "Konsole", "Launch", "Ctrl+Alt+T"},
        {"files", L("Ouvrir l'explorateur de fichiers"), "org.kde.dolphin.desktop", "_launch", "Dolphin", "Launch", "Meta+E"},
        {"taskmgr", L("Gestionnaire des tâches"), "org.kde.plasma-systemmonitor.desktop", "_launch", L("System Monitor"), "Launch",
         "Ctrl+Shift+Esc"},
        {"screenshot", L("Capture d'une zone de l'écran"), "org.kde.spectacle.desktop", "RectangularRegionScreenShot",
         "Spectacle", L("Capture Rectangular Region"), "Meta+Shift+S"},
        {"store", L("Ouvrir Nébula Store"), "nebula-store.desktop", "_launch", L("Nébula Store"), "Launch", "Meta+N"},
        {"customize", L("Ouvrir Personnaliser"), "nebula-customize.desktop", "_launch", L("Personnaliser Nébula"), "Launch", "Meta+I"},
    };
    return v;
}

const QVector<Choice>& switchers() {
    static const QVector<Choice> v = {
        {QVariant(QString("thumbnail_grid")), L("Grille de miniatures")},
        {QVariant(QString("coverswitch")), L("Cover Flow 3D")},
        {QVariant(QString("flipswitch")), L("Pile 3D")},
        {QVariant(QString("big_icons")), L("Grandes icônes")},
        {QVariant(QString("sidebar")), L("Barre latérale")},
        {QVariant(QString("compact")), L("Liste compacte")},
        {QVariant(QString("org.kde.breeze.desktop")), L("Classique Breeze")},
    };
    return v;
}

const QVector<Choice>& materials() {
    static const QVector<Choice> v = {
        {QVariant(QString("nebula")), L("Verre Nébula")},
        {QVariant(QString("liquidglass")), L("Liquid Glass")},
        {QVariant(QString("breeze")), L("Breeze classique")},
    };
    return v;
}

// Réglages communs, puis spécifiques à chaque pack.
static QVariantMap packSettings(std::initializer_list<std::pair<const char*, QVariant>> values) {
    QVariantMap m = defaultSettings();
    // un pack change l'apparence : vos raccourcis et votre explorateur restent à vous,
    // sauf si le pack les règle explicitement
    for (auto it = m.begin(); it != m.end();)
        it = (it.key().startsWith("sc_") || it.key().startsWith("files_")) ? m.erase(it) : std::next(it);
    m.insert("preset", QString("custom"));
    for (const auto& kv : values) m.insert(QString::fromUtf8(kv.first), kv.second);
    return m;
}

const QVector<ThemePack>& themePacks() {
    static const QVector<ThemePack> v = {
        {"liquid-glass", L("Liquid Glass 27"), L("Le verre liquide inspiré d'iOS 27 : reflets, transparence et formes arrondies"),
         "Nouveau", "#0a84ff", "#5ac8fa",
         {L("Fenêtres et menus translucides"), L("Palette claire, accent bleu vif"),
          L("Îlot : barre d'état + dock de verre"), L("Flou maximal, sans grain"),
          L("Animations douces et ressorts"), L("Fond d'écran Liquid Glass (jour)"), L("Terminal en verre")},
         packSettings({{"material", QString("liquidglass")}, {"mode", QString("light")}, {"accent", QString("#0a84ff")},
                       {"wallpaper", QString("LiquidGlass")}, {"icons", QString("Papirus")}, {"layout", QString("island")},
                       {"panel_size", 64}, {"panel_floating", true}, {"panel_fill", false}, {"panel_autohide", false},
                       {"panel_position", QString("bottom")}, {"menu_opacity", 55}, {"anim_speed", 5},
                       {"open_effect", QString("scale")}, {"minimize_effect", QString("magiclamp")},
                       {"desktop_effect", QString("slide")}, {"translucent_move", true}, {"wobbly", false},
                       {"blur", 15}, {"noise", 0}, {"terminal_opacity", 72}, {"font", QString("Inter")},
                       {"font_size", 10}, {"borders", QString("None")}})},
        {"liquid-glass-night", L("Liquid Glass 27 · Nuit"), L("La même matière de verre, en version sombre pour le soir"),
         "Nouveau", "#0a84ff", "#bf5af2",
         {L("Matière Liquid Glass sombre"), L("Accent bleu, reflets violets"), L("Disposition Îlot"), L("Flou maximal"),
          L("Fond d'écran Liquid Glass (nuit)"), L("Icônes sombres")},
         packSettings({{"material", QString("liquidglass")}, {"mode", QString("dark")}, {"accent", QString("#0a84ff")},
                       {"wallpaper", QString("LiquidGlassDark")}, {"icons", QString("Papirus-Dark")},
                       {"layout", QString("island")}, {"panel_size", 64}, {"panel_floating", true},
                       {"menu_opacity", 50}, {"anim_speed", 5}, {"blur", 15}, {"noise", 0},
                       {"terminal_opacity", 70}, {"borders", QString("None")}})},
        {"retro", L("Rétro Synthwave"), L("Soleil néon, grille rose et fenêtres élastiques : les années 80"), "", "#ec4899", "#8b5cf6",
         {L("Fond Rétro (soleil et grille néon)"), L("Accent rose néon"), L("Fenêtres élastiques"), L("Animation 3D à l'ouverture")},
         packSettings({{"accent", QString("#ec4899")}, {"wallpaper", QString("Retro")}, {"layout", QString("dock")},
                       {"wobbly", true}, {"open_effect", QString("glide")}, {"anim_speed", 3}, {"blur", 12},
                       {"night_light", false}})},
        {"lagon", "Lagon", L("Les vagues turquoise d'un lagon, en verre liquide sombre"), "", "#14b8a6", "#0ea5e9",
         {L("Fond Lagon"), L("Matière Liquid Glass sombre"), L("Accent turquoise"), L("Disposition Îlot")},
         packSettings({{"material", QString("liquidglass")}, {"accent", QString("#14b8a6")}, {"wallpaper", QString("Lagon")},
                       {"layout", QString("island")}, {"panel_size", 60}, {"blur", 14}, {"noise", 0}})},
        {"sylve", "Sylve", L("Forêt dans la brume, tons verts apaisants et barre épurée"), "", "#22c55e", "#84cc16",
         {L("Fond Sylve (forêt et brume)"), L("Accent vert"), L("Disposition épurée"), L("Lumière nocturne douce")},
         packSettings({{"accent", QString("#22c55e")}, {"wallpaper", QString("Sylve")}, {"layout", QString("gnome")},
                       {"open_effect", QString("fade")}, {"anim_speed", 4}, {"night_light", true}, {"night_temp", 4500}})},
        {"dune", "Dune", L("Dunes au soleil, mode clair chaleureux et menu global"), "", "#f59e0b", "#f97316",
         {L("Fond Dune"), L("Mode clair"), L("Accent ambré"), L("Barre + dock")},
         packSettings({{"accent", QString("#f59e0b")}, {"mode", QString("light")}, {"wallpaper", QString("Dune")},
                       {"icons", QString("Papirus")}, {"layout", QString("macos")}, {"menu_opacity", 80}})},
        {"encre", "Encre", L("Noir et blanc, lignes fines et zéro distraction"), "", "#94a3b8", "#e5e7eb",
         {L("Fond Encre"), "Monochrome", L("Dock auto-masqué"), L("Fenêtres sans bordure une fois agrandies")},
         packSettings({{"accent", QString("#94a3b8")}, {"wallpaper", QString("Encre")}, {"layout", QString("minimal")},
                       {"icons", QString("breeze-dark")}, {"blur", 6}, {"borderless_max", true},
                       {"font", QString(L("JetBrains Mono"))}, {"open_effect", QString("fade")}})},
        {"nebula", L("Nébula Origine"), L("Le style d'origine : violet profond, dock flottant et verre dépoli"), "", "#8b5cf6",
         "#22d3ee", {L("Verre Nébula"), L("Accent violet"), L("Dock flottant"), L("Fond Nébula")},
         packSettings({{"preset", QString("nebula")}})},
        {"neon", L("Néon Gaming"), L("Rouge néon, barre complète et animations rapides pour jouer"), "", "#f43f5e", "#f97316",
         {L("Accent rouge néon"), L("Barre classique pleine largeur"), L("Animations rapides"), L("Fenêtres élastiques")},
         packSettings({{"accent", QString("#f43f5e")}, {"wallpaper", QString("Solar")}, {"layout", QString("windows")},
                       {"panel_size", 46}, {"anim_speed", 1}, {"wobbly", true}, {"blur", 10},
                       {"open_effect", QString("glide")}})},
        {"zen", "Zen", L("Rien que l'essentiel : un dock qui se cache et des tons graphite"), "", "#94a3b8", "#14b8a6",
         {L("Tons graphite"), L("Dock auto-masqué"), L("Animations lentes"), L("Police Noto Sans")},
         packSettings({{"accent", QString("#94a3b8")}, {"wallpaper", QString("NebulaCalm")}, {"layout", QString("minimal")},
                       {"icons", QString("breeze-dark")}, {"anim_speed", 5}, {"blur", 8},
                       {"font", QString(L("Noto Sans"))}, {"open_effect", QString("fade")}})},
        {"studio", "Studio", L("Barre en haut avec menu global et dock : pour travailler concentré"), "", "#6366f1", "#0ea5e9",
         {L("Barre + dock"), L("Menu global"), L("Fond Abysse"), L("Menus opaques et nets")},
         packSettings({{"accent", QString("#6366f1")}, {"wallpaper", QString("Abyss")}, {"layout", QString("macos")},
                       {"menu_opacity", 100}, {"anim_speed", 2}, {"blur", 9}, {"buttons_left", true}})},
        {"classic", L("Classique clair"), L("Clair, sobre et familier, avec la matière Breeze de KDE"), "", "#3b82f6", "#22c55e",
         {L("Matière Breeze"), L("Mode clair"), L("Barre des tâches classique"), L("Sans transparence")},
         packSettings({{"material", QString("breeze")}, {"mode", QString("light")}, {"accent", QString("#3b82f6")},
                       {"wallpaper", QString("NebulaLight")}, {"icons", QString("breeze")}, {"layout", QString("windows")},
                       {"panel_size", 44}, {"menu_opacity", 100}, {"translucent_move", false}, {"blur", 5}})},
        {"cinema", "Cinéma", L("Noir profond, rouge velours et animations lentes, comme une salle obscure"), "Nouveau",
         "#ef4444", "#7f1d1d",
         {L("Fond Graphite"), L("Accent rouge velours"), L("Alt+Tab en Cover Flow 3D"), L("Animations cinématiques"),
          L("Fenêtres inactives assombries"), L("Lumière nocturne")},
         packSettings({{"accent", QString("#ef4444")}, {"wallpaper", QString("Graphite")}, {"layout", QString("dock")},
                       {"icons", QString("Papirus-Dark")}, {"switcher", QString("coverswitch")}, {"anim_speed", 6},
                       {"open_effect", QString("glide")}, {"minimize_effect", QString("magiclamp")},
                       {"dim_inactive", true}, {"blur", 12}, {"night_light", true}, {"night_temp", 4200},
                       {"terminal_opacity", 85}})},
        {"aurore", L("Aurore polaire"), L("Voiles verts et cyan dans un ciel arctique, en verre liquide"), "Nouveau",
         "#22d3ee", "#10b981",
         {L("Fond Aurore"), L("Matière Liquid Glass sombre"), L("Alt+Tab en pile 3D"), L("Dock flottant"), L("Flou intense")},
         packSettings({{"material", QString("liquidglass")}, {"accent", QString("#22d3ee")},
                       {"wallpaper", QString("Aurora")}, {"layout", QString("dock")}, {"switcher", QString("flipswitch")},
                       {"panel_floating", true}, {"blur", 13}, {"noise", 2}, {"anim_speed", 5},
                       {"open_effect", QString("scale")}, {"desktop_effect", QString("slide")}, {"terminal_opacity", 75}})},
        {"sakura-zen", L("Sakura Zen"), L("Cerisiers en fleurs, mode clair, tout en douceur et sans distraction"), "Nouveau",
         "#f472b6", "#fb7185",
         {L("Fond Sakura"), L("Mode clair, accent rose"), L("Disposition épurée"), L("Alt+Tab en grandes icônes"), L("Fondus doux")},
         packSettings({{"mode", QString("light")}, {"accent", QString("#f472b6")}, {"wallpaper", QString("Sakura")},
                       {"icons", QString("Papirus")}, {"layout", QString("gnome")}, {"switcher", QString("big_icons")},
                       {"open_effect", QString("fade")}, {"desktop_effect", QString("fadedesktop")},
                       {"anim_speed", 5}, {"menu_opacity", 85}, {"font", QString("Inter")}})},
        {"familier", L("Bureau familier"), L("Comme sous Windows : barre en bas, menu Démarrer, Alt+Tab en grille, "
                                          "explorateur en détails"), "Nouveau", "#2563eb", "#38bdf8",
         {L("Barre des tâches classique"), L("Alt+Tab en grille de miniatures"), L("Explorateur : vue détaillée"),
          L("Coin actif désactivé"), L("Boutons de fenêtre à droite")},
         packSettings({{"accent", QString("#2563eb")}, {"wallpaper", QString("Nebula")}, {"layout", QString("windows")},
                       {"panel_position", QString("bottom")}, {"panel_size", 46}, {"panel_floating", false},
                       {"panel_fill", true}, {"switcher", QString("thumbnail_grid")}, {"switcher_highlight", true},
                       {"files_view", 1}, {"files_previews", true}, {"buttons_left", false},
                       {"hot_corner", false}, {"single_click", false}, {"borders", QString("Tiny")}})},
        {"performance", "Performance", L("Effets allégés pour les PC modestes : tout va plus vite"), L("PC modestes"),
         "#84cc16", "#22c55e",
         {L("Matière Breeze opaque"), L("Animations très rapides"), L("Flou minimal, menus opaques"),
          L("Alt+Tab en liste compacte"), L("Aucun effet coûteux")},
         packSettings({{"material", QString("breeze")}, {"accent", QString("#84cc16")}, {"wallpaper", QString("Graphite")},
                       {"layout", QString("windows")}, {"panel_floating", false}, {"anim_speed", 1},
                       {"open_effect", QString("none")}, {"minimize_effect", QString("none")},
                       {"desktop_effect", QString("none")}, {"wobbly", false}, {"translucent_move", false},
                       {"dim_inactive", false}, {"fall_apart", false}, {"shake_cursor", false}, {"blur", 1},
                       {"noise", 0}, {"menu_opacity", 100}, {"terminal_opacity", 100},
                       {"switcher", QString("compact")}, {"switcher_highlight", false}})},
    };
    return v;
}

const QHash<QString, QString>& toggleEffects() {
    static const QHash<QString, QString> v = {
        {"wobbly", "wobblywindows"},
        {"translucent_move", "translucency"},
        {"dim_inactive", "diminactive"},
        {"shake_cursor", "shakecursor"},
        {"fall_apart", "fallapart"},
        // accessibilité : effets de KWin activés par raccourci
        {"invert", "invert"},             // Meta + Ctrl + I : couleurs inversées
        {"locate_pointer", "trackmouse"}, // Meta + Ctrl maintenues : le pointeur est entouré
    };
    return v;
}
