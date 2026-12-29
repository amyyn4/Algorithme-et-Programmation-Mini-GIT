========================================================================
                 TIME MACHINE — MINI-GIT EN LANGAGE C
========================================================================

Time Machine est un mini-systeme de gestion de versions local developpe
en langage C, inspire du fonctionnement de Git. Il permet de suivre
l'evolution de vos fichiers, d'enregistrer des instantanes horodates
(moments), de detecter les modifications octet par octet et de restaurer
d'anciennes versions en toute securite.

Projet realise dans le cadre du module : Algorithmique et Programmation
Filiere : Cycle Ingenieur - Cybersecurite & Cyberdefense
Realise par : Amina Ouakrim & Mouna Mtioui
Encadrant : Pr. EL METLINI

------------------------------------------------------------------------
1. FONCTIONNALITES PRINCIPALES
------------------------------------------------------------------------
- Double mode d'utilisation : Menu interactif en console (avec couleurs
  et cadre ASCII sous Windows/Linux) ET mode ligne de commande (CLI).
- Stockage binaire structure : Separation des metadonnees
  (timemachine/index.dat) et des archives completes des fichiers
  (timemachine/historique/).
- Detection binaire des changements : Comparaison exacte octet par octet
  via memcmp().
- Identifiants uniques : Generation d'un hash hexadecimal sur 7
  caracteres base sur l'horodatage, le message et le contenu.
- Securite anti-ecrasement : Bloque la restauration (travel) en cas de
  modifications non sauvegardees et demande une confirmation avant
  d'annuler les changements (back).
- Carte visuelle Web (map) : Genere et ouvre automatiquement graph.html
  (theme spatial, fond etoile en Canvas JS et cartes CSS 3D) avec
  echappement HTML anti-XSS (< et &).

------------------------------------------------------------------------
2. COMMANDES DISPONIBLES
------------------------------------------------------------------------
[1] start                 -> Initialiser le depot (equiv: git init)
[2] add <fichier>         -> Suivre un fichier (equiv: git add)
[3] save "<message>"      -> Sauvegarder un moment (equiv: git commit)
[4] past                  -> Afficher l'historique (equiv: git log)
[5] check                 -> Voir les modifications (equiv: git status)
[6] travel <id|num>       -> Restaurer un moment (equiv: git checkout)
[7] back                  -> Annuler les modifs (equiv: git restore)
[8] map                   -> Carte web graph.html (equiv: git log --graph)
[0] exit (menu)           -> Quitter le programme

------------------------------------------------------------------------
3. ARCHITECTURE DE STOCKAGE
------------------------------------------------------------------------
Une fois initialise avec "start", le programme cree l'arborescence :

timemachine/
  |-- index.dat                  (Metadonnees binaires)
  |-- historique/
        |-- <nom_fichier>/       (Sous-dossier par fichier suivi)
              |-- <id>_<nom_fichier>  (Copie binaire exacte)

------------------------------------------------------------------------
4. COMPILATION ET EXECUTION
------------------------------------------------------------------------
Le code est portable (compatible Windows et Linux/Unix via #ifdef _WIN32).

Compilation (GCC / Dev-C++) :
  gcc Timemachine.c -o timemachine

Execution en mode menu interactif :
  Windows : timemachine.exe
  Linux   : ./timemachine

Execution en mode ligne de commande (CLI) :
  ./timemachine start
  ./timemachine add mon_fichier.c
  ./timemachine save "Premiere version"
  ./timemachine check
  ./timemachine past
  ./timemachine travel 1
  ./timemachine map

------------------------------------------------------------------------
5. LIMITES ACTUELLES
------------------------------------------------------------------------
- Nombre maximal de fichiers suivis : 10 fichiers
- Nombre maximal de moments         : 30 sauvegardes
- Taille maximale par fichier       : 1 Mo (1 048 576 octets)
- Copie complete des fichiers a chaque sauvegarde (pas de diff/branches).
========================================================================