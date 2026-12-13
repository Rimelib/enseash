
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define BUFFER_SIZE 256
#define PROMPT_BUFFER_SIZE 64

static const char WELCOME_MESSAGE[] =
    "Bienvenue dans le Shell ENSEA.\n"
    "Pour quitter, tapez 'exit'.\n";

static const char PROMPT[] = "enseash % ";
static const char EXIT_PROMPT_FORMAT[] = "enseash [exit:%d] %% ";
static const char SIGNAL_PROMPT_FORMAT[] = "enseash [sign:%d] %% ";
static const char COMMAND_TOO_LONG[] = "Command too long.\n";
static const char EXIT_COMMAND[] = "exit";
static const char GOODBYE_MESSAGE[] = "Bye bye...\n";

// Different situations we can encounter while reading a command.
enum command_status {
    COMMAND_READY,
    COMMAND_END,
    COMMAND_ERROR,
    COMMAND_OVERFLOW
};

/*
 * We use this function for all our messages instead of
 * calling write() directly each time.
 */
static int write_message(const char *message, size_t length)
{
    while (length > 0) {
        ssize_t bytes_written = write(STDOUT_FILENO, message, length);

        if (bytes_written < 0) {
            // We retry if write() was interrupted by a signal.
            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        // If nothing is written, the loop could never end.
        if (bytes_written == 0) {
            errno = EIO;
            return -1;
        }

        // write() may not write everything at once,
        // so we move to the remaining part of the message.
        message += bytes_written;
        length -= (size_t)bytes_written;
    }

    return 0;
}

/*
 * Display the prompt with the result of the last command.
 * Before the first command, we keep the simple prompt from Q1.
 */
static int display_prompt(bool has_previous_command, int status)
{
    char prompt[PROMPT_BUFFER_SIZE];
    int length;

    if (!has_previous_command) {
        return write_message(PROMPT, sizeof(PROMPT) - 1);
    }

    // A normal termination does not necessarily mean success.
    // The program can also return a non-zero exit code.
    if (WIFEXITED(status)) {
        length = snprintf(prompt, sizeof(prompt),
                          EXIT_PROMPT_FORMAT,
                          WEXITSTATUS(status));
    }

    // If the process was killed by a signal,
    // we display the signal number instead of an exit code.
    else if (WIFSIGNALED(status)) {
        length = snprintf(prompt, sizeof(prompt),
                          SIGNAL_PROMPT_FORMAT,
                          WTERMSIG(status));
    } else {
        return write_message(PROMPT, sizeof(PROMPT) - 1);
    }

    // snprintf() only builds the string in memory.
    // We still use write_message() to display it.
    if (length < 0) {
        return -1;
    }

    // Make sure the entire prompt fits in the buffer.
    if ((size_t)length >= sizeof(prompt)) {
        errno = EOVERFLOW;
        return -1;
    }

    return write_message(prompt, (size_t)length);
}

/*
 * Read the command entered by the user and store it
 * as a null-terminated string.
 */
static enum command_status read_command(char *command, size_t capacity)
{
    size_t length = 0;
    bool overflow = false;

    while (true) {
        char character;

        // Reading one byte at a time makes it easier
        // to detect the end of the command.
        ssize_t count = read(STDIN_FILENO,
                             &character,
                             sizeof(character));

        if (count == -1) {
            if (errno == EINTR) {
                continue;
            }

            return COMMAND_ERROR;
        }

        // Ctrl+D on an empty line makes read() return 0.
        if (count == 0) {
            if (length == 0 && !overflow) {
                return COMMAND_END;
            }

            // If we already have some characters,
            // we keep them to process the last command.
            break;
        }

        // The newline marks the end of the command
        // but must not be included in the program name.
        if (character == '\n') {
            break;
        }

        // Keep one byte available for the final '\0'.
        if (length < capacity - 1) {
            command[length++] = character;
        } else {
            // We still read the rest of the line so that
            // it is not interpreted as another command.
            overflow = true;
        }
    }

    command[length] = '\0';

    return overflow ? COMMAND_OVERFLOW : COMMAND_READY;
}

/*
 * Execute the command in a child process.
 * Unlike Q3, we now also retrieve its termination status.
 */
static int execute_command(char *command, int *status)
{
    pid_t child_pid = fork();

    if (child_pid == -1) {
        perror("fork");
        return -1;
    }

    // Only the child executes the command.
    // Otherwise, execvp() would replace our shell itself.
    if (child_pid == 0) {

        // For now, we only support commands without arguments.
        char *arguments[] = {command, NULL};

        execvp(command, arguments);

        // If we reach this point, execvp() has failed.
        // We terminate the child to avoid having a second shell.
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    // The parent waits for the child before continuing.
    // We pass status instead of NULL to retrieve the child's
    // termination information for the next prompt.
    while (waitpid(child_pid, status, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            return -1;
        }
    }

    // This means that fork() and waitpid() worked correctly,
    // not necessarily that the command itself succeeded.
    return 0;
}

int main(void)
{
    char command[BUFFER_SIZE];

    // Store the status of the last executed command.
    int status = 0;

    // We need this flag because there is no previous
    // command when the shell starts.
    bool has_previous_command = false;

    // The welcome message is displayed only once.
    if (write_message(WELCOME_MESSAGE,
                      sizeof(WELCOME_MESSAGE) - 1) == -1) {
        perror("write");
        return EXIT_FAILURE;
    }

    // Main loop: display the prompt, read and execute a command.
    while (true) {

        if (display_prompt(has_previous_command, status) == -1) {
            perror("display_prompt");
            return EXIT_FAILURE;
        }

        enum command_status result =
            read_command(command, sizeof(command));

        if (result == COMMAND_ERROR) {
            perror("read");
            return EXIT_FAILURE;
        }

        // Exit the loop when the user presses Ctrl+D
        // on an empty line or when standard input ends.
        if (result == COMMAND_END) {
            break;
        }

        // Reject commands that do not fit in the buffer.
        if (result == COMMAND_OVERFLOW) {
            if (write_message(COMMAND_TOO_LONG,
                              sizeof(COMMAND_TOO_LONG) - 1) == -1) {
                perror("write");
                return EXIT_FAILURE;
            }

            continue;
        }

         // If the user presses Enter without typing anything,
        // we keep the previous status and display the prompt again.
        if (command[0] == '\0') {
            continue;
        }

        // exit is handled directly by the parent shell.
        // We include '\0' in the comparison to reject names
        // such as "exit123".
        if (strncmp(command, EXIT_COMMAND,
                    sizeof(EXIT_COMMAND)) == 0) {
            break;
        }

        // Pass the address of status so that execute_command()
        // can update it through waitpid().
        if (execute_command(command, &status) == -1) {
            return EXIT_FAILURE;
        }

        // The next prompt can now display the result
        // of the command we have just executed.
        has_previous_command = true;
    }

    // Both exit and Ctrl+D lead here,
    // so we only need to write the goodbye message once.
    if (write_message(GOODBYE_MESSAGE,
                      sizeof(GOODBYE_MESSAGE) - 1) == -1) {
        perror("write");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
