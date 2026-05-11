#include "uart_config.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
/*
  Input:
    A pointer to a string that contains program name. This is usually argv[0]
    from main() 
  Output:
    No return value
  Function:
    Print the command-line usage information to stderr
  Error Handling:
    This function does not perform input validation and does not set errno
*/

static void print_usage(const char *program)
{
    fprintf(stderr,
            "Usage:\n"
            "  %s <device> [baud_rate] [data_bits] [parity] [stop_bits] [timeout_ms] [message]\n\n"
            "Examples:\n"
            "  %s /dev/ttyUSB0\n"
            "  %s /dev/ttyUSB0 115200 8 N 1 3000 \"Hello UART\\r\\n\"\n"
            "  %s /dev/ttyS0 9600 7 E 1 5000 \"test\"\n\n"
            "Arguments:\n"
            "  device      UART device path, for example /dev/ttyS0, /dev/ttyUSB0, /dev/ttyACM0\n"
            "  baud_rate   Default: 115200\n"
            "  data_bits   5, 6, 7, or 8. Default: 8\n"
            "  parity      N, E, or O. Default: N\n"
            "  stop_bits   1 or 2. Default: 1\n"
            "  timeout_ms  Poll timeout in milliseconds. Default: 3000\n"
            "  message     Message to transmit. Default: \"This is a test message!\\r\\n\"\n",
            program, program, program, program);
}


/*
  Input:
    s:
      A pointer to the input string that to be parsed as integer
    min_value:
      The minimum allowed integer value
    max_value:
      The maximum allowed integer value
    out:
      A pointer to an integer variable used to store the parsed value
  Output:
    Returns 0 on success and stores the parsed integer value in *out
    Returns -1 on failure and sets errno to EINVAL if the input string
    is invalid,out is NULL, s is NULL, parsed value is outside the
    allowed range
  Function:
    Parse a decimal integer from a string and verify that the parsed value is
    within the range [min_value, max_value]
    This function uses strtol() to convert the input string to a long integer.
    It rejects empty strings, strings with non-numeric trailing characters,
    conversion errors, and values outside the specified range
    The parsed value is only written to *out after all validation checks have
    passed
  Error Handling:
    If s or out is NULL, the function returns -1 and sets errno to EINVAL
    If strtol() fails, if no valid digits are found, if extra characters remain
    after the number, or if the value is outside [min_value, max_value], the
    function returns -1 and sets errno to EINVAL
*/

static int parse_int_range(const char *s, int min_value, int max_value, int *out)
{
    char *end = NULL;
    long value;

    if (s == NULL || out == NULL) {
        errno = EINVAL;
        return -1;
    }

    errno = 0;
    value = strtol(s, &end, 10);

    if (errno != 0 || end == s || *end != '\0' ||
        value < min_value || value > max_value) {
        errno = EINVAL;
        return -1;
    }

    *out = (int)value;
    return 0;
}
/*
  This function directly calls parse_int_range function, same error handling mechanisms
  as parse_int_range
  Input:
    s:
      A pointer to the input string to be parsed as a UART baud rate
    baud_rate:
      A pointer to an integer variable used to store the parsed baud rate
      if the input string is valid
  Output:
    Returns 0 on success and stores the parsed baud rate in *baud_rate
    Returns -1 on failure and sets errno to EINVAL if the input string is
    invalid, if s is NULL, if baud_rate is NULL, or if the parsed value is
    outside the allowed range
  Function:
    Parse a decimal integer from a string and validate it as a positive UART
    baud rate value
    This function reuses parse_int_range() to ensure that the baud rate is
    within the range [1, INT_MAX]. The actual check for whether the baud rate
    is supported by termios is performed later by uart_configure() through the
    baud-rate conversion logic
*/
static int parse_baud_rate(const char *s, int *baud_rate)
{
    return parse_int_range(s, 1, INT_MAX, baud_rate);
}

/*
  Input:
    s:
      A pointer to the input string specifying the UART parity mode.
      The string must contain exactly one character
    parity:
      A pointer to a character variable used to store the normalized
      parity value if the input string is valid
  Output:
    Returns 0 on success and stores the normalized parity mode in *parity
    Returns -1 on failure and sets errno to EINVAL if the input string is
    invalid, if s is NULL, if parity is NULL, or if the input string is not
    exactly one supported parity character
  Function:
    Parse and validate the UART parity option from a command-line string
    Supported values are:
      'N' or 'n' for no parity
      'E' or 'e' for even parity
      'O' or 'o' for odd parity
    The function normalizes lowercase input to uppercase before storing it
    in *parity. For example, both 'n' and 'N' are stored as 'N'
  Error Handling:
    If s or parity is NULL, the function returns -1 and sets errno to EINVAL
    If s is an empty string, contains more than one character, or is not one
    of 'N', 'n', 'E', 'e', 'O', or 'o', the function returns -1 and sets errno
    to EINVAL
    The output variable *parity is only modified after the input has been
    validated successfully
*/

static int parse_parity(const char *s, char *parity)
{
    if (s == NULL || parity == NULL || s[0] == '\0' || s[1] != '\0') {
        errno = EINVAL;
        return -1;
    }

    switch (s[0]) {
    case 'N':
    case 'n':
        *parity = 'N';
        return 0;

    case 'E':
    case 'e':
        *parity = 'E';
        return 0;

    case 'O':
    case 'o':
        *parity = 'O';
        return 0;

    default:
        errno = EINVAL;
        return -1;
    }
}
/*
  Input:
    fd:
      File descriptor of an opened UART device
    buf:
      A pointer to the buffer containing the data to be transmitted
    len:
      Number of bytes to transmit from buf.
    timeout_ms:
      Timeout value in milliseconds used when waiting for the UART device
      to become writable after write() returns EAGAIN or EWOULDBLOCK
  Output:
    Returns 0 on success after all len bytes have been written
    Returns -1 on failure and sets errno to indicate the error
  Function:
    Write all bytes from the given buffer to the UART device
    This function handles partial writes by repeatedly calling write() until
    all bytes have been transmitted. If write() is interrupted by a signal
    with EINTR, the function retries the write operation
    If the UART file descriptor is non-blocking and write() returns EAGAIN
    or EWOULDBLOCK, the function uses poll() with POLLOUT to wait until the
    device becomes writable or the timeout expires
    The function also checks for poll error events such as POLLNVAL, POLLERR,
    and POLLHUP
  Error Handling:
    If fd is invalid or buf is NULL, the function returns -1 and sets errno
    to EINVAL
    If write() returns 0, the function treats it as an I/O failure, returns -1,
    and sets errno to EIO
    If write() is interrupted by a signal, the function retries automatically
    If write() would block, the function waits for the file descriptor to become
    writable using poll()
    If poll() times out, the function returns -1 and sets errno to ETIMEDOUT
    If poll() reports POLLNVAL, the function returns -1 and sets errno to EBADF
    If poll() reports POLLERR or POLLHUP, the function returns -1 and sets errno
    to EIO
    For other write() or poll() failures, the function returns -1 and preserves
    the errno value set by the failed system call.
*/


static int write_all(int fd, const char *buf, size_t len, int timeout_ms)
{
    size_t total = 0;

    if (fd < 0 || buf == NULL) {
        errno = EINVAL;
        return -1;
    }

    while (total < len) {
        ssize_t n = write(fd, buf + total, len - total);

        if (n > 0) {
            total += (size_t)n;
            continue;
        }

        if (n == 0) {
            errno = EIO;
            return -1;
        }

        if (errno == EINTR) {
            continue;
        }

        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            struct pollfd pfd;

            pfd.fd = fd;
            pfd.events = POLLOUT;
            pfd.revents = 0;

            int ret = poll(&pfd, 1, timeout_ms);

            if (ret > 0) {
                if (pfd.revents & POLLOUT) {
                    continue;
                }

                if (pfd.revents & POLLNVAL) {
                    errno = EBADF;
                    return -1;
                }

                if (pfd.revents & (POLLERR | POLLHUP)) {
                    errno = EIO;
                    return -1;
                }

                errno = EIO;
                return -1;
            }

            if (ret == 0) {
                errno = ETIMEDOUT;
                return -1;
            }

            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        return -1;
    }

    return 0;
}

/*
  Input:
    fd:
      File descriptor of an opened UART device
  Output:
    Returns 0 on success after all queued output data has been transmitted
    Returns -1 on failure and sets errno to indicate the error
  Function:
    Wait until all data written to the UART device has been physically
    transmitted or drained from the output queue
    This function wraps tcdrain() and retries automatically if tcdrain() is
    interrupted by a signal with EINTR
    It is typically called after write_all() to make sure the transmitted
    message has actually been sent out by the UART driver before the program
    continues to receive data, restore terminal settings, or close the device
  Error Handling:
    If fd is invalid, the function returns -1 and sets errno to EBADF
    If tcdrain() is interrupted by a signal, the function retries automatically
    If tcdrain() fails for any other reason, the function returns -1 and
    preserves the errno value set by tcdrain()
*/

static int drain_uart_output(int fd)
{
    if (fd < 0) {
        errno = EBADF;
        return -1;
    }

    while (tcdrain(fd) != 0) {
        if (errno == EINTR) {
            continue;
        }

        return -1;
    }

    return 0;
}
/*
  Input:
    fd:
      File descriptor of an opened UART device
    timeout_ms:
      Timeout value in milliseconds used by poll() while waiting for incoming
      UART data
  Output:
    Returns the total number of bytes received on success
    Returns 0 if no data is received before the timeout expires
    Returns -1 on failure and sets errno or prints the corresponding error
    message
  Function:
    Receive data from the UART device using poll() as the timeout mechanism
    This function waits until the UART file descriptor becomes readable. If data
    is available, it repeatedly calls read() to read all currently available
    bytes into a local buffer and prints the received bytes to stdout
    The function handles non-blocking UART reads. If read() returns EAGAIN or
    EWOULDBLOCK, it means no more data is currently available, so the function
    stops reading and returns the number of bytes already received
    If poll() is interrupted by a signal with EINTR, the function retries the
    poll() operation
  Error Handling:
    If fd is invalid, the function returns -1 and sets errno to EBADF
    If poll() is interrupted by a signal, the function retries automatically
    If poll() times out before any data is received, the function prints a
    timeout message and returns 0
    If poll() reports POLLNVAL, the function returns -1 and sets errno to EBADF
    If poll() reports POLLERR or POLLHUP, the function returns -1 and sets errno
    to EIO
    If read() is interrupted by a signal, the function retries automatically
    If read() returns EAGAIN or EWOULDBLOCK, the function treats it as the end
    of currently available data and returns the number of bytes received so far
    If read() fails for any other reason, the function returns -1 and preserves
    the errno value set by read()
*/

static int receive_with_timeout(int fd, int timeout_ms)
{
    char buffer[256];
    int total_received = 0;
    struct pollfd pfd;

    if (fd < 0) {
        errno = EBADF;
        return -1;
    }

    pfd.fd = fd;
    pfd.events = POLLIN;
    pfd.revents = 0;

    while (1) {
        int ret;

        pfd.revents = 0;
        ret = poll(&pfd, 1, timeout_ms);

        if (ret < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("poll for UART read");
            return -1;
        }

        if (ret == 0) {
            if (total_received == 0) {
                printf("No data received within %d ms.\n", timeout_ms);
            }

            return total_received;
        }

        if (pfd.revents & POLLNVAL) {
            errno = EBADF;
            perror("poll: invalid UART file descriptor");
            return -1;
        }

        if (pfd.revents & POLLIN) {
            while (1) {
                ssize_t n = read(fd, buffer, sizeof(buffer));

                if (n > 0) {
                    total_received += (int)n;

                    printf("Received %zd bytes: ", n);
                    fwrite(buffer, 1, (size_t)n, stdout);
                    printf("\n");

                    continue;
                }

                if (n == 0) {
                    break;
                }

                if (errno == EINTR) {
                    continue;
                }

                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;
                }

                perror("read from UART");
                return -1;
            }

            return total_received;
        }

        if (pfd.revents & (POLLERR | POLLHUP)) {
            errno = EIO;
            perror("UART device error or hangup");
            return -1;
        }

        errno = EIO;
        perror("unexpected poll event");
        return -1;
    }
}
/*
  Input:
    device:
      A pointer to a string containing the UART device path that failed to
      open, such as /dev/ttyS0, /dev/ttyUSB0, or /dev/ttyACM0
    saved_errno:
      The errno value saved immediately after open() failed
  Output:
    No return value
  Function:
    Print a user-friendly diagnostic message for common UART open() failures
    This function explains why opening the UART device may have failed and
    provides practical hints for resolving the problem. It handles common
    cases such as a missing device path, insufficient permissions, or a device
    path that exists but is not usable as a UART interface

  Error Handling:
    This function does not modify errno intentionally and does not return an
    error status
    If saved_errno is ENOENT, the function suggests checking available UART
    device files under /dev
    If saved_errno is EACCES or EPERM, the function suggests using sudo or
    adding the current user to the dialout group
    If saved_errno is ENODEV or ENXIO, the function indicates that the device
    path exists but is not currently available as a usable UART interface
    If device is NULL, fprintf() may produce undefined behavior when using the
    %s format specifier. Therefore, the caller should pass a valid device path.
*/
static void print_open_error_hint(const char *device, int saved_errno)
{
    fprintf(stderr, "Failed to open UART device: %s\n", device);

    if (saved_errno == ENOENT) {
        fprintf(stderr,
                "Hint: the device path does not exist. Check available UART devices with:\n"
                "  ls /dev/ttyS* /dev/ttyUSB* /dev/ttyACM* 2>/dev/null\n");
    } else if (saved_errno == EACCES || saved_errno == EPERM) {
        fprintf(stderr,
                "Hint: permission denied. Try running with sudo, or add your user to the dialout group:\n"
                "  sudo usermod -aG dialout $USER\n"
                "Then log out and log back in.\n");
    } else if (saved_errno == ENODEV || saved_errno == ENXIO) {
        fprintf(stderr,
                "Hint: the path exists, but the device is not available as a usable UART interface.\n");
    }
}

/*
  Input:
    argc:
      Number of command-line arguments passed to the program
    argv:
      Array of command-line argument strings
      Expected format:
        argv[0]: program name
        argv[1]: UART device path, such as /dev/ttyS0 or /dev/ttyUSB0
        argv[2]: optional baud rate
        argv[3]: optional data bits
        argv[4]: optional parity mode
        argv[5]: optional stop bits
        argv[6]: optional timeout in milliseconds
        argv[7]: optional message to transmit
  Output:
    Returns EXIT_SUCCESS if the UART device is opened, configured, written to,
    optionally read from, restored, and closed successfully
    Returns EXIT_FAILURE if argument parsing fails, UART opening fails, UART
    configuration fails, writing fails, draining fails, receiving fails, restoring
    fails, or closing fails
  Function:
    Main entry point of the UART test program
    This function parses command-line arguments, applies default UART settings,
    opens the UART device, configures it using uart_configure(), transmits a
    test message using write_all(), waits for all output data to be drained
    using tcdrain() through drain_uart_output(), receives incoming data using
    receive_with_timeout(), restores the original UART settings, and closes the
    device
    Default UART configuration:
      baud_rate: 115200
      data_bits: 8
      parity:    N
      stop_bits: 1
      timeout:   3000 ms
      message:   "This is a test message!\r\n"
    The function uses a cleanup section to make sure that resources are released
    correctly and that the original UART settings are restored after successful
    configuration
  Error Handling:
    If the number of command-line arguments is invalid, the function prints the
    usage message and returns EXIT_FAILURE
    If baud rate, data bits, parity, stop bits, or timeout parsing fails, the
    function prints a specific error message and returns EXIT_FAILURE
    If open() fails, the function saves errno, prints the open() error using
    perror(), prints an additional user-friendly hint using
    print_open_error_hint(), and returns EXIT_FAILURE
    If uart_configure() fails, the function prints the error message and jumps
    to cleanup
    If write_all() fails, the function prints the error message and jumps to
    cleanup
    If drain_uart_output() fails, the function prints the error message and
    jumps to cleanup
    If receive_with_timeout() fails, the function jumps to cleanup
    During cleanup, if the UART device has already been configured, the function
    attempts to restore the original terminal settings using uart_restore()
    The function also closes the UART file descriptor if it was opened. If
    uart_restore() or close() fails, the function prints the corresponding error
    message and returns EXIT_FAILURE
*/
int main(int argc, char *argv[])
{
    const char *device;
    const char *message = "This is a test message!\r\n";

    int baud_rate = 115200;
    int data_bits = 8;
    char parity = 'N';
    int stop_bits = 1;
    int timeout_ms = 3000;

    int fd = -1;
    int configured = 0;
    int exit_status = EXIT_FAILURE;
    struct termios old_tio;

    if (argc < 2 || argc > 8) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    device = argv[1];

    if (argc >= 3) {
        if (parse_baud_rate(argv[2], &baud_rate) != 0) {
            fprintf(stderr, "Invalid baud rate: %s\n", argv[2]);
            return EXIT_FAILURE;
        }
    }

    if (argc >= 4) {
        if (parse_int_range(argv[3], 5, 8, &data_bits) != 0) {
            fprintf(stderr, "Invalid data bits: %s. Supported values: 5, 6, 7, 8\n", argv[3]);
            return EXIT_FAILURE;
        }
    }

    if (argc >= 5) {
        if (parse_parity(argv[4], &parity) != 0) {
            fprintf(stderr, "Invalid parity: %s. Supported values: N, E, O\n", argv[4]);
            return EXIT_FAILURE;
        }
    }

    if (argc >= 6) {
        if (parse_int_range(argv[5], 1, 2, &stop_bits) != 0) {
            fprintf(stderr, "Invalid stop bits: %s. Supported values: 1, 2\n", argv[5]);
            return EXIT_FAILURE;
        }
    }

    if (argc >= 7) {
        if (parse_int_range(argv[6], 0, INT_MAX, &timeout_ms) != 0) {
            fprintf(stderr, "Invalid timeout_ms: %s\n", argv[6]);
            return EXIT_FAILURE;
        }
    }

    if (argc >= 8) {
        message = argv[7];
    }

    uart_options_t opts = {
        .device = device,
        .baud_rate = baud_rate,
        .data_bits = data_bits,
        .parity = parity,
        .stop_bits = stop_bits,
        .timeout_ms = timeout_ms,
        .message = message
    };

    fd = open(opts.device, O_RDWR | O_NOCTTY | O_NONBLOCK);

    if (fd < 0) {
        int saved_errno = errno;

        perror("open UART device");
        print_open_error_hint(opts.device, saved_errno);

        return EXIT_FAILURE;
    }

    if (uart_configure(fd, &opts, &old_tio) != 0) {
        perror("uart_configure");
        goto cleanup;
    }

    configured = 1;

    printf("UART configuration:\n");
    printf("  device     : %s\n", opts.device);
    printf("  baud_rate  : %d\n", opts.baud_rate);
    printf("  data_bits  : %d\n", opts.data_bits);
    printf("  parity     : %c\n", opts.parity);
    printf("  stop_bits  : %d\n", opts.stop_bits);
    printf("  timeout_ms : %d\n", opts.timeout_ms);

    if (write_all(fd, opts.message, strlen(opts.message), opts.timeout_ms) != 0) {
        perror("write_all");
        goto cleanup;
    }

    if (drain_uart_output(fd) != 0) {
        perror("tcdrain");
        goto cleanup;
    }

    printf("Transmitted %zu bytes.\n", strlen(opts.message));

    if (receive_with_timeout(fd, opts.timeout_ms) < 0) {
        goto cleanup;
    }

    exit_status = EXIT_SUCCESS;

cleanup:
    if (configured) {
        if (uart_restore(fd, &old_tio) != 0) {
            perror("uart_restore");
            exit_status = EXIT_FAILURE;
        }
    }

    if (fd >= 0) {
        if (close(fd) != 0) {
            perror("close UART device");
            exit_status = EXIT_FAILURE;
        }
    }

    return exit_status;
}