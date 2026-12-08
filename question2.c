#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#define BUFFER_SIZE 256

static const char WELCOME_MESSAGE[] =
    "Bienvenue dans le Shell ENSEA.\n"
    "Pour quitter, tapez 'exit'.\n";

static const char PROMPT[] = "enseash % ";
static const char COMMAND_TOO_LONG[] = "Command too long.\n";

enum read_result {
    READ_ERROR = -1,
    READ_EOF = 0,
    READ_OK,
    READ_TOO_LONG
};

/*
 * Write an entire message to standard output.
 * Handle partial writes and interrupted system calls.
 */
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

/*
 * Read one command from standard input.
 * Discard excess characters if the command is too long.
 */
static enum read_result read_command(char *command, size_t capacity)
{
    size_t length = 0;
    int too_long = 0;
    char character;

    for (;;) {
        ssize_t bytes_read = read(STDIN_FILENO, &character, 1);

        if (bytes_read == -1) {
            if (errno == EINTR) {
                continue;
            }
            return READ_ERROR;
        }

        if (bytes_read == 0) {
            if (length == 0 && !too_long) {
                return READ_EOF;
            }
            break;
        }

        if (character == '\n') {
            break;
        }

        if (length < capacity - 1) {
            command[length++] = character;
        } else {
            too_long = 1;
        }
    }

    command[length] = '\0';

    return too_long ? READ_TOO_LONG : READ_OK;
}

/*
 * Execute a command in a child process.
 * The parent waits until the child terminates.
 */
static int execute_command(const char *command)
{
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return -1;
    }

    if (pid == 0) {
        execlp(command, command, (char *)NULL);

        // Executed only if execlp fails.
        perror("execlp");
        _exit(EXIT_FAILURE);
    }

    pid_t wait_result;

    do {
        wait_result = waitpid(pid, NULL, 0);
    } while (wait_result == -1 && errno == EINTR);

    if (wait_result == -1) {
        perror("waitpid");
        return -1;
    }

    return 0;
}

int main(void)
{
    char command[BUFFER_SIZE];

    if (write_message(WELCOME_MESSAGE,
                      sizeof(WELCOME_MESSAGE) - 1) == -1) {
        perror("write");
        return EXIT_FAILURE;
    }

    // Main read-eval-print loop.
    for (;;) {
        if (write_message(PROMPT, sizeof(PROMPT) - 1) == -1) {
            perror("write");
            return EXIT_FAILURE;
        }

        enum read_result result =
            read_command(command, sizeof(command));

        if (result == READ_ERROR) {
            perror("read");
            return EXIT_FAILURE;
        }

        if (result == READ_EOF) {
            break;
        }

        if (result == READ_TOO_LONG) {
            if (write_message(COMMAND_TOO_LONG,
                              sizeof(COMMAND_TOO_LONG) - 1) == -1) {
                perror("write");
                return EXIT_FAILURE;
            }
            continue;
        }

        // Ignore empty commands.
        if (command[0] == '\0') {
            continue;
        }

        if (execute_command(command) == -1) {
            return EXIT_FAILURE;
        }
    }

    return EXIT_SUCCESS;
}


