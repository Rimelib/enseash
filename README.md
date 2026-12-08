# enseash
ENSEA System Programming - Micro Shell in C

# TP de Synthèse — Ensea in the Shell
  
**ENSEA 2026/2027**

**2G2 - TD3 - TP5**

**Réalisé par :**
- Rim EL IBRAHIMI
- Imane AQIRA

## 1. Introduction et objectifs

L'objectif de ce TP de programmation système est de développer un micro-shell en langage C, nommé `enseash`, permettant d'interpréter et d'exécuter des commandes sous Linux.

Au cours de ce TP, nous abordons progressivement plusieurs notions de programmation système : la manipulation des entrées/sorties, la création et la synchronisation des processus, la récupération des codes de retour, la mesure du temps d'exécution ainsi que la gestion des arguments, des redirections et des pipes.

## 2. Environnement de travail et configuration GitHub

Nous travaillons sous Ubuntu, installé sur une machine virtuelle VMware. Le code est écrit en langage C et compilé à l'aide de GCC.

Afin d'assurer le suivi de notre progression et le travail collaboratif, nous avons créé un dépôt GitHub public, cloné localement et configuré une authentification SSH à l'aide d'une paire de clés Ed25519.

**Dépôt GitHub :** https://github.com/Rimelib/enseash

Nous avons choisi de créer un fichier C par question, chaque fichier reprenant les fonctionnalités précédemment développées. Les modifications sont sauvegardées régulièrement à l'aide de commits Git.

## 3. Réalisation du TP

### Question 1 — Affichage du message d'accueil et du prompt

**Objectif :**

Afficher un message de bienvenue suivi du prompt `enseash %` lors du lancement du micro-shell.

**Implémentation :**

Pour réaliser l'affichage, nous utilisons l'appel système `write()` avec le descripteur `STDOUT_FILENO`, correspondant à la sortie standard.

Le message d'accueil et le prompt sont définis sous forme de constantes afin d'améliorer la lisibilité du code et d'éviter la répétition des chaînes de caractères.

```c
static const char WELCOME_MESSAGE[] =
    "Bienvenue dans le Shell ENSEA.\n"
    "Pour quitter, tapez 'exit'.\n";

static const char PROMPT[] = "enseash % ";
```

Nous avons implémenté une fonction `write_message()` afin de factoriser les opérations d'affichage. Cette fonction permet de :

- Vérifier la valeur de retour de `write()`.
- Gérer les écritures partielles en poursuivant l'écriture des octets restants.
- Relancer l'appel système lorsqu'il est interrompu par un signal (`EINTR`).
- Signaler les erreurs d'écriture.

message += bytes_written;

length -= (size_t)bytes_written;

La première déplace le pointeur vers les caractères qui n'ont pas encore été écrits. La deuxième actualise le nombre d'octets restants.

La fonction `main()` appelle cette fonction successivement pour afficher le message d'accueil et le prompt. La taille des messages est calculée avec `sizeof() - 1` afin d'exclure le caractère de terminaison `\0`.

**Compilation et validation :**

```bash
gcc -Wall -Wextra -Werror question1.c -o enseash
./enseash
```

**Résultat obtenu :**

```text
Bienvenue dans le Shell ENSEA.
Pour quitter, tapez 'exit'.
enseash %
```

Le programme compile sans avertissement et l'affichage obtenu correspond au résultat attendu. La lecture et l'exécution des commandes seront introduites dans la question suivante.

**Code source :** [question1.c](question1.c)

