#define _POSIX_C_SOURCE 200809L



#include <errno.h>

#include <fcntl.h>

#include <stdbool.h>

#include <stdio.h>

#include <stdlib.h>

#include <string.h>

#include <sys/wait.h>

#include <time.h>

#include <unistd.h>



#define BUFFER_SIZE 256

#define PROMPT_BUFFER_SIZE 64

#define MAX_ARGUMENTS (BUFFER_SIZE / 2)

#define MAX_REDIRECTIONS MAX_ARGUMENTS

#define OUTPUT_MODE 0666

#define NS_PER_SECOND 1000000000LL

#define NS_PER_MS 1000000LL



static const char WELCOME_MESSAGE[] =

    "Bienvenue dans le Shell ENSEA.\n"

    "Pour quitter, tapez 'exit'.\n";

static const char PROMPT[] = "enseash % ";

static const char EXIT_PROMPT_FORMAT[] = "enseash [exit:%d|%lldms] %% ";

static const char SIGNAL_PROMPT_FORMAT[] = "enseash [sign:%d|%lldms] %% ";

static const char COMMAND_TOO_LONG[] = "Command too long.\n";

static const char EXIT_COMMAND[] = "exit";

static const char GOODBYE_MESSAGE[] = "Bye bye...\n";



enum command_status {

    COMMAND_READY, COMMAND_END, COMMAND_ERROR, COMMAND_OVERFLOW

};



struct redirection {

    char operator;

    char *filename;

};



struct parsed_command {

    char words[BUFFER_SIZE];

    char *arguments[MAX_ARGUMENTS + 1];

    struct redirection redirections[MAX_REDIRECTIONS];

    size_t redirection_count;

};



/* Write the whole message, even if write() only writes part of it. */

static int write_message(const char *message, size_t length)

{

    while (length > 0) {

        ssize_t bytes_written = write(STDOUT_FILENO, message, length);

        if (bytes_written < 0) {

            if (errno == EINTR) {

                continue;

            }

            return -1;

        }

        if (bytes_written == 0) {

            errno = EIO;

            return -1;

        }

        message += bytes_written;

        length -= (size_t)bytes_written;

    }

    return 0;

}



/* Display the result and duration of the last command. */

static int display_prompt(bool has_previous_command, int status,

                          long long elapsed_ms)

{

    char prompt[PROMPT_BUFFER_SIZE];

    int length;

    if (!has_previous_command) {

        return write_message(PROMPT, sizeof(PROMPT) - 1);

    }

    if (WIFEXITED(status)) {

        length = snprintf(prompt, sizeof(prompt), EXIT_PROMPT_FORMAT,

                          WEXITSTATUS(status), elapsed_ms);

    } else if (WIFSIGNALED(status)) {

        length = snprintf(prompt, sizeof(prompt), SIGNAL_PROMPT_FORMAT,

                          WTERMSIG(status), elapsed_ms);

    } else {

        return write_message(PROMPT, sizeof(PROMPT) - 1);

    }

    if (length < 0) {

        return -1;

    }

    // snprintf() returns the required length, even if it did not fit.

    if ((size_t)length >= sizeof(prompt)) {

        errno = EOVERFLOW;

        return -1;

    }

    return write_message(prompt, (size_t)length);

}



/* Read one line and leave room for the string terminator. */

static enum command_status read_command(char *command, size_t capacity)

{

    size_t length = 0;

    bool overflow = false;

    while (true) {

        char character;

        ssize_t count = read(STDIN_FILENO, &character, sizeof(character));

        if (count == -1) {

            if (errno == EINTR) {

                continue;

            }

            return COMMAND_ERROR;

        }

        // Keep a final command even if EOF comes before a newline.

        if (count == 0) {

            if (length == 0 && !overflow) {

                return COMMAND_END;

            }

            break;

        }

        if (character == '\n') {

            break;

        }

        if (length < capacity - 1) {

            command[length++] = character;

        } else {

            // Read the rest so it does not become another command.

            overflow = true;

        }

    }

    command[length] = '\0';

    return overflow ? COMMAND_OVERFLOW : COMMAND_READY;

}



static bool is_separator(char character)

{

    return character == ' ' || character == '\t';

}



static bool is_redirection(char character)

{

    return character == '<' || character == '>';

}



/* Separate arguments from redirections before creating the child. */

static int parse_command(const char *command, struct parsed_command *parsed)

{

    const char *current = command;

    size_t count = 0;

    size_t used = 0;

    char pending = '\0';

    parsed->redirection_count = 0;



    while (*current != '\0') {

        if (is_separator(*current)) {

            current++;

            continue;

        }



        if (is_redirection(*current)) {

            // An operator must be followed by a filename, not another operator.

            if (pending != '\0') {

                errno = EINVAL;

                return -1;

            }

            pending = *current++;

            continue;

        }



        // Keep words in a separate buffer so we can also parse ls>file.txt.

        char *word = &parsed->words[used];

        while (*current != '\0' && !is_separator(*current) &&

               !is_redirection(*current)) {

              if (used + 1 >= sizeof(parsed->words)) {

                errno = E2BIG;

                return -1;

            }

            parsed->words[used++] = *current++;

        }

        parsed->words[used++] = '\0';



        if (pending != '\0') {

            // This word is a filename, not an argument for execvp().

            if (parsed->redirection_count >= MAX_REDIRECTIONS) {

                errno = E2BIG;

                return -1;

            }

            struct redirection *redirection =

                &parsed->redirections[parsed->redirection_count++];

            redirection->operator = pending;

            redirection->filename = word;

            pending = '\0';

        } else {

            if (count >= MAX_ARGUMENTS) {

                errno = E2BIG;

                return -1;

            }

            parsed->arguments[count++] = word;

        }

    }



    // Reject a missing filename or a redirection without a program.

    if (pending != '\0' || (count == 0 && parsed->redirection_count != 0)) {

        errno = EINVAL;

        return -1;

    }

    parsed->arguments[count] = NULL;

    return (int)count;

}



/* Connect one file to stdin or stdout in the child. */

static int redirect_file(const struct redirection *redirection)

{

    bool input = redirection->operator == '<';

    int target_fd = input ? STDIN_FILENO : STDOUT_FILENO;

    int flags = input ? O_RDONLY : O_WRONLY | O_CREAT | O_TRUNC;

    int fd;

    do {

        fd = open(redirection->filename, flags, OUTPUT_MODE);

    } while (fd == -1 && errno == EINTR);

    if (fd == -1) {

        perror(redirection->filename);

        return -1;

    }



    // open() may already have returned the descriptor we need.

    if (fd == target_fd) {

        return 0;

    }

    while (dup2(fd, target_fd) == -1) {

        if (errno != EINTR) {

            perror("dup2");

            if (close(fd) == -1) {

                perror("close");

            }

            return -1;

        }

    }

    // The  target descriptor now refers to the file, so fd is redundant.

    if (close(fd) == -1) {

        perror("close");

        return -1;

    }

    return 0;

}



/* Compute the elapsed time in whole milliseconds. */

static long long calculate_elapsed_ms(struct timespec start,

                                      struct timespec end)

{

    long long elapsed_ns =

        (long long)(end.tv_sec - start.tv_sec) * NS_PER_SECOND

        + (end.tv_nsec - start.tv_nsec);

    return elapsed_ns / NS_PER_MS;

}



/* Run the command with its arguments and redirections. */

static int execute_command(const struct parsed_command *parsed, int *status,

                           long long *elapsed_ms)

{

    struct timespec start;

    struct timespec end;

    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {

        perror("clock_gettime");

        return -1;

    }

    pid_t child_pid = fork();

    if (child_pid == -1) {

        perror("fork");

        return -1;

    }

    if (child_pid == 0) {

    // Redirect only the child so the parent's prompt stays on the terminal.

        // Apply redirections in the same order as they were entered.

        for (size_t i = 0; i < parsed->redirection_count; i++) {

            if (redirect_file(&parsed->redirections[i]) == -1) {

                _exit(EXIT_FAILURE);

            }

        }

        execvp(parsed->arguments[0], parsed->arguments);

        perror("execvp");

        _exit(EXIT_FAILURE);

    }

    while (waitpid(child_pid, status, 0) == -1) {

        if (errno != EINTR) {

            perror("waitpid");

            return -1;

        }

    }

    if (clock_gettime(CLOCK_MONOTONIC, &end) == -1) {

        perror("clock_gettime");

        return -1;

    }

    *elapsed_ms = calculate_elapsed_ms(start, end);

    return 0;

}



int main(void)

{

    char command[BUFFER_SIZE];

    struct parsed_command parsed;

    int status = 0;

    long long elapsed_ms = 0;

    bool has_previous_command = false;

    if (write_message(WELCOME_MESSAGE, sizeof(WELCOME_MESSAGE) - 1) == -1) {

        perror("write");

        return EXIT_FAILURE;

    }

    while (true) {

        if (display_prompt(has_previous_command, status, elapsed_ms) == -1) {

            perror("display_prompt");

            return EXIT_FAILURE;

        }

        enum command_status result = read_command(command, sizeof(command));

        if (result == COMMAND_ERROR) {

            perror("read");

            return EXIT_FAILURE;

        }

        if (result == COMMAND_END) {

            break;

        }

        if (result == COMMAND_OVERFLOW) {

            if (write_message(COMMAND_TOO_LONG, sizeof(COMMAND_TOO_LONG) - 1) == -1) {

                perror("write");

                return EXIT_FAILURE;

            }

            continue;

        }

        int argument_count = parse_command(command, &parsed);

        if (argument_count == -1) {

            perror("parse_command");

            continue;

        }

        if (argument_count == 0) {

            continue;

        }

        // Keep exit as a built-in without arguments or redirections.

        if (argument_count == 1 &&

            strncmp(parsed.arguments[0], EXIT_COMMAND, sizeof(EXIT_COMMAND)) == 0) {

            if (parsed.redirection_count != 0) {

                errno = EINVAL;

                perror("exit");

                continue;

            }

            break;

        }

        if (execute_command(&parsed, &status, &elapsed_ms) == -1) {

            return EXIT_FAILURE;

        }

        has_previous_command = true;

    }

    if (write_message(GOODBYE_MESSAGE, sizeof(GOODBYE_MESSAGE) - 1) == -1) {

        perror("write");

        return EXIT_FAILURE;

    }

    return EXIT_SUCCESS;

}
