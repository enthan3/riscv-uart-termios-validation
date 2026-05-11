# RISC-V UART Termios Validation Utility

This project implements a Linux user-space UART test program using the POSIX `termios` API.

The program opens a UART device such as `/dev/ttyS0`, `/dev/ttyUSB0`, or `/dev/ttyACM0`, configures UART parameters, transmits a test message, waits for incoming data using `poll()`, and prints any received data to the console.

This program is intended for Linux-based embedded boards, including RISC-V Linux boards where UART devices are exposed through the Linux TTY subsystem.

## Features

- Configure UART baud rate
- Configure data bits: 5, 6, 7, or 8
- Configure parity: none, even, or odd
- Configure stop bits: 1 or 2
- Use raw terminal mode for byte-oriented UART communication
- Transmit a user-provided test message
- Receive incoming data using `poll()` with timeout
- Handle partial writes using a `write_all()` helper
- Handle invalid device paths
- Handle permission errors
- Handle read/write failures
- Restore the original UART settings before exiting

## Project Structure

```text
├── main.c
├── uart_config.c
├── uart_config.h
├── Makefile
└── README.md
```
## Build
Build the program with
```bash
make
```
This produces the executable
```bash
./uart_test
```
To clean generated files:
```bash
make clean
```

## Usage
```bash
./uart_test <device> [baud_rate] [data_bits] [parity] [stop_bits] [timeout_ms] [message]
```

## Arguments
| Argument       | Description                                                         | Default |
|----------------|---------------------------------------------------------------------|-------|
| `<device>`     | UART device path, such as `/dev/ttyS0`, `/dev/ttyUSB0`, or `/dev/ttyACM0` | Required |
| `[baud_rate]`  | UART baud rate                                                      | `115200` |
| `[data_bits]`  | Number of data bits: `5`, `6`, `7`, or `8`                          | `8`   |
| `[parity]`     | Parity mode: `N`, `E`, or `O`                                       | `N`   |
| `[stop_bits]`  | Number of stop bits: `1` or `2`                                     | `1`   |
| `[timeout_ms]` | Receive timeout in milliseconds                                     | `3000` |
| `[message]`    | Message to transmit                                    | `This is a test message!\r\n`    |

## Examples
Run with full UART configuration:
```bash
./uart_test /dev/ttyS8 115200 8 N 1 3000 $'Hello UART\r\n'
```
Run with 9600 baud, 7 data bits, even parity, and 1 stop bit:
```bash
./uart_test /dev/ttyS8 9600 7 E 1 5000 "test"
```
On a RISC-V Linux board, replace the device path with the UART device exposed by the board, for example:
```bash
./uart_test /dev/ttyS8 115200 8 N 1 3000 $'Hello UART\r\n'
```

## Permission Issues
If opening the UART device fails with Permission denied, run the program with `sudo`:
```bash
sudo ./uart_test /dev/ttyUSB0 115200 8 N 1 3000 $'Hello UART\r\n'
```

## Checking Available UART Devices
To list common UART device files:
```bash
ls /dev/ttyS* /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```
An example of devices name would be:
```text
/dev/ttyS0
/dev/ttyS1
/dev/ttyUSB0
/dev/ttyACM0
```

## Error Handling
The program handles several common UART failure cases:

- Invalid device path
- Permission denied when opening the UART device
- Unsupported or invalid command-line parameters
- Failed termios configuration
- Partial writes
- Interrupted system calls with EINTR
- Non-blocking write readiness using poll()
- Read timeout using poll()
- UART read failures
- UART device hangup or polling errors
- Restore failure when resetting the original terminal settings

## Experiments
This program was tested on an Orange Pi RV2 RISC-V development board
The result screenshots are saved in the `Results/screenshots/` directory
```text
├── Results/
│   └── screenshots/
```

After compiling the program with `make`, the following tests were performed:
### Test 1: Run Without Arguments
**Purpose:**
Verify that the program detects missing command-line arguments and prints usage information
**Command:**
```bash
./uart_test
```
**Expected Result:**
- The program should not crash
- The program should print the correct usage message
- The program should exit with failure status

### Test 2: Invalid UART Device Path
**Purpose:**
Verify that the program handles an invalid UART device path correctly
**Command:**
```bash
./uart_test /dev/invalid_uart
```
**Expected Result**:
- The program should fail to open the device
- An error message should be printed
- The program should exit safely

### Test 3: Unsupported Baud Rate
**Purpose:**
Verify that the program rejects unsupported baud rate values
**Command:**
```bash
./uart_test /dev/ttyS8 12345
```
**Expected Result:**
- The program should detect that 12345 is not a supported baud rate
- An error message should be printed
- The UART device should not be configured with invalid settings

### Test 4: UART Loopback Test
**Purpose:**
Verify that the program can transmit and receive data through the UART interface
**Hardware Setup:**
- Board: Orange Pi RV2
- UART device: `/dev/ttyS8`
- Baud rate: `115200`
- Data bits: `8`
- Parity: `N`
- Stop bits: `1`
- TX and RX pins connected together for loopback testing

**Command:**
```bash
./uart_test /dev/ttyS8 115200 8 N 1 3000
```
**Expected Result:**
- The program configures the UART device successfully
- The test message is transmitted
- The same message is received back through the loopback connection
- The received data is printed to the terminal

### Test 5: Receive Timeout Handling
**Purpose:**
Verify that the program does not block forever when no data is received
**Hardware Setup:**
- Board: Orange Pi RV2
- UART device: `/dev/ttyS8`
- Baud rate: `115200`
- Data bits: `8`
- Parity: `N`
- Stop bits: `1`
- TX and RX pins were connected together, but an empty message was used so no payload was transmitted

**Command:**
```bash
./uart_test /dev/ttyS8 115200 8 N 1 3000 ""
```
**Expected Result:**
- The program waits for incoming data
- If no data is received within `3000` ms, the receive operation times out
- The program prints a timeout message
- The program exits safely
