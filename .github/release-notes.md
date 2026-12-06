## Nébula OS @VER@

Debian 13 « trixie » + KDE Plasma 6 + Nébula Store. Tout se règle depuis le store : chaque ajout a un
bouton **Retirer**, chaque automatisme un interrupteur, et tout se trouve avec **Ctrl + K**.

### Quelle édition choisir ?

| Édition | Pour qui |
|---|---|
| **standard** | la plupart des PC (recommandée) |
| **lite** | vieux PC : moins d'effets, pas d'indexation, applications lourdes au choix |
| **gaming** | joueurs : mode console (Steam en plein écran à la manette), Heroic, Lutris |

### Télécharger

GitHub limite chaque fichier à 2 Go : l'ISO est découpée en morceaux `…iso.part0`, `…iso.part1`, …
Téléchargez **tous les morceaux** d'une édition (ou son fichier `.torrent`), puis rassemblez-les.

**Windows** (dans le dossier des téléchargements, invite de commandes `cmd`) :

```
copy /b nebula-os-@VER@-standard.iso.part0 + nebula-os-@VER@-standard.iso.part1 + nebula-os-@VER@-standard.iso.part2 nebula-os-@VER@-standard.iso
```

(Ajoutez ou retirez des `+ …partN` selon le nombre de morceaux de l'édition.)

**Linux / macOS** :

```
cat nebula-os-@VER@-standard.iso.part* > nebula-os-@VER@-standard.iso
```

**Vérifier l'ISO** : comparez son empreinte avec la première ligne du fichier `nebula-os-@VER@-<édition>.sha256`
(Windows PowerShell : `Get-FileHash nebula-os-@VER@-standard.iso` ; Linux : `sha256sum nebula-os-@VER@-standard.iso`).

Le **torrent** télécharge les morceaux dans un dossier `v@VER@` (directement depuis cette page si personne ne
partage encore) : rassemblez-les ensuite de la même façon.

### Installer

1. Écrivez l'ISO sur une clé USB de 8 Go minimum (Rufus en mode « image DD », balenaEtcher ou ISO Image Writer).
2. Démarrez sur la clé (F8, F11 ou F12 selon la carte mère), essayez la session live, puis **Installer Nébula OS**.
3. Après l'installation : **Nébula Store › Pilotes & matériel › Tout configurer automatiquement**.

Besoin d'aide ? **Nébula Store › Boîte à outils › Centre d'aide** (hors ligne), ou un ticket « Problème » sur ce dépôt.
