
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define BUFFER_SIZE 256

static const char WELCOME_MESSAGE[] =
    "Bienvenue dans le Shell ENSEA.\n"
    "Pour quitter, tapez 'exit'.\n";

static const char PROMPT[] = "enseash % ";
static const char COMMAND_TOO_LONG[] = "Command too long.\n";
static const char EXIT_COMMAND[] = "exit";
static const char GOODBYE_MESSAGE[] = "Bye bye...\n";

/* Possible outcomes of reading a command. */
enum command_status {
    COMMAND_READY,
    COMMAND_END,
    COMMAND_ERROR,
    COMMAND_OVERFLOW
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
            // Retry if the system call was interrupted by a signal.
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        // Prevent an infinite loop if no progress is made.
        if (bytes_written == 0) {
            errno = EIO;
            return -1;
        }

        // Move to the remaining unwritten bytes.
        message += bytes_written;
        length -= (size_t)bytes_written;
    }

    return 0;
}

/*
 * Read one command from standard input.
 * Discard excess bytes to keep the next command intact.
 */
static enum command_status read_command(char *command, size_t capacity)
{
    size_t length = 0;
    bool overflow = false;

    while (true) {
        char character;

        // Read one byte at a time to detect the end of the command.
        ssize_t count = read(STDIN_FILENO,
                             &character,
                             sizeof(character));

        if (count == -1) {
            // Retry an interrupted read.
            if (errno == EINTR) {
                continue;
            }
            return COMMAND_ERROR;
        }

        // Detect EOF when no command remains to be processed.
        if (count == 0) {
            if (length == 0 && !overflow) {
                return COMMAND_END;
            }
            break;
        }

        if (character == '\n') {
            break;
        }

        // Reserve one byte for the null terminator.
        if (length < capacity - 1) {
            command[length++] = character;
        } else {
            // Discard excess bytes until the end of the line.
            overflow = true;
        }
    }

    command[length] = '\0';

    return overflow ? COMMAND_OVERFLOW : COMMAND_READY;
}

/*
 * Run a simple command in a child process
 * and wait for its termination.
 */
static int execute_command(char *command)
{
    pid_t child_pid = fork();

    if (child_pid == -1) {
        perror("fork");
        return -1;
    }

    // Run the command in the child to preserve the parent shell.
    if (child_pid == 0) {
        char *arguments[] = {command, NULL};

        execvp(command, arguments);

        // Only reached if execvp fails.
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    // Wait for the child before displaying a new prompt.
    // Retry if the waiting system call is interrupted by a signal.
    while (waitpid(child_pid, NULL, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            return -1;
        }
    }

    return 0;
}

int main(void)
{
    char command[BUFFER_SIZE];

    // Display the welcome message only once.
    if (write_message(WELCOME_MESSAGE,
                      sizeof(WELCOME_MESSAGE) - 1) == -1) {
        perror("write");
        return EXIT_FAILURE;
    }

    // Main read-eval-print loop.
    while (true) {

        if (write_message(PROMPT, sizeof(PROMPT) - 1) == -1) {
            perror("write");
            return EXIT_FAILURE;
        }

        enum command_status result =
            read_command(command, sizeof(command));

        if (result == COMMAND_ERROR) {
            perror("read");
            return EXIT_FAILURE;
        }

        // Leave the shell when standard input reaches EOF.
        if (result == COMMAND_END) {
            break;
        }

        if (result == COMMAND_OVERFLOW) {
            if (write_message(COMMAND_TOO_LONG,
                              sizeof(COMMAND_TOO_LONG) - 1) == -1) {
                perror("write");
                return EXIT_FAILURE;
            }
            continue;
        }

        // Do not create a child for an empty command.
        if (command[0] == '\0') {
            continue;
        }

        // Handle the built-in exit command without creating a child.
        if (strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == 0) {
            break;
        }

        if (execute_command(command) == -1) {
            return EXIT_FAILURE;
        }
    }

    // Display the goodbye message for both exit and EOF.
    if (write_message(GOODBYE_MESSAGE,
                      sizeof(GOODBYE_MESSAGE) - 1) == -1) {
        perror("write");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
