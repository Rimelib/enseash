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

Nous avons implémenté une fonction `write_message()` afin de factoriser les opérations d'affichage et de garantir l'écriture complète des messages.

Cette fonction prend en paramètres un pointeur vers le message et le nombre d'octets à écrire. Une boucle `while (length > 0)` permet de poursuivre l'écriture tant qu'il reste des octets à transmettre.

**Gestion des valeurs de retour de `write()` :**

- `bytes_written < 0` : une erreur s'est produite. Si `errno == EINTR`, l'appel système a été interrompu par un signal et nous le relançons à l'aide de `continue`. Dans les autres cas, la fonction retourne `-1`.
- `bytes_written == 0` : aucun octet n'a été écrit alors qu'il reste des données à transmettre. Afin d'éviter une boucle infinie, nous définissons `errno` à `EIO` et retournons `-1`.
- `bytes_written > 0` : l'écriture a progressé. Nous déplaçons le pointeur et actualisons le nombre d'octets restants.

```c
message += bytes_written;
length -= (size_t)bytes_written;
```

Cette dernière opération permet notamment de gérer les écritures partielles, car `write()` ne garantit pas nécessairement l'écriture de tous les octets en un seul appel.

**Valeurs de retour de `write_message()` :**

| Valeur | Signification |
|---|---|
| `0` | Le message a été entièrement écrit. |
| `-1` | Une erreur empêche de terminer l'écriture. |

Nous avons choisi cette convention pour permettre à la fonction appelante de détecter facilement un échec.

Dans la fonction `main()`, nous appelons successivement `write_message()` pour afficher le message d'accueil et le prompt.

```c
if (write_message(WELCOME_MESSAGE, sizeof(WELCOME_MESSAGE) - 1) == -1 ||
    write_message(PROMPT, sizeof(PROMPT) - 1) == -1) {
    perror("write");
    return EXIT_FAILURE;
}

return EXIT_SUCCESS;
```

La soustraction de `1` permet d'exclure le caractère de terminaison `\0` des chaînes de caractères.

Si l'une des opérations d'affichage échoue, `perror()` affiche un message correspondant à l'erreur rencontrée et le programme se termine avec `EXIT_FAILURE`. Dans le cas contraire, il retourne `EXIT_SUCCESS`.

Cette implémentation permet d'obtenir une fonction d'affichage robuste, réutilisable dans les prochaines questions, tout en respectant les exigences de factorisation du code et de vérification des erreurs des appels système.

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

