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

### Question 2 — Exécution d'une commande simple et retour au prompt

**Objectif :**

Faire évoluer le micro-shell afin de permettre la lecture et l'exécution de commandes simples, sans arguments, et de revenir au prompt après chaque exécution.

**Implémentation :**

Nous conservons la fonction `write_message()` développée dans la question précédente et ajoutons deux nouvelles fonctions : `read_command()` et `execute_command()`.

#### Lecture de la commande

La fonction `read_command()` utilise l'appel système `read()` avec le descripteur `STDIN_FILENO` pour lire les données saisies par l'utilisateur.

```c
ssize_t count = read(STDIN_FILENO,
                     &character,
                     sizeof(character));
```

Nous avons choisi de lire un octet à la fois afin de détecter précisément la fin de la commande, matérialisée par le caractère `\n`.

Un buffer de 256 octets est utilisé pour stocker la commande. La condition suivante permet de réserver un emplacement pour le caractère de terminaison `\0` :

```c
if (length < capacity - 1) {
    command[length++] = character;
} else {
    overflow = true;
}
```

Si la capacité du buffer est dépassée, les caractères supplémentaires sont lus mais ne sont pas stockés. Cela permet d'éviter un dépassement de mémoire ainsi que l'interprétation des caractères restants comme une nouvelle commande.

La valeur de retour de `read()` est vérifiée. En cas d'interruption par un signal (`EINTR`), l'appel système est renouvelé.

Une énumération `command_status` permet de distinguer les différents résultats de la lecture à l'aide de noms explicites, notamment `COMMAND_READY`, `COMMAND_ERROR` et `COMMAND_OVERFLOW`.

#### Exécution de la commande

La fonction `execute_command()` repose sur trois opérations principales : la création d'un processus fils, l'exécution de la commande et l'attente de sa terminaison.

**Création du processus fils — `fork()`**

```c
pid_t child_pid = fork();
```

La valeur retournée par `fork()` permet de distinguer trois situations :

- `-1` : échec de la création du processus.
- `0` : exécution dans le processus fils.
- Une valeur positive : exécution dans le processus père, cette valeur correspondant au PID du fils.

L'utilisation d'un processus fils permet d'exécuter une commande sans remplacer le programme du shell principal.

**Exécution du programme — `execvp()`**

Dans le processus fils, nous construisons un tableau contenant le nom de la commande et un pointeur `NULL` indiquant la fin des arguments.

```c
char *arguments[] = {command, NULL};

execvp(command, arguments);
```

La fonction `execvp()` permet de rechercher le programme dans les répertoires définis par la variable d'environnement `PATH`, puis de remplacer le programme exécuté par le processus fils.

Nous avons choisi cette fonction afin de faciliter la gestion des commandes avec arguments dans les prochaines questions.

Si `execvp()` échoue, `perror()` affiche l'erreur et `_exit(EXIT_FAILURE)` termine le processus fils sans interrompre le shell principal.

**Attente du processus fils — `waitpid()`**

```c
while (waitpid(child_pid, NULL, 0) == -1) {
    if (errno != EINTR) {
        perror("waitpid");
        return -1;
    }
}
```

Le processus père effectue une attente bloquante afin de garantir que le prompt suivant ne soit affiché qu'après la terminaison du fils. Cette opération permet également d'éviter la présence de processus zombies.

L'appel est renouvelé en cas d'interruption par un signal (`EINTR`). La fonction retourne `0` lorsque la création et l'attente du fils se sont déroulées correctement, ou `-1` en cas d'erreur de gestion du processus.

#### Boucle REPL

La fonction `main()` est modifiée afin d'intégrer une boucle REPL (*Read-Eval-Print Loop*).

Le message d'accueil est affiché une seule fois. À chaque itération, le programme affiche le prompt, lit la commande, vérifie le résultat de la lecture, puis exécute la commande.

Les commandes vides sont ignorées et les commandes trop longues sont rejetées afin d'éviter des exécutions inutiles ou incorrectes.

**Compilation et validation :**

```bash
gcc -Wall -Wextra -Werror question2.c -o enseash
./enseash
```

Les tests réalisés :

<img width="646" height="338" alt="image" src="https://github.com/user-attachments/assets/b131f504-55d4-46d6-9a90-684dd8ede57f" />
Le shell reste actif après chaque exécution, y compris lorsqu'une commande inexistante est saisie.

La commande `exit` n'est pas encore implémentée à cette étape et sera traitée dans la question suivante.


**Code source :** [question2.c](question2.c)

### Question 3 — Gestion de la sortie du micro-shell

**Objectif :**

Permettre à l'utilisateur de quitter le micro-shell à l'aide de la commande `exit` ou du raccourci Ctrl+D, tout en affichant un message d'au revoir.

**Implémentation :**

#### Gestion de la commande `exit`

Contrairement aux commandes externes, `exit` est une commande interne du shell. Elle doit donc être traitée directement par le processus père, sans créer de processus fils.

Nous utilisons la fonction `strncmp()` de la bibliothèque `string.h` pour comparer la commande saisie à la constante `EXIT_COMMAND`.

```c
if (strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == 0) {
    break;
}
```

Nous comparons également le caractère de terminaison `\0` afin de reconnaître uniquement la commande `exit` et d'éviter qu'une commande commençant par les mêmes caractères, comme `exit123`, provoque la fermeture du shell.

Lorsque la comparaison réussit, l'instruction `break` permet de quitter la boucle REPL.

#### Gestion de Ctrl+D

Ctrl+D permet de signaler la fin de l'entrée standard (EOF). Sur une ligne vide, l'appel système `read()` retourne alors `0`.

Notre fonction `read_command()` détecte cette situation :

```c
if (count == 0) {
    if (length == 0 && !overflow) {
        return COMMAND_END;
    }
    break;
}
```

Lorsque le `main()` reçoit `COMMAND_END`, il quitte la boucle principale.

#### Affichage du message d'au revoir

Le message d'au revoir est défini sous forme de constante et affiché après la boucle REPL à l'aide de `write_message()`.

Cette organisation permet de centraliser le traitement de la sortie du shell, quelle que soit la méthode utilisée (`exit` ou Ctrl+D), et d'éviter la duplication du code.

Le programme retourne ensuite `EXIT_SUCCESS` si l'affichage s'est déroulé correctement.

**Compilation et validation :**

```bash
gcc -Wall -Wextra -Werror question3.c -o enseash
./enseash
```

Les tests réalisés portent sur la sortie avec `exit`, la sortie avec Ctrl+D, la comparaison exacte de la commande et la vérification du code de retour du shell.

**Capture des tests :**

<img width="640" height="397" alt="image" src="https://github.com/user-attachments/assets/bd7e7014-bbbf-4a70-9cb0-ef0f0c82d4e5" />


**Code source :** [question3.c](question3.c)

### Question 4 — Affichage du code de retour ou du signal

**Objectif :**

Enrichir le prompt du micro-shell en affichant le code de retour ou le numéro du signal responsable de la terminaison de la commande précédente.

**Implémentation :**

#### Récupération de l'état de terminaison

Dans les questions précédentes, nous utilisions `waitpid()` uniquement pour attendre la terminaison du processus fils.

Nous modifions désormais la fonction `execute_command()` afin de récupérer également son état de terminaison.

```c
static int execute_command(char *command, int *status);
```

Le passage par adresse permet à `waitpid()` de renseigner la variable `status` déclarée dans la fonction `main()`.

```c
waitpid(child_pid, status, 0);
```

Nous distinguons ainsi la valeur de retour de `execute_command()`, qui indique le succès ou l'échec de la gestion du processus, de l'état de terminaison de la commande exécutée.

#### Analyse de l'état de terminaison

La variable `status` contient des informations encodées que nous interprétons à l'aide des macros définies dans `sys/wait.h`.

| Macro | Utilisation |
|---|---|
| `WIFEXITED(status)` | Vérifier une terminaison normale |
| `WEXITSTATUS(status)` | Extraire le code de retour |
| `WIFSIGNALED(status)` | Vérifier une terminaison par signal |
| `WTERMSIG(status)` | Extraire le numéro du signal |

Nous vérifions systématiquement le type de terminaison avant d'extraire l'information correspondante.

#### Construction du prompt dynamique

Nous introduisons une fonction `display_prompt()` permettant de centraliser la construction et l'affichage du prompt.

Une variable booléenne `has_previous_command` permet de distinguer le lancement initial du shell des situations où une commande a déjà été exécutée.

En fonction du type de terminaison, nous construisons le prompt à l'aide de `snprintf()` :

```c
if (WIFEXITED(status)) {
    length = snprintf(prompt, sizeof(prompt),
                      EXIT_PROMPT_FORMAT,
                      WEXITSTATUS(status));
} else if (WIFSIGNALED(status)) {
    length = snprintf(prompt, sizeof(prompt),
                      SIGNAL_PROMPT_FORMAT,
                      WTERMSIG(status));
}
```

La fonction `snprintf()` construit la chaîne en mémoire sans l'afficher directement. Sa valeur de retour est vérifiée afin de détecter les erreurs de formatage et les éventuels dépassements de capacité.

L'affichage est ensuite effectué à l'aide de notre fonction `write_message()` développée dans la première question.

Le statut est actualisé après chaque commande exécutée et conservé lorsqu'une commande vide est saisie.


Les comportements à vérifier sont les suivants :

| Test | Prompt attendu |
|---|---|
| `true` | `enseash [exit:0] %` |
| `false` | `enseash [exit:1] %` |
| Commande inexistante | `enseash [exit:1] %` |
| Processus terminé par SIGKILL | `enseash [sign:9] %` |

Un script de test indépendant permet de provoquer la terminaison du processus fils par un signal et de vérifier que le processus père reste actif.

**Capture des tests :**

<img width="648" height="287" alt="image" src="https://github.com/user-attachments/assets/f003f10a-a3a7-4dd4-bda1-190bcd1fc306" />
<img width="160" height="71" alt="image" src="https://github.com/user-attachments/assets/7d920e8e-a039-46bd-abf1-f9ab83837345" />

<img width="437" height="178" alt="image" src="https://github.com/user-attachments/assets/dc2fdeb8-135e-4885-9b9b-1307d54dd547" />


**Code source :** [question4.c](question4.c)

### Question 5 — Mesure du temps d'exécution

**Objectif :**

Compléter les informations affichées dans le prompt en ajoutant le temps d'exécution de la commande précédente, exprimé en millisecondes.

**Implémentation :**

#### Mesure du temps

Nous utilisons la fonction `clock_gettime()`, disponible dans la bibliothèque `time.h`, afin de récupérer les instants de début et de fin d'exécution.

Deux structures `timespec` sont déclarées dans la fonction `execute_command()` :

```c
struct timespec start;
struct timespec end;
```

Chaque structure contient deux champs : `tv_sec` pour les secondes et `tv_nsec` pour les nanosecondes.

Nous avons choisi l'horloge `CLOCK_MONOTONIC`, car elle est adaptée à la mesure des durées et n'est pas affectée par les changements brusques de l'heure du système.

Le premier instant est enregistré avant la création du processus fils :

```c
clock_gettime(CLOCK_MONOTONIC, &start);
```

Le second est enregistré après la terminaison du fils et la réussite de `waitpid()` :

```c
clock_gettime(CLOCK_MONOTONIC, &end);
```

Les valeurs de retour de ces deux appels sont vérifiées afin de détecter les éventuelles erreurs.

#### Calcul de la durée

Nous avons créé une fonction `calculate_elapsed_ms()` pour calculer la différence entre les deux instants.

```c
long long elapsed_ns =
    (long long)(end.tv_sec - start.tv_sec) * NS_PER_SECOND
    + (end.tv_nsec - start.tv_nsec);

return elapsed_ns / NS_PER_MS;
```

La différence des secondes est convertie en nanosecondes, puis additionnée à la différence des nanosecondes. La durée totale est ensuite convertie en millisecondes.

Nous effectuons la conversion après avoir additionné les deux différences afin de conserver un calcul correct lorsque la mesure traverse une limite de seconde.

Le type `long long` permet d'éviter les dépassements de capacité d'un entier de 32 bits lors de la manipulation des nanosecondes.

#### Transmission de la durée et affichage

La fonction `execute_command()` reçoit désormais un paramètre supplémentaire :

```c
static int execute_command(char *command, int *status,
                           long long *elapsed_ms);
```

Comme pour l'état de terminaison du processus fils, nous utilisons un passage par adresse afin de transmettre la durée calculée à la fonction `main()`.

La fonction `display_prompt()` est également modifiée pour inclure cette durée dans le format du prompt :

```c
static const char EXIT_PROMPT_FORMAT[] =
    "enseash [exit:%d|%lldms] %% ";

static const char SIGNAL_PROMPT_FORMAT[] =
    "enseash [sign:%d|%lldms] %% ";
```

Nous conservons ainsi les informations relatives au code de retour ou au signal, tout en ajoutant le temps d'exécution.


Afin de vérifier la cohérence de la mesure, nous utilisons des commandes simples ainsi qu'un script contenant la commande `sleep 2`, dont la durée attendue est d'environ 2000 ms.

Nous vérifions également que la durée est correctement affichée lorsqu'un processus se termine par un signal.

**Capture des tests :**


<img width="853" height="297" alt="image" src="https://github.com/user-attachments/assets/e5201e7b-402f-4c2f-86ad-26fa1aba9349" />

<img width="146" height="75" alt="image" src="https://github.com/user-attachments/assets/e76d3d79-0d6d-4555-af9a-a1c8e6b45e84" />

<img width="405" height="126" alt="image" src="https://github.com/user-attachments/assets/4c2625f6-93b6-45b9-ac51-a316ab4295a5" />


**Code source :** [question5.c](question5.c)

### Question 6 — Exécution de commandes avec arguments

**Objectif :**

Permettre au micro-shell d'exécuter des commandes comportant un ou plusieurs arguments, tout en conservant les fonctionnalités développées dans les questions précédentes.

**Implémentation :**

#### Découpage de la commande

Dans les questions précédentes, la chaîne saisie par l'utilisateur était directement transmise à `execvp()`. Cette méthode ne permettait pas de distinguer le nom du programme de ses arguments.

Nous avons donc ajouté une fonction `split_arguments()` permettant de découper la commande en plusieurs chaînes de caractères.

```c
static int split_arguments(char *command, char *arguments[],
                           size_t capacity);
```

Les espaces et les tabulations sont considérés comme des séparateurs à l'aide de la fonction `is_separator()`.

Le découpage est réalisé directement dans le buffer `command`. Pour chaque mot rencontré, nous enregistrons son adresse dans le tableau `arguments` :

```c
arguments[count++] = current;
```

Nous parcourons ensuite le mot jusqu'au séparateur suivant, que nous remplaçons par le caractère de terminaison `\0`.

```c
if (*current != '\0') {
    *current = '\0';
    current++;
}
```

Cette méthode permet de réutiliser le buffer initial sans effectuer de copie supplémentaire des chaînes de caractères.

Les espaces multiples sont ignorés et la capacité du tableau est vérifiée afin d'éviter les dépassements de mémoire.

Enfin, nous ajoutons un pointeur `NULL` pour indiquer la fin du tableau d'arguments.

```c
arguments[count] = NULL;
```

La fonction retourne le nombre de mots trouvés ou `-1` en cas d'erreur.

#### Exécution de la commande

La fonction `execute_command()` reçoit désormais le tableau d'arguments au lieu de la chaîne complète.

Dans le processus fils, l'exécution est réalisée avec :

```c
execvp(arguments[0], arguments);
```

Le premier élément correspond au programme à exécuter, tandis que le tableau complet contient les différents arguments.

Par exemple, pour la commande `ls -l -a`, le tableau obtenu est :

| Indice | Contenu |
|---|---|
| 0 | `ls` |
| 1 | `-l` |
| 2 | `-a` |
| 3 | `NULL` |

Les mécanismes de création du processus fils, d'attente, de récupération du code de retour et de mesure du temps restent inchangés.

#### Adaptation de la boucle REPL

Le découpage est effectué après la lecture de la commande et avant son exécution.

Une commande contenant uniquement des espaces ou des tabulations est ignorée. La commande interne `exit` est reconnue lorsque le tableau contient uniquement ce mot.


Les tests permettent de vérifier l'exécution de commandes avec plusieurs arguments, la gestion des espaces multiples et la conservation des fonctionnalités précédentes.

La commande `sleep 2` permet également de vérifier directement la cohérence de la mesure du temps introduite en Q5.

**Capture des tests :**

<img width="432" height="723" alt="image" src="https://github.com/user-attachments/assets/cf5cf5a4-d133-4513-8912-6e8844cbc7ed" />

**Code source :** [question6.c](question6.c)


### Question 7 — Gestion des redirections stdin et stdout

**Objectif :**

Permettre la redirection de l'entrée et de la sortie standard des commandes à l'aide des opérateurs `<` et `>`.

#### Adaptation du parsing

La fonction `split_arguments()` de la question précédente est remplacée par une fonction `parse_command()` permettant de distinguer les arguments du programme et les redirections.

Nous introduisons deux structures : `redirection`, qui contient l'opérateur et le nom du fichier, et `parsed_command`, qui regroupe les arguments et les différentes redirections d'une commande.

```c
struct redirection {
    char operator;
    char *filename;
};
```

Lorsqu'un opérateur de redirection est rencontré, la variable `pending` permet d'indiquer que le prochain mot correspond à un nom de fichier et non à un argument du programme.

Le parsing utilise un buffer séparé pour stocker les mots, ce qui permet également de reconnaître les opérateurs lorsqu'ils ne sont pas entourés d'espaces.

Nous vérifions la capacité des tableaux ainsi que la présence d'un nom de fichier après chaque opérateur afin de détecter les erreurs de syntaxe avant l'exécution.

#### Gestion des redirections

Nous avons créé une fonction `redirect_file()` qui repose sur trois opérations principales :

- `open()` : ouverture du fichier concerné.
- `dup2()` : association du fichier au descripteur standard à rediriger.
- `close()` : fermeture du descripteur initial devenu inutile.

Pour une redirection d'entrée, le fichier est ouvert avec `O_RDONLY`.

Pour une redirection de sortie, nous utilisons les options suivantes :

```c
O_WRONLY | O_CREAT | O_TRUNC
```

Ces options permettent d'ouvrir le fichier en écriture, de le créer s'il n'existe pas et de supprimer son ancien contenu.

Le fichier ouvert est ensuite associé au descripteur `STDIN_FILENO` ou `STDOUT_FILENO` selon le type de redirection.

Les valeurs de retour de `open()`, `dup2()` et `close()` sont vérifiées afin de traiter les erreurs éventuelles.

#### Exécution dans le processus fils

Les redirections sont réalisées après `fork()` et avant `execvp()`, uniquement dans le processus fils.

```c
for (size_t i = 0; i < parsed->redirection_count; i++) {
    if (redirect_file(&parsed->redirections[i]) == -1) {
        _exit(EXIT_FAILURE);
    }
}

execvp(parsed->arguments[0], parsed->arguments);
```

Ce choix permet de modifier les descripteurs du fils sans affecter ceux du shell principal. Le prompt reste ainsi affiché sur le terminal après l'exécution d'une commande redirigée.

En cas d'erreur lors d'une redirection, seul le processus fils est terminé. Le père récupère son état de terminaison et poursuit son exécution.


Les tests permettent de vérifier les redirections d'entrée et de sortie, leur utilisation simultanée, l'écrasement des fichiers existants ainsi que la gestion des erreurs.

| Commande | Résultat attendu |
|---|---|
| `ls > filelist.txt` | Écriture de la liste des fichiers |
| `wc -l < filelist.txt` | Affichage du nombre de lignes |
| `wc -l < filelist.txt > result.txt` | Écriture du résultat dans un fichier |
| `cat < nonexistent.txt` | Affichage d'une erreur puis retour au prompt |
| `ls >` | Détection d'une erreur de syntaxe |

**Capture des tests :**

<img width="640" height="332" alt="image" src="https://github.com/user-attachments/assets/678d4699-24d8-42d8-b610-9c0e8296c07d" />

<img width="451" height="88" alt="image" src="https://github.com/user-attachments/assets/7ad570bb-ac1e-4433-b6be-75e2c486fcd4" />

<img width="458" height="97" alt="image" src="https://github.com/user-attachments/assets/87934200-16c0-4f33-b7fb-321613e678fb" />

<img width="382" height="153" alt="image" src="https://github.com/user-attachments/assets/bbe17930-cd6a-4717-8038-8bf990bc38c5" />

<img width="378" height="82" alt="image" src="https://github.com/user-attachments/assets/4ab29efe-3f6f-4679-abf3-6e9cf01e6422" />


**Code source :** [question7.c](question7.c)


