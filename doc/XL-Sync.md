# PrusaSlicer XL Sync sur Mac Apple Silicon

Cette version expérimentale synchronise le **nouveau projet** avec les filaments d’une XL ou XL+ à cinq têtes. Elle s’appuie sur la connexion Prusa Connect intégrée. Elle ne modifie ni le firmware, ni les bobines dans Connect, ni les profils enregistrés. La lecture ne lance aucune impression.

## Installer la version de test

1. Dans [GitHub Actions](https://github.com/Showy07/PrusaSlicer/actions/workflows/xl-macos.yml), ouvrir la dernière exécution **réussie** de la branche `xl-sync`. Il faut être connecté à GitHub pour télécharger les artefacts.
2. En bas de la page, télécharger `XL-Sync-arm64-…`. Décompresser le ZIP dans un dossier vide. Il contient un DMG et son fichier de contrôle. Si le Mac de compilation ne peut pas créer ou vérifier une image disque, il fournit à la place un second ZIP contenant l’application signée. Pour vérifier le téléchargement, lancer `shasum -a 256 -c *.sha256` dans ce dossier. Le résultat attendu est `OK`.
3. Ouvrir le DMG ou décompresser le second ZIP, puis copier **PrusaSlicer XL Sync.app** dans Applications. La cible est macOS 14 ou ultérieur sur puce Apple. La signature est locale (ad hoc), sans notarisation Apple. macOS peut demander une autorisation à la première ouverture. Conserver la version officielle à côté.
4. Lancer **PrusaSlicer XL Sync**. La bêta utilise un dossier de préférences distinct, `~/Library/Application Support/PrusaSlicer3-dev-XL-Sync`.

Si aucune exécution n’a encore abouti, aucun installateur n’est disponible. Le code publié seul ne suffit pas à installer l’application.

## Premier essai sans impression

1. Dans l’assistant du fork, configurer la XL+ à **5 têtes**. Vérifier les cinq buses, par exemple 0,4 mm haut débit si c’est le montage réel. Se connecter à Prusa Connect dans le slicer, puis sélectionner la bonne imprimante physique. Aucune clé d’imprimante n’est à renseigner dans GitHub. Les deux applications déclarent le lien de retour `prusaslicer://login`. Pour le premier essai, fermer la version officielle et vérifier que l’authentification revient bien dans XL Sync.
2. Vérifier sur l’écran de la machine les matériaux et couleurs enregistrés, puis vérifier leur remontée dans Connect. Laisser la machine disponible, en ligne et sans impression en cours.
3. Créer un nouveau projet vide avec **Fichier → Nouveau projet**. Attendre la mise à jour avant d’importer un objet. Les numéros restent ceux de la machine, même si les premières têtes sont vides.
4. Comparer **chaque tête** dans le slicer avec la machine. Après un changement de bobine, utiliser **Synchroniser les filaments XL** (*Sync XL filaments*) dans le panneau des extrudeurs d’un projet vide.
5. Contrôler les profils, les couleurs, les températures et l’aperçu du tranchage avant toute impression. Une couleur seule ne permet pas de déduire une référence commerciale.

### Exemple de contrôle

| Tête physique | Chargement d’essai | Résultat attendu dans le projet |
|---|---|---|
| 1 | Vide | Extrudeur 1 désactivé |
| 2 | PLA bleu | Extrudeur 2 actif, profil PLA, bleu |
| 3 | Vide | Extrudeur 3 désactivé |
| 4 | PETG noir | Extrudeur 4 actif, profil PETG, noir |
| 5 | PLA blanc | Extrudeur 5 actif, profil PLA, blanc |

Un second essai consiste à rouvrir un 3MF enregistré avec d’autres couleurs. L’ouverture du fichier ne doit pas déclencher la synchronisation. Pour tester une réponse tardive, créer un projet et importer aussitôt une pièce. Une fois la lecture du modèle commencée, la réponse de Connect doit être ignorée.

## Lorsque rien ne change

- La lecture se fait à la création d’un projet vide, avec le profil cinq têtes déjà sélectionné. Une connexion PrusaLink seule ne fournit pas cette intégration. Le bouton manuel affiche les motifs de refus les plus courants. Si plusieurs machines conviennent, sélectionner celle voulue et utiliser le bouton.
- Le slicer vérifie le modèle, les buses et le profil d’impression. Un projet contenant des objets, un mélange de couleurs, un import en cours ou des profils de filament modifiés demande une intervention manuelle. Les réponses datant de plus de 45 secondes sont écartées.
- Si les cinq têtes sont vides, le projet reste inchangé. Le slicer exige au moins un extrudeur actif. Un emplacement absent de la réponse n’est jamais considéré comme vide.
- La priorité va à une correspondance MatDB compatible avec le matériau et la buse. À défaut, le slicer recherche un profil de même type parmi le profil actuel et les profils génériques. Si une tête n’a aucun profil compatible, aucune tête n’est modifiée. Si la couleur manque, la base de matériaux puis la couleur automatique du profil prennent le relais.
- La synchronisation lit ce que **Connect** rapporte. Les données réelles de la XL+ et du firmware installé doivent être vérifiées sur la machine. En cas d’écart, relever la version du firmware, le modèle, le numéro de la tête et le résultat observé. Ne jamais publier de jeton, d’adresse réseau, d’identifiant d’imprimante ou de réponse Connect brute.

## Compilation et mises à jour

Le [workflow macOS](../.github/workflows/xl-macos.yml) démarre sur un envoi à `xl-sync` ou avec **Run workflow**. Laisser le champ du tag vide pour compiler la branche. Les dépendances sont mises en cache selon les scripts, les sources et l’environnement Xcode/CMake. L’application est recompilée sur une machine neuve. La chaîne vérifie le binaire arm64, la signature, le lancement CLI avec `--help` et le DMG ou le ZIP de secours. Les artefacts sont conservés 21 jours.

Chaque lundi à 06 h 19 UTC, le workflow compare le dernier tag de publication Prusa 3.0 à la version de la branche. En cas de différence il essaie une fusion et une compilation dans un espace temporaire. On peut aussi indiquer un tag officiel dans **Run workflow**. Cette procédure ne pousse aucune fusion dans le dépôt. Un conflit nécessite une adaptation du fork. Une mise à jour officielle installée sur le Mac ne met pas à jour XL Sync.

### Développement

La base est [version_3.0.0-beta1](https://github.com/prusa3d/PrusaSlicer/tree/version_3.0.0-beta1). Le lecteur [XLFilamentSync.hpp](../src/slic3r-shared/include/Slic3r/Biz/PhysicalPrinter/XLFilamentSync.hpp) travaille sur les clés `tools.0` à `tools.4`, puis sur `material_package_instance.package.material`. Une valeur `null` explicite de `material_package_instance` indique une tête vide. La couleur provient de `primary_color.color_rgba`. Le code C++ réutilise la session et les listes de profils de PrusaSlicer.

Avec un compilateur C++20 et les en-têtes nlohmann/json, exécuter `bash tools/xl-sync/test.sh /chemin/vers/include` depuis la racine du dépôt. Le répertoire fourni doit contenir `nlohmann/json.hpp`. Sans argument, le script cherche les dépendances compilées par le projet. Les tests utilisent [l’exemple XL fourni par Prusa](../src/slic3r-shared/test/data/hw_config_connect/printer_4.json), les 32 états de chargement, des réponses incomplètes, la sélection des profils et les réponses concurrentes. Ils ne nécessitent ni imprimante ni compte Connect.
