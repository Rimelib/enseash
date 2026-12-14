
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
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
    COMMAND_READY,
    COMMAND_END,
    COMMAND_ERROR,
    COMMAND_OVERFLOW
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

        // Avoid getting stuck if no bytes are written.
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

    // A non-zero exit code is still a normal termination.
    if (WIFEXITED(status)) {
        length = snprintf(prompt, sizeof(prompt),
                          EXIT_PROMPT_FORMAT,
                          WEXITSTATUS(status), elapsed_ms);
    } else if (WIFSIGNALED(status)) {
        length = snprintf(prompt, sizeof(prompt),
                          SIGNAL_PROMPT_FORMAT,
                          WTERMSIG(status), elapsed_ms);
    } else {
        return write_message(PROMPT, sizeof(PROMPT) - 1);
    }

    if (length < 0) {
        return -1;
    }

    // snprintf() can return a length larger than the buffer.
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

        ssize_t count = read(STDIN_FILENO,
                             &character,
                             sizeof(character));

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
            // Read the rest of the line without storing it.
            overflow = true;
        }
    }

    command[length] = '\0';

    return overflow ? COMMAND_OVERFLOW : COMMAND_READY;
}

/* Spaces and tabs are used to separate arguments. */
static bool is_separator(char character)
{
    return character == ' ' || character == '\t';
}

/*
 * Split the command in place.
 * All arguments point to words inside the original command buffer.
 */
static int split_arguments(char *command, char *arguments[],
                           size_t capacity)
{
    size_t count = 0;
    char *current = command;

    while (*current != '\0') {

        // Skip spaces and tabs before the next word.
        while (is_separator(*current)) {
            current++;
        }

        if (*current == '\0') {
            break;
        }

        // Keep one last slot for the NULL required by execvp().
        if (count + 1 >= capacity) {
            errno = E2BIG;
            return -1;
        }

        // We only store the address, not a copy of the word.
        arguments[count++] = current;

        // Move forward until we reach the end of this word.
        while (*current != '\0' && !is_separator(*current)) {
            current++;
        }

        // Replace the separator with '\0' to end the current word.
        if (*current != '\0') {
            *current = '\0';
            current++;
        }
    }

    // execvp() needs to know where the argument list ends.
    arguments[count] = NULL;

    return (int)count;
}

/* Compute the elapsed time in whole milliseconds. */
static long long calculate_elapsed_ms(struct timespec start,
                                      struct timespec end)
{
    // tv_nsec can decrease when we cross a second boundary.
    long long elapsed_ns =
        (long long)(end.tv_sec - start.tv_sec) * NS_PER_SECOND
        + (end.tv_nsec - start.tv_nsec);

    return elapsed_ns / NS_PER_MS;
}

/* Execute the program with its arguments and retrieve its result. */
static int execute_command(char *arguments[], int *status,
                           long long *elapsed_ms)
{
    struct timespec start;
    struct timespec end;

    // Start measuring before creating the child.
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

        // Unlike Q5, we now pass the whole argument array.
        // The first element is the name of the program to run.
        execvp(arguments[0], arguments);

        // If execvp() returns, only the child must terminate.
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    // Wait for the child, retrying if a signal interrupts the wait.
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

    // One extra pointer is needed for the final NULL.
    char *arguments[MAX_ARGUMENTS + 1];

    int status = 0;
    long long elapsed_ms = 0;
    bool has_previous_command = false;

    if (write_message(WELCOME_MESSAGE,
                      sizeof(WELCOME_MESSAGE) - 1) == -1) {
        perror("write");
        return EXIT_FAILURE;
    }

    // Main loop: display, read, split and execute.
    while (true) {

        if (display_prompt(has_previous_command,
                           status, elapsed_ms) == -1) {
            perror("display_prompt");
            return EXIT_FAILURE;
        }

        enum command_status result =
            read_command(command, sizeof(command));

        if (result == COMMAND_ERROR) {
            perror("read");
            return EXIT_FAILURE;
        }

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

        // Split the line before trying to execute anything.
        int argument_count = split_arguments(
            command, arguments, MAX_ARGUMENTS + 1);

        if (argument_count == -1) {
            perror("split_arguments");
            continue;
        }

        // A line containing only spaces or tabs is empty too.
        if (argument_count == 0) {
            continue;
        }

        // Only exit without additional arguments is handled for now.
        if (argument_count == 1 &&
            strncmp(arguments[0], EXIT_COMMAND,
                    sizeof(EXIT_COMMAND)) == 0) {
            break;
        }

        if (execute_command(arguments,
                            &status, &elapsed_ms) == -1) {
            return EXIT_FAILURE;
        }

        has_previous_command = true;
    }

    // Both exit and EOF use the same goodbye message.
    if (write_message(GOODBYE_MESSAGE,
                      sizeof(GOODBYE_MESSAGE) - 1) == -1) {
        perror("write");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
