# Tester Nébula OS sur un vrai PC

Les tests automatiques démarrent l'ISO dans une machine virtuelle jusqu'au bureau. Ces fonctions-là
demandent un vrai PC installé (ici : Ryzen 5 4500 + Radeon RX 9060 XT). Coche au fur et à mesure.

Si quelque chose ne marche pas : **Nébula Store › Boîte à outils › Signaler un problème**, puis envoie
le rapport créé sur le Bureau (anonyme) avec le numéro de la ligne qui échoue.

## Avant de commencer
- [ ] **0.1** Installer avec l'ISO Standard, en gardant **Btrfs** (choix par défaut).
  → Le bureau s'ouvre, Nébula Store aussi. Version : `cat /usr/share/nebula/package-version` dans Konsole.
- [ ] **0.2** Nébula Store › Pilotes & matériel › **Tout configurer automatiquement**, puis redémarrer.
  → La page Pilotes montre la carte graphique AMD reconnue. Si non : envoie la sortie de `inxi -G`.

## Mises à jour et restauration
- [ ] **1.1** Boîte à outils › Automatismes › activer **Restauration depuis le menu de démarrage**.
  → Message « Terminé ✓ ». Si erreur : envoie le texte affiché.
- [ ] **1.2** Boîte à outils › **Créer un point de restauration**, puis redémarrer.
  → Le menu de démarrage montre **Instantanés Nébula OS (restauration)** avec le point créé.
- [ ] **1.3** Démarrer sur cet instantané.
  → Le bureau s'ouvre (en lecture seule). Redémarrer normalement ensuite.
  Si le menu n'apparaît pas : envoie `sudo update-grub 2>&1 | tail -20`, `systemctl status grub-btrfsd` et `sudo ls /.snapshots`.
- [ ] **1.4** Après une mise à jour : la notification **Redémarrage nécessaire** apparaît (si le noyau a changé).

## Jeux
- [ ] **2.1** Boîte à outils › installer **Mode console**, puis installer Steam depuis Découvrir.
  → La carte « Mode console » apparaît dans la Boîte à outils.
- [ ] **2.2** Se déconnecter, choisir **Nébula Console** à l'écran de connexion.
  → Steam s'ouvre en plein écran, utilisable à la manette.
- [ ] **2.3** Dans Steam : Menu › Éteindre › Quitter Steam, puis choisir « Plasma ».
  → Retour au bureau. Si écran noir : envoie `journalctl --user -b | grep -i gamescope | tail -30`.
- [ ] **2.4** Boîte à outils › installer **LACT (service système)**, ouvrir LACT.
  → La RX 9060 XT apparaît avec fréquences et ventilateurs. Après redémarrage, un réglage modifié est conservé.
  Si non : envoie `systemctl status lactd`.
- [ ] **2.5** Page Performance : le mode change bien quand un jeu se lance (mode jeu automatique).

## Venir de Windows (si Windows est sur un autre disque ou partition)
- [ ] **3.1** Boîte à outils › **Venir de Windows** : la partition Windows apparaît.
- [ ] **3.2** Ouvrir, choisir le compte, copier Documents + Favoris.
  → Fichiers dans Documents, doublons nommés « (Windows) », fichier « Favoris Chrome.html » ou « Favoris Edge.html ».
  Si la partition ne s'ouvre pas : dans Windows, Maj + Redémarrer, puis réessayer.
- [ ] **3.3** Automatismes › **Horloge compatible Windows** et **Windows dans le menu de démarrage**.
  → Windows apparaît au démarrage ; l'heure est juste dans les deux systèmes.

## Famille et vie privée
- [ ] **4.1** Paramètres système › Utilisateurs : créer un compte **standard** « Test enfant ».
- [ ] **4.2** Boîte à outils › **Contrôle parental** : choisir 8–21 h pour ce compte.
  → En dehors de ces heures, la connexion de ce compte est refusée. Les comptes administrateurs ne sont jamais limités.
  Si non : envoie `grep -A5 "Nébula OS" /etc/security/time.conf`.
- [ ] **4.3** Automatismes › **Filtre familial** : un site pour adultes ne s'ouvre plus. Désactiver : il s'ouvre à nouveau.
- [ ] **4.4** Automatismes › **Session invité** : se déconnecter, se connecter en « Invité » sans mot de passe,
  créer un fichier, se déconnecter, revenir en Invité. → Le fichier a disparu.
- [ ] **4.5** Installer **Mullvad VPN**, **OpenSnitch**, **Coffres-forts chiffrés** : chacun s'ouvre depuis le menu.
- [ ] **4.6** **KDE Connect** avec un téléphone sur le même Wi-Fi : le téléphone est trouvé et s'associe.

## Aide et plantages
- [ ] **5.1** Boîte à outils › **Centre d'aide** : la page s'ouvre sans Internet.
- [ ] **5.2** Carte Nébula Store › activer **Proposer un rapport après un plantage**, puis forcer un plantage :
  `kate & sleep 2; kill -SEGV %1` dans Konsole. → Dans les 10 minutes, une notification propose le rapport ;
  un clic ouvre la Boîte à outils.

## Retirer
- [ ] **6.1** Pour chaque outil installé ci-dessus : bouton **Retirer**.
  → L'outil disparaît du menu, la Boîte à outils le propose de nouveau à l'installation. Si un paquet reste :
  envoie le nom de l'outil et `cat /var/lib/nebula/tools/<outil>.list`.

## Éditions
- [ ] **7.1** ISO **Lite** (session live suffit) : pas de flou derrière les fenêtres, bureau fluide sur un vieux PC.
- [ ] **7.2** ISO **Gaming** installée : « Nébula Console » est déjà proposée à l'écran de connexion ;
  Heroic et Lutris s'installent au premier démarrage (Internet nécessaire).

## Déploiement sur plusieurs PC
- [ ] **8.1** Boîte à outils › **Préparer un déploiement** : nom « Test », fuseau Europe/Paris, cocher applications
  et apparence, choisir une clé USB FAT. → Message « Clé prête ✓ », dossier `nebula-deploy` sur la clé.
- [ ] **8.2** Démarrer un autre PC (ou une machine virtuelle) sur l'ISO avec cette clé branchée, lancer l'installation.
  → L'écran « Utilisateurs » propose déjà « Test » / « test » ; le fuseau est Europe/Paris.
  Si non : envoie `systemctl status nebula-deploy-live` et `cat /etc/calamares/modules/users.conf | tail -12`.
- [ ] **8.3** Au premier démarrage du PC installé (clé toujours branchée), Nébula Store propose d'installer les
  applications et d'appliquer l'apparence. Si non : envoie `ls -l /var/lib/nebula/deploy`.
