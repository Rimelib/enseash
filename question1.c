
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static const char WELCOME_MESSAGE[] =
    "Bienvenue dans le Shell ENSEA.\n"
    "Pour quitter, tapez 'exit'.\n";

static const char PROMPT[] = "enseash % ";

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

        // Continue if only part of the message was written.
        message += bytes_written;
        length -= (size_t)bytes_written;
    }

    return 0;
}

int main(void)
{
    if (write_message(WELCOME_MESSAGE, sizeof(WELCOME_MESSAGE) - 1) == -1 ||
        write_message(PROMPT, sizeof(PROMPT) - 1) == -1) {
        perror("write");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
