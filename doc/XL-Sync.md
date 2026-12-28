# Prusa Slicer XL+ sur Mac Apple Silicon

Cette version expérimentale synchronise le **nouveau projet** avec les filaments d’une XL ou XL+ à cinq têtes. Elle s’appuie sur la connexion Prusa Connect intégrée. Elle ne modifie ni le firmware, ni les bobines dans Connect, ni les profils enregistrés. La lecture ne lance aucune impression.

## Compiler directement sur le Mac

Il faut un Mac Apple Silicon, Xcode avec son SDK macOS actif, Git et une connexion Internet pour les téléchargements initiaux. Conserver le dépôt Git dans un dossier accessible en écriture dont le chemin ne contient aucun espace. Avec un clone neuf, utiliser la branche `xl-sync`.

1. Dans le Finder, ouvrir [Compiler-XL.command](../Compiler-XL.command) à la racine du dépôt. Depuis un Terminal déjà ouvert dans le dépôt, la commande équivalente est `/bin/bash Compiler-XL.command`. L’option `--check` vérifie la configuration hors ligne si CMake 4.0.3 est déjà disponible.
2. Laisser le Terminal ouvert. Le script détecte CMake 4.0.3 et Ninja, notamment ceux de PlatformIO. Si nécessaire, il télécharge CMake depuis Kitware, vérifie son SHA-256 et le décompresse dans `build/kitware`. Il peut remplacer Ninja par Make. Il n’installe rien dans le système et ne demande pas de droits administrateur.
3. La première compilation peut prendre plusieurs heures. Laisser le disque de travail connecté et le portable ouvert, de préférence sur secteur. Le script empêche la veille liée à l’inactivité pendant le travail. La progression se trouve dans `build/compilation-XL.log`. En cas d’arrêt, relancer le même fichier pour reprendre les étapes inachevées. Garder `deps/build` et `build` à leur emplacement pour réutiliser les dépendances et les objets déjà compilés.
4. Si les tests, la signature locale et la vérification du paquet réussissent, le Finder sélectionne le DMG ou le ZIP dans `build`. Le nom exact figure aussi dans `build/xl-package.txt`. Ouvrir ce paquet puis copier **Prusa Slicer XL+.app** dans Applications. Ne pas remplacer PrusaSlicer officiel. Le script ne lance ni installation ni import de profils.

Le lanceur compile les sources locales telles quelles, sans changer de branche ni appeler GitHub Actions. Il utilise le script de configuration fourni dans l’archive de MPFR et conserve les traductions compilées de Prusa. Le paquet est signé localement, sans notarisation Apple. Les contrôles hors ligne ne remplacent pas une compilation complète.

## Installer la version de test depuis GitHub Actions

1. Dans [GitHub Actions](https://github.com/Showy07/PrusaSlicer/actions/workflows/xl-macos.yml), ouvrir la dernière exécution **réussie** de la branche `xl-sync`. Il faut être connecté à GitHub pour télécharger les artefacts.
2. En bas de la page, télécharger `Prusa-Slicer-XL-Plus-arm64-…`. Décompresser le ZIP dans un dossier vide. Il contient un DMG et son fichier de contrôle. Si le Mac de compilation ne peut pas créer ou vérifier une image disque, il fournit à la place un second ZIP contenant l’application signée. Pour vérifier le téléchargement, lancer `shasum -a 256 -c *.sha256` dans ce dossier. Le résultat attendu est `OK`.
3. Ouvrir le DMG ou décompresser le second ZIP, puis copier **Prusa Slicer XL+.app** dans Applications. La cible est macOS 14 ou ultérieur sur puce Apple. La signature est locale (ad hoc), sans notarisation Apple. macOS peut demander une autorisation à la première ouverture. Conserver la version officielle à côté.
4. Lancer **Prusa Slicer XL+**. Le fork utilise un dossier de préférences distinct, `~/Library/Application Support/Prusa Slicer XL+`.

Si aucune exécution n’a encore abouti, aucun installateur n’est disponible. Le code publié seul ne suffit pas à installer l’application.

## Choisir le profil XL+ Performance

Avec une **Prusa XL+ à cinq têtes équipées de buses haut débit de 0,4 mm**, ouvrir **Profil d’impression** dans la barre latérale. En anglais, ce champ se nomme **Print preset**.

- **0.20mm** conserve le réglage Prusa **0.20mm Balanced ★**. C’est toujours le choix par défaut de cette imprimante.
- **0.20mm XL+ Performance** sélectionne les réglages Performance sur les cinq têtes. La synchronisation des filaments ne force pas ce choix et ne change pas le nombre de têtes à activer pour ce profil.
- Pour revenir aux réglages Prusa, choisir **0.20mm**. Comme pour les autres profils, le logiciel peut mémoriser le dernier choix et le projet 3MF conserve sa sélection. En cas de modifications manuelles non enregistrées, les enregistrer séparément avant de changer de profil.

Le fork ajoute ces réglages en mémoire, sans écrire dans les dossiers des profils de Prusa ni dans les profils personnels. Cette variante utilise les préréglages Prusa installés comme base. Elle reste indisponible si les références de base manquent ou si un profil du même nom existe déjà.

| Accélération en mm/s² | Prusa Balanced (bêta 1) | XL+ Performance |
|---|---:|---:|
| Périmètres internes | 3 000 | 4 500 |
| Remplissage | 4 000 | 5 500 |
| Remplissage plein interne | 4 000 | 5 000 |

Les réglages des parois externes, des surfaces supérieures, de la première couche et des déplacements restent inchangés. Chaque filament conserve notamment son débit maximal et ses températures. Avant une longue série, comparer une pièce d’essai en vérifiant les vibrations visibles près des angles, les dimensions et la qualité du remplissage. Les temps de tranchage restent des estimations.

## Calibrer le débit volumétrique maximal sur Mac

L’assistant mesure la capacité du couple tête et filament à la température du profil. Le résultat dépend de ton inspection de la tour. Il règle uniquement la limite de débit en mm³/s. Le multiplicateur d’extrusion reste inchangé.

1. Dans le projet d’origine, choisir **Prusa XL+ 5T** et une impression à **0,20 mm**, Prusa ou XL+ Performance. Synchroniser les filaments ou activer la tête voulue dans **Modifier les extrudeurs**, puis sélectionner son profil de filament. Enregistrer les éventuelles modifications du filament.
2. Cliquer sur **Calibrer le débit XL+** sous le bouton de synchronisation. Choisir une tête active de 0,4 mm haut débit parmi T1 à T5. Vérifier la bobine et la température. Choisir **Préparer la tour** et adapter le débit initial, le pas et le nombre de paliers au matériau. La limite de saisie de 30 mm³/s ne garantit pas que la machine ou la bobine puisse l’atteindre.
3. Vérifier le tableau des hauteurs, puis créer le projet. Un nouvel onglet contient uniquement une tour creuse de 160 × 24 mm, avec un socle de 1 mm et des bandes de 2 mm. Les réglages temporaires de vitesse et de ralentissement restent dans cet onglet. Le projet source conserve ses objets et ses profils.
4. Trancher et vérifier la tête et le débit volumétrique sur les longues faces dans l’aperçu. Les angles ralentissent et les limites de la machine peuvent réduire le débit réellement atteint. L’assistant ne lance aucune impression. Surveiller l’essai et l’interrompre en cas d’extrusion irrégulière.
5. Pour relire les hauteurs, cliquer sur **Calibrer le débit XL+** dans l’onglet de la tour. Repérer le dernier palier entièrement réussi avant le premier défaut. Par exemple, avec un départ à 14 et un pas de 1, la bande de 1 à 3 mm vise 14 mm³/s et celle de 3 à 5 mm vise 15 mm³/s. Si le premier palier présente déjà un défaut, recommencer plus bas.
6. Revenir au projet d’origine, ouvrir **Calibrer le débit XL+**, choisir la même tête et le même filament, puis **Saisir la mesure…**. La marge proposée est de 10 % et peut varier de 5 à 25 %. Un palier validé à 21 mm³/s donne ainsi 18,9 mm³/s. Confirmer **Créer la copie** et contrôler le résultat sur une pièce représentative.

La copie apparaît dans les filaments du fork avec la tête et la limite dans son nom. Seule la tête choisie reçoit la copie. Si le nom existe, un numéro est ajouté. Répéter pour chaque couple tête et filament. Lors d’une synchronisation, une copie calibrée ne sert jamais de choix générique sur une autre tête. Contrôler le profil après chaque changement de bobine, surtout lorsque Connect indique seulement la famille du matériau.

## Importer les filaments personnels de la bêta

L’import est facultatif. Il copie uniquement les profils de filament FFF enregistrés par l’utilisateur dans le dossier standard de PrusaSlicer 3 bêta sur ce Mac. Les profils d’imprimante et d’impression, les comptes, les projets, les extensions et les clés d’accès restent en dehors de l’import.

1. Enregistrer les modifications voulues dans PrusaSlicer 3 bêta. Dans **Prusa Slicer XL+**, installer le même fabricant et le profil d’imprimante correspondant dans l’assistant de configuration.
2. Choisir **Fichier → Importer → Profils de filament de PrusaSlicer 3 bêta…**. Le dialogue indique le nombre de nouveaux profils, affiche jusqu’à dix noms et signale les conflits. Choisir **Non** pour quitter sans écrire de copie.
3. Choisir **Oui** pour copier tous les nouveaux profils. Fermer puis relancer **Prusa Slicer XL+**. Les profils compatibles avec l’imprimante, la buse et les réglages d’impression sont alors disponibles dans la liste des filaments.

La commande ne remplace jamais un fichier existant. Si le nom ou l’identifiant d’un profil existe déjà chez le même fabricant, l’import le laisse en place. Si une source change pendant la confirmation, elle est ignorée. Pour récupérer une nouvelle version d’un profil, l’enregistrer sous un nouveau nom dans la bêta avec un nouvel identifiant, puis relancer l’import.

| Application | Dossier des profils personnels sur macOS |
|---|---|
| PrusaSlicer 3 bêta, lu par l’import | `~/Library/Application Support/PrusaSlicer3-dev/presets/user/` |
| Prusa Slicer XL+, copies modifiables | `~/Library/Application Support/Prusa Slicer XL+/presets/user/` |

Les modifications restent propres à chaque application. Les deux dossiers ne sont pas synchronisés. Une tête indiquant seulement « PLA » ne permet pas de reconnaître automatiquement une marque ou une recette personnelle. Vérifier la sélection avant de trancher.

## Désinstaller le fork sur Mac

Quitter **Prusa Slicer XL+** puis déplacer uniquement **Prusa Slicer XL+.app** du dossier Applications vers la corbeille. Le paquet ne contient aucun script de désinstallation. Les profils officiels et les copies du fork restent dans les dossiers ci-dessus. Pour conserver des profils créés uniquement dans le fork, garder son dossier de données. Ne pas supprimer le dossier de la bêta avec un outil de nettoyage.

Le fork utilise un identifiant d’application, un dossier de données et des entrées de trousseau distincts. Il refuse de démarrer sur le dossier de données de la bêta ou avec des liens vers des profils partagés. Ne pas créer de lien entre les deux dossiers. Sur Mac, la connexion au compte Prusa passe par une session d’authentification macOS propre à la fenêtre de XL+. Le fork ne demande plus à devenir l’application par défaut pour les liens `prusaslicer://`. Les liens de téléchargement externes restent gérés par l’application choisie par macOS.

## Se connecter avec Google

1. Si XL+ est déjà installé, quitter XL+ puis remplacer uniquement **Prusa Slicer XL+.app** par la nouvelle version. Lancer la copie du dossier Applications. Les profils et paramètres restent en place.
2. Choisir **Compte Prusa** dans l’assistant ou dans le menu du compte. Pour une XL+ associée au service en ligne de Prusa, laisser **Prusa Connect Local** désactivé comme mode de connexion actif.
3. Autoriser la connexion si macOS le demande. Dans le navigateur, choisir **Continuer avec Google** sur la page du compte Prusa. Utiliser le compte Google habituel. Aucun mot de passe Prusa supplémentaire n’est nécessaire.
4. Laisser la fenêtre XL+ ouverte. La session macOS transmet la réponse à XL+ et la fenêtre doit se fermer une fois le compte reconnu. En cas d’annulation, utiliser **Relancer la connexion**. Cette action ouvre une nouvelle tentative et invalide la précédente.
5. Vérifier que le compte et l’imprimante sont visibles. Ne pas copier le lien de retour ou un code de connexion dans un message ou un ticket.

## Vérifier la synchronisation des cinq têtes

1. Dans l’assistant du fork, configurer la XL+ à **5 têtes**. Vérifier les cinq buses, par exemple 0,4 mm haut débit si c’est le montage réel. Se connecter à Prusa Connect dans le slicer, puis sélectionner la bonne imprimante physique. Aucune clé d’imprimante n’est à renseigner dans GitHub. Vérifier que l’authentification revient dans Prusa Slicer XL+ même lorsque la version officielle reste ouverte.
2. Vérifier sur l’écran de la machine les matériaux et couleurs enregistrés, puis vérifier leur remontée dans Connect. La XL+ peut être en train d’imprimer ou en pause. Il est inutile d’interrompre le travail en cours. La synchronisation lit les filaments déclarés pour chaque tête dans Connect et agit uniquement dans le slicer sur le Mac.
3. Créer un nouveau projet vide avec **Fichier → Nouveau projet**. La synchronisation automatique est réservée à cette étape. Si un import débute pendant la lecture, utiliser ensuite le bouton manuel. Les numéros restent ceux de la machine, même si les premières têtes sont vides.
4. Comparer **chaque tête** dans le slicer avec la machine. Après un changement de bobine, utiliser **Synchroniser les filaments XL** (*Sync XL filaments*) dans le panneau des extrudeurs, même si des pièces sont déjà présentes.
5. Contrôler les profils, les couleurs, les températures et l’aperçu du tranchage avant toute impression. Une couleur seule ne permet pas de déduire une référence commerciale.

### Choisir une tête après import sur Mac

Une fois les géométries chargées (3MF Bambu, STL, OBJ, STEP…), vérifier que le groupe utilise bien le profil XL à cinq têtes et la bonne imprimante Connect. Le bouton **Sync XL filaments** reste disponible même avec une seule tête active dans le projet.

- Pour une pièce, la sélectionner avant de cliquer sur le bouton. Choisir la **Tête de base** parmi les têtes chargées et vérifier **Appliquer à**. La sélection est proposée en priorité. **Plateau actif** vise tous les objets de ce plateau. Les instances d’un même objet partagent ce réglage.
- **Garder les affectations** actualise les filaments et les couleurs sans forcer une nouvelle tête de base. Les affectations par pièce, peinture ou hauteur restent prioritaires.
- Si une tête déjà utilisée est vide, indiquer son remplacement. Ce changement concerne tout le groupe d’impression, y compris les autres plateaux et les peintures associés à la tête remplacée. Vérifier ces choix avant de valider. **Annuler** laisse la configuration intacte.
- Contrôler l’aperçu après tranchage. Une importation limitée aux géométries ne restitue pas les paramètres ou couleurs Bambu qui ne figurent pas dans le modèle importé.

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
- Le slicer vérifie le modèle, les buses et le profil d’impression. Attendre la fin des imports, retirer les mélanges virtuels et enregistrer les modifications de filament avant la synchronisation. Dans le projet de calibration, revenir à l’onglet d’origine. Les réponses datant de plus de 45 secondes sont écartées.
- La lecture est autorisée dans les états `READY`, `IDLE`, `FINISHED`, `PRINTING` et `PAUSED`. Dans les autres états, la commande manuelle indique le statut reçu. Une réponse incomplète laisse le projet intact, même pendant une impression.
- Si les cinq têtes sont vides, le projet reste inchangé. Le slicer exige au moins un extrudeur actif. Un emplacement absent de la réponse n’est jamais considéré comme vide.
- La priorité va à une correspondance MatDB compatible avec le matériau et la buse. À défaut, le slicer recherche un profil de même type parmi le profil actuel et les profils génériques. Si une tête n’a aucun profil compatible, aucune tête n’est modifiée. Si la couleur manque, la base de matériaux puis la couleur automatique du profil prennent le relais.
- La synchronisation lit ce que **Connect** rapporte. Les données réelles de la XL+ et du firmware installé doivent être vérifiées sur la machine. En cas d’écart, relever la version du firmware, le modèle, le numéro de la tête et le résultat observé. Ne jamais publier de jeton, d’adresse réseau, d’identifiant d’imprimante ou de réponse Connect brute.

## Compilation et mises à jour

Le [workflow macOS](../.github/workflows/xl-macos.yml) démarre sur un envoi à `xl-sync` ou avec **Run workflow**. Laisser le champ du tag vide pour compiler la branche. Les dépendances sont mises en cache selon les scripts, les sources et l’environnement Xcode/CMake. La compilation des dépendances et celle de l’application se font sur le même Mac. La chaîne vérifie le binaire arm64, la signature, le lancement CLI avec `--help` et le DMG ou le ZIP de secours. Les artefacts sont conservés 21 jours.

Chaque lundi à 06 h 19 UTC, le workflow compare le dernier tag de publication Prusa 3.0 à la version de la branche. En cas de différence il essaie une fusion et une compilation dans un espace temporaire. On peut aussi indiquer un tag officiel dans **Run workflow**. Cette procédure ne pousse aucune fusion dans le dépôt. Un conflit nécessite une adaptation du fork. Une mise à jour officielle installée sur le Mac ne met pas à jour Prusa Slicer XL+.

### Développement

La base est [version_3.0.0-beta1](https://github.com/prusa3d/PrusaSlicer/tree/version_3.0.0-beta1). Le lecteur [XLFilamentSync.hpp](../src/slic3r-shared/include/Slic3r/Biz/PhysicalPrinter/XLFilamentSync.hpp) travaille sur les clés `tools.0` à `tools.4`, puis sur `material_package_instance.package.material`. Une valeur `null` explicite de `material_package_instance` indique une tête vide. La couleur provient de `primary_color.color_rgba`. Le code C++ réutilise la session et les listes de profils de PrusaSlicer.

Avec Python 3, un compilateur C++20 et les en-têtes nlohmann/json, exécuter `bash tools/xl-sync/test.sh /chemin/vers/include` depuis la racine du dépôt. Le répertoire fourni doit contenir `nlohmann/json.hpp`. Sans argument, le script cherche les dépendances compilées par le projet. Les tests utilisent [l’exemple XL fourni par Prusa](../src/slic3r-shared/test/data/hw_config_connect/printer_4.json), les 32 états de chargement, des réponses incomplètes, la sélection des profils, le choix des têtes, les plages de calibration, les marges et les réponses concurrentes. Les tests de copie utilisent des données fictives dans un répertoire temporaire et un lecteur de test. L’application utilise le lecteur YAML natif de PrusaSlicer. Le test de traduction contrôle la conservation des formes plurielles, des contextes et des autres entrées du catalogue français. Les tests ne nécessitent ni imprimante ni compte Connect.
