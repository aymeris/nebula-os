#include "settingsindex.h"
#include "i18n.h"

#include <QRegularExpression>
#include <algorithm>

// Textes en français (langue source) : traduits à l'affichage ; la recherche marche dans les deux langues.
const QList<SettingEntry>& settingsIndex() {
    static const QList<SettingEntry> v = {
        // ── Performance & batterie ──
        {"Modes de performance", "Ultra Éco, Éco, Équilibré, Performance, Qualité : autonomie ou fluidité en un clic",
         "perf", "", "zap",
         "performance batterie autonomie lag lent lente ramer rame saccade saccades fps jeu jeux economie eco "
         "consommation ventilateur ventilo bruit bruyant chauffe chaud chaleur silencieux fluidite fluide rapide "
         "puissance mode qualite beau"},
        {"Bascules automatiques", "Change de mode tout seul : sur batterie, sur secteur, batterie faible, pendant un jeu",
         "perf", "Bascules automatiques", "refresh",
         "batterie secteur chargeur branche debranche automatique auto faible jeu jeux gamemode steam autonomie"},
        {"Profil personnalisé (avancé)", "Processeur, turbo, carte graphique, fréquence d'écran, ombres, indexation…",
         "perf", "Profil personnalisé", "wrench",
         "avance avancee turbo processeur cpu gouverneur gpu carte graphique pcie aspm disque hz frequence ecran "
         "60hz 144hz rafraichissement indexation baloo ombres tearing"},
        {"Gestionnaire des tâches", "Voir et arrêter les programmes qui ralentissent le PC (Ctrl+Maj+Échap)",
         "perf", "", "activity", "taches processus programme bloque plante ram memoire lent ralenti cpu usage"},
        // ── Personnaliser ──
        {"Packs de personnalisation", "Un style complet en un clic : couleurs, fond, barre, animations", "customize",
         "", "sparkles", "pack packs theme themes style look apparence"},
        {"Couleurs", "Couleur d'accent, thème sombre ou clair", "customize", "Couleurs", "palette",
         "couleur couleurs accent sombre clair dark light theme"},
        {"Fond d'écran", "Image du bureau et de l'écran de verrouillage", "customize", "Fond d'écran", "monitor",
         "fond ecran wallpaper image photo bureau verrouillage"},
        {"Barre des tâches et disposition", "Position, taille, barre flottante, dock", "customize",
         "Barre des tâches et disposition", "grid", "barre taches panneau dock taskbar hud disposition menu demarrer"},
        {"Fenêtres", "Boutons, bordures et transparence des menus", "customize", "Fenêtres", "layers",
         "fenetre fenetres boutons bordures menus transparence titre macos"},
        {"Animations", "Vitesse et style des mouvements du bureau", "customize", "Animations", "zap",
         "animation animations vitesse lent lag rapide effet effets ouverture reduction gelatineuse"},
        {"Flou et transparence", "Le verre dépoli de la barre, des menus et des fenêtres", "customize",
         "Flou et transparence", "sparkles", "flou blur transparence transparent verre illisible effet effets"},
        {"Icônes, texte et curseur", "Police, taille du texte, icônes et curseur de la souris", "customize",
         "Icônes, texte et curseur", "type",
         "police texte taille gros petit lisible illisible icones curseur souris pointeur flou"},
        {"Accessibilité", "Lecteur d'écran, contraste élevé, zoom, texte et curseur plus grands, aides au clavier",
         "customize", "Accessibilité", "accessibility",
         "accessibilite handicap malvoyant aveugle lecteur ecran orca voix lire contraste zoom loupe agrandir "
         "texte gros grand police taille curseur touches remanentes une main lentes rebond tremblement tremblements "
         "trembler parkinson souris clavier pave numerique sourd sourde malentendant entendre bip alerte visuelle clignote inverser "
         "inversion couleurs negatif pointeur retrouver perdu"},
        {"Confort et mode nuit", "Lumière nocturne, simple clic, coin actif", "customize", "Confort", "moon",
         "nuit nocturne lumiere bleue yeux fatigue soir clic coin confort"},
        {"Couleurs de l'écran", "Vibrance, couleurs froides ou chaudes, contraste", "customize", "Couleurs de l'écran",
         "monitor",
         "couleurs ecran vibrance saturation vif vives eclatant terne fade froid chaud temperature bleute orange "
         "contraste cinema jeu doux calibrage calibrer moniteur icc profil"},
        {"Alt+Tab", "Animation du sélecteur de fenêtres", "customize", "Alt+Tab", "layers",
         "alt tab alttab selecteur fenetres basculer changer"},
        {"Explorateur de fichiers", "Dolphin : vue, aperçus, fichiers cachés", "customize", "Explorateur de fichiers",
         "folder", "dolphin fichiers dossiers explorateur apercu miniatures caches documents images musique"},
        {"Raccourcis clavier", "Changer les touches : capture d'écran, terminal, verrouillage…", "customize",
         "Raccourcis clavier", "command", "raccourci raccourcis clavier touche touches meta windows combinaison"},
        {"Réglages complets de KDE", "Écrans, son, réseau, comptes… et export de votre thème", "customize",
         "Encore plus loin", "wrench", "kde plasma reglages systeme parametres exporter importer son reseau ecran"},
        {"Jour et nuit", "Mode sombre automatique au coucher du soleil, fond d'écran au fil de la journée", "customize",
         "Jour et nuit", "moon",
         "sombre automatique coucher soleil lever soir matin nuit jour clair heure programme planifier fond change heure"},
        {"Sons", "Sons du système : Nébula, Océan, classiques ou aucun", "customize", "Sons", "music",
         "son sons bruit notification bip silence muet couper theme sonore audio"},
        {"Widgets Nébula", "Moniteur (températures, charge) sur le bureau, mode de performance dans la barre",
         "customize", "Widgets Nébula", "grid",
         "widget widgets plasmoide moniteur temperature temperatures charge processeur cpu gpu fps barre mode performance"},
        {"Écrans : HDR et VRR", "Couleurs étendues et fréquence variable (écrans compatibles)", "customize",
         "Écrans : HDR et VRR", "monitor", "hdr vrr freesync gsync adaptive sync frequence variable ecran moniteur couleurs"},
        {"Photo du jour", "Une nouvelle photo chaque jour sur l'écran de verrouillage", "customize", "Fond d'écran",
         "monitor", "photo jour verrouillage ecran bing nasa wikimedia national geographic lock"},
        {"Exporter mon thème", "Toute la personnalisation dans un fichier .nebula-theme (et l'importer)", "customize",
         "Encore plus loin", "download", "exporter importer theme sauvegarder partager fichier nebula-theme profil"},
        // ── Autres pages ──
        {"Boîte à outils", "Mises à jour, nettoyage, sauvegarde, réparation", "tools", "", "toolbox",
         "outils nettoyage nettoyer place disque plein sauvegarde reparer reparation mise jour lent"},
        {"Automatismes", "Mises à jour automatiques, dépôt Nébula, points de restauration, pare-feu : marche / arrêt",
         "tools", "Automatismes", "refresh",
         "automatique automatiques automatisme mise jour maj securite correctifs unattended flatpak applications "
         "depot nebula instantane instantanes snapshot restauration btrfs optimisation demarrage autotune "
         "pare-feu parefeu firewall ufw desactiver activer arreter couper"},
        {"Nettoyage automatique", "Nettoyer tout seul chaque jour, semaine ou mois (marche / arrêt)", "tools", "Automatismes",
         "eraser", "nettoyage automatique nettoyer programme planifier frequence chaque jour semaine mois cache place"},
        {"Limite de charge", "Arrêter la charge de la batterie à 80 % pour qu'elle s'use moins vite", "tools",
         "Batterie et partage de connexion", "battery",
         "batterie charge limite limiter 80 pourcent usure portable duree vie seuil conservation"},
        {"Point d'accès Wi-Fi", "Partager la connexion de ce PC avec votre téléphone ou un autre appareil", "tools",
         "Batterie et partage de connexion", "wifi",
         "point acces hotspot partage connexion wifi modem routeur telephone tablette partager internet"},
        {"Nébula Docteur", "Vérifier et réparer le système (disque, paquets, Flatpak, services)", "tools", "", "lifebuoy",
         "docteur diagnostic reparer verifier probleme panne bug casse marche plus"},
        {"Santé du matériel", "Usure de la batterie, état SMART des disques", "tools", "", "activity",
         "sante batterie usure cycles disque ssd smart etat panne"},
        {"Heure des mises à jour", "Choisir quand les applications se mettent à jour toutes seules", "tools", "Automatismes",
         "refresh", "heure mise jour automatique programmer planifier nuit soir midi demarrage applications"},
        {"Notes des applications", "Afficher ou masquer les étoiles publiques (ODRS) sur les fiches", "tools", "Nébula Store",
         "star", "notes avis etoiles evaluation odrs commentaires"},
        {"Paquets .deb et AppImage", "Ouvrir les .deb et AppImage avec le store (double-clic)", "tools", "Nébula Store",
         "package", "deb appimage paquet fichier installer double clic telecharge source inconnue association"},
        {"Liste de souhaits, historique, export", "Page Installées : souhaits, historique, exporter / importer, clé USB",
         "installed", "", "heart",
         "souhaits envies plus tard historique journal exporter importer liste sauvegarder applications cle usb hors ligne "
         "sans internet copier autre pc"},
        {"Contrôle parental", "Horaires de connexion des enfants et filtre familial", "tools", "Contrôle parental", "clock",
         "parental controle enfant enfants horaires heure limite temps ecran filtre familial adulte site bloquer"},
        {"Session invité", "Un compte sans mot de passe, effacé à la déconnexion", "tools", "Automatismes", "user",
         "invite invité guest session compte visiteur ami temporaire efface"},
        {"Double démarrage Windows", "Horloge compatible Windows et Windows dans le menu de démarrage", "tools",
         "Automatismes", "monitor", "dual boot double demarrage windows heure decalee horloge grub menu os-prober"},
        {"Redémarrage nécessaire", "Être prévenu quand une mise à jour demande de redémarrer", "tools", "Nébula Store",
         "refresh", "redemarrer redemarrage reboot noyau kernel notification mise jour"},
        {"VPN et vie privée", "Mullvad VPN, OpenSnitch, coffres-forts chiffrés", "tools", "", "shield",
         "vpn mullvad opensnitch pare-feu applicatif coffre fort chiffre vault vie privee securite"},
        {"Réseau : tester et se défendre", "Test de charge de vos serveurs, fail2ban, trafic, détection d'intrusion",
         "tools", "Réseau : tester et se défendre", "shield",
         "reseau test charge stress debit bande passante iperf iperf3 ab apache bench siege wrk serveur site web "
         "defense attaque intrusion fail2ban brute force mot passe ssh bloquer ip suricata ids trafic iftop nload "
         "nethogs vnstat bmon surveiller"},
        {"Centre d'aide", "Les réponses aux questions courantes, sans Internet", "tools", "", "help",
         "aide help question comment faire tutoriel guide manuel documentation probleme faq"},
        {"Langue", "Français ou anglais (English) ; par défaut, la langue du système", "tools", "Nébula Store", "globe",
         "langue language english anglais francais french traduction translation"},
        {"Rapport de plantage", "Proposer un rapport anonyme quand une application plante (désactivé par défaut)",
         "tools", "Nébula Store", "lifebuoy", "plantage crash ferme brutalement bug rapport erreur coredump"},
        {"Déploiement sur plusieurs PC", "Clé USB qui préremplit l'installateur, puis applications et apparence identiques",
         "tools", "", "usb",
         "deploiement deployer plusieurs pc ecole salle parc entreprise association cle usb installation identique "
         "clone master compte fuseau horaire calamares"},
        {"Venir de Windows", "Copier documents, images, favoris et fond d'écran depuis Windows", "tools", "", "folder",
         "windows migration migrer transferer copier fichiers ancien pc documents favoris marque pages importer"},
        {"Mode console", "Steam en plein écran à la manette, choisi au démarrage", "tools", "Mode console", "gamepad",
         "console salon big picture steam deck manette gamescope tele televiseur session jeu"},
        {"Restauration au démarrage", "Revenir en arrière depuis le menu de démarrage si le PC ne démarre plus",
         "tools", "Automatismes", "history", "grub btrfs instantane snapshot restaurer demarre plus panne menu demarrage"},
        {"LACT", "Réglages de la carte graphique appliqués au démarrage", "tools", "", "cpu",
         "lact overclock undervolt ventilateur carte graphique gpu frequence puissance amd nvidia"},
        {"Retirer un outil", "Désinstaller ce qu'un outil de la boîte à outils a ajouté (codecs, Wine, pilotes…)",
         "tools", "", "trash",
         "retirer desinstaller supprimer enlever outil outils codecs wine gaming pilote java podman docker "
         "virtualisation imprimante scanner empreinte zram waydroid distrobox"},
        {"Pilotes & matériel", "Carte graphique, Wi-Fi, imprimante, micrologiciels", "drivers", "", "chip",
         "pilote pilotes driver nvidia amd intel wifi imprimante materiel carte graphique bluetooth firmware"},
    };
    return v;
}

QString normalizeForSearch(const QString& text) {
    QString s = text.normalized(QString::NormalizationForm_D).toLower();
    s.remove(QRegularExpression("[\\x{0300}-\\x{036f}]"));  // accents
    s.replace(QRegularExpression("[^a-z0-9+]+"), QStringLiteral(" "));
    return s.simplified();
}

QList<SettingEntry> searchSettings(const QString& query, int max) {
    const QStringList words = normalizeForSearch(query).split(' ', Qt::SkipEmptyParts);
    if (words.isEmpty()) return {};
    QList<QPair<int, SettingEntry>> scored;
    for (const SettingEntry& e : settingsIndex()) {
        const QString title = normalizeForSearch(e.title + ' ' + L(e.title));
        const QStringList hay =
            (title + ' ' + normalizeForSearch(e.hint + ' ' + L(e.hint)) + ' ' + e.keywords).split(' ');
        int score = 0;
        bool all = true;
        for (const QString& w : words) {
            bool found = false;
            for (const QString& h : hay)
                if (h.startsWith(w) || (w.size() >= 4 && h.contains(w))) found = true;
            if (!found) {
                all = false;
                break;
            }
            score += title.contains(w) ? 10 : 3;
        }
        if (all) scored.append({score, e});
    }
    std::stable_sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    QList<SettingEntry> out;
    for (const auto& s : scored)
        if (out.size() < max) out << s.second;
    return out;
}
