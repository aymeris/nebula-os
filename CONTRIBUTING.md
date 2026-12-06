# Contribuer à Nébula OS

Merci de votre intérêt ! Nébula OS est un projet personnel ouvert : signalements, idées et
corrections sont les bienvenus.

## Signaler un problème

1. Dans Nébula OS : **Nébula Store › Boîte à outils › Signaler un problème**. Un rapport anonyme
   (matériel, journaux, sans nom d'utilisateur ni adresse) est créé sur votre Bureau.
2. Ouvrez un ticket avec le modèle « Problème » et joignez ce rapport.

Un plantage d'application ? Activez, si vous le souhaitez, **Boîte à outils › Nébula Store ›
Proposer un rapport après un plantage** : rien n'est envoyé automatiquement, vous décidez.

## Proposer une idée

Ticket avec le modèle « Idée ». Décrivez le besoin (ce que vous voulez faire) plutôt qu'une
solution technique précise.

## Proposer du code

Les règles du projet, à respecter dans chaque contribution :

- **Tout se règle depuis Nébula Store** : chaque ajout est retirable (bouton « Retirer »), chaque
  automatisme a un interrupteur, chaque carte de réglages a « Réinitialiser », et tout est
  trouvable avec Ctrl+K (`store/src/settingsindex.cpp`).
- **Ce qui tourne sur le PC est en C++20 / Qt 6** : `QProcess` avec une liste d'arguments
  (jamais `sh -c`), interface asynchrone, actions root uniquement dans `nebula-helper` avec
  chaque argument validé.
- **Zéro avertissement** à la compilation, et pas de régression de plus de 10 % sur le budget
  de performance (`store/tests/perf-budget.txt`).
- **Sources vérifiables** : paquets Debian 13 ou Flathub en priorité ; une source externe doit
  être signée (dépôt APT) ou épinglée (version + SHA-256, voir `packaging/third-party.sh`).
- **Contenus originaux** ou sous licence libre créditée (fonds, sons, icônes).

### Compiler et tester

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-svg-dev qt6-declarative-dev
cmake -S store -B store/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build store/build
QT_QPA_PLATFORM=offscreen store/build/nebula-store --selftest /tmp/rapport.txt   # 0 échec attendu
bash .github/scripts/helper-test.sh store/build/nebula-helper                   # actions root simulées
```

L'ISO complète : `sudo ./build.sh` (ou `sudo ./build.sh --docker`), 30 à 90 minutes.
Éditions : `sudo NEBULA_EDITION=lite ./build.sh` ou `NEBULA_EDITION=gaming`.

### Envoyer la contribution

Une branche par sujet, un message de commit en français qui explique le *pourquoi*, puis une
pull request. La CI (compilation Debian 13, auto-test, tests du helper, budget de performance,
listes de paquets) doit être verte.

## Discussions

Pas encore de forum ni de Discord : les tickets GitHub servent d'espace d'échange.

## Licence

En contribuant, vous acceptez que votre contribution soit publiée sous la licence du projet.
