#define _DEFAULT_SOURCE
#include "uart_config.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
/*
Input:
  baud_rate: 
    integer baud rate value, such as 115200
  speed: 
    A pointer to a speed_t variable used to store the matched termios baud-rate constant. speed_t defined in termios
Output:
  Returns 0 on success and stores the corresponding termios baud-rate constant in *speed. Returns -1 on failure
Function:
  Convert an integer baud rate into the corresponding termios baud-rate constant, such as B115200
Error Handling:
  If failed, it sets errno to EINVAL to tells that the input is invalid or the baud rate is not supported
*/

static int baud_to_constant(int baud_rate,speed_t *speed){
  if (speed==NULL){
    errno=EINVAL;
    return -1;
  }
  switch (baud_rate){
    #ifdef B0
      case 0:
        *speed=B0;
        return 0;
    #endif
    #ifdef B1200
      case 1200:
        *speed=B1200;
        return 0;
    #endif
    #ifdef B2400
      case 2400:
        *speed=B2400;
        return 0;
    #endif
    #ifdef B4800
      case 4800:
        *speed=B4800;
        return 0;
    #endif
    #ifdef B9600
      case 9600:
        *speed=B9600;
        return 0;
    #endif
    #ifdef B19200
      case 19200:
        *speed=B19200;
        return 0;
    #endif
    #ifdef B38400
      case 38400:
        *speed=B38400;
        return 0;
    #endif
    #ifdef B57600
      case 57600:
        *speed=B57600;
        return 0;
    #endif
    #ifdef B115200
      case 115200:
        *speed=B115200;
        return 0;
    #endif
    #ifdef B230400
      case 230400:
        *speed=B230400;
        return 0;
    #endif
    #ifdef B460800
      case 460800:
        *speed=B460800;
        return 0;
    #endif
    #ifdef B921600
      case 921600:
        *speed=B921600;
        return 0;
    #endif
    
    default:
      errno=EINVAL;
      return -1;
  }
}
/*
Input:
  opts:
    A pointer to UART configuration defined in uart_config.h. The data_bits field
    specifies the number of data bits for UART transmission
  tio:
    A pointer to termios structure to be modified
Output:
  Returns 0 on success
  Return -1 on failure and errors
Function:
  Configure the character size field in c_cflag according to opts->data_bits
  Supported values are 5, 6, 7, 8
Error Handling:
  If opts or tio is NULL, the function directly returns -1 and sets errno to EINVAL
  If opts->data_bits is not 5, 6, 7, 8 the function directly returns -1 and set errno to EINVAL
  The CSIZE bits are only modified after the input value has been validated
*/

static int set_data_bits(const uart_options_t *opts, struct termios *tio)
{
    // Store the termios character-size flag corresponding to opts->data_bits
    tcflag_t data_flag;
    // Prevent Null pointers
    if (opts == NULL || tio == NULL) {
        errno = EINVAL;
        return -1;
    }

    switch (opts->data_bits) {
    case 5:
        data_flag = CS5;
        break;
    case 6:
        data_flag = CS6;
        break;
    case 7:
        data_flag = CS7;
        break;
    case 8:
        data_flag = CS8;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    // Clean original data bits settings
    tio->c_cflag &= ~CSIZE;
    // Apply the new character-size flag after clearing the old CSIZE bits
    tio->c_cflag |= data_flag;

    return 0;
}

/*
  Input:
    opts:
      A pointer to UART configuration options defined in uart_config.h
      The parity field specifies the UART parity mode with only three
      supported values:
      'N' or 'n' means no parity
      'E' or 'e' means even parity
      'O' or 'o' means odd parity
    tio:
      A pointer to the termios structure to be modified
  Output:
    Returns 0 on success
    Returns -1 on failure and error
  Function:
    Configure UART parity settings in the termios control flag c_cflag
    and input flag c_iflag.
    
    PARENB enables parity generation and checking
    PARODD selects odd parity when parity is enabled
    INPCK enables input parity checking
  Error Handling:
    If opts or tio is NULL, the function returns -1 and sets errno to EINVAL.
    If opts->parity is not 'N', 'n', 'E', 'e', 'O', or 'o', the function
    returns -1 and sets errno to EINVAL.
*/
static int set_parity(const uart_options_t *opts,struct termios *tio){
  // Check for NULL pointers for opts and tio
  if (opts == NULL || tio == NULL) {
    errno = EINVAL;
    return -1;
    }
  switch (opts->parity){
    case 'N':
    case 'n':
      // Disable parity
      tio->c_cflag &= ~PARENB;
      // Disable input parity checking
      tio->c_iflag &= ~INPCK;
      // Since no parity we don't need to set even or odd party bits.
      break;
    
    case 'E':
    case 'e':
      //Enable parity
      tio->c_cflag |= PARENB;
      //Select even parity by clearing PARODD
      tio->c_cflag &= ~PARODD;
      //Enable input parity checking
      tio->c_iflag |= INPCK;
      break;
      
    case 'O':
    case 'o':
      //Enable parity
      tio->c_cflag |= PARENB;
      //Select odd parity by setting PARODD
      tio->c_cflag |= PARODD;
      //Enable input parity checking
      tio->c_iflag |= INPCK;
      break;
      
    default:
      errno=EINVAL;
      return -1;
  }
  return 0;
}
/*
Input:
  opts:
    A pointer to UART configuration options defined in uart_config.h
    The stop_bits field specifies the number of UART stop bits, only
    1 and 2 supported
  tio:
    A pointer to the termios structure to be modified
Output:
  Returns 0 on success
  Returns -1 on failure and error
Function:
  Configure the UART stop-bit setting in the termios control flag c_cflag
  If opts->stop_bits is 1, CSTOPB is cleared to select one stop bit
  If opts->stop_bits is 2, CSTOPB is set to select two stop bits
Error Handling:
  If opts or tio is NULL, the function returns -1 and sets errno to EINVAL
  If opts->stop_bits is not 1 or 2, the function returns -1 and sets errno to EINVAL
  The CSTOPB bit is only modified after the input value has been validated
*/
static int set_stop_bits(const uart_options_t *opts,struct termios *tio){
  if (opts == NULL || tio == NULL) {
    errno = EINVAL;
    return -1;
    }
  switch (opts->stop_bits){
    case 1:
      // Clear CSTOPB to use one stop bit
      tio->c_cflag &= ~CSTOPB;
      break;
    case 2:
      // Set CSTOPB to use two stop bits
      tio->c_cflag |= CSTOPB;
      break;
    default:
      errno=EINVAL;
      return -1;
  }
  return 0;
}

/*
  Input:
    fd:
      File descriptor of an opened UART device
    opts:
     A pointer to UART configuration options defined in uart_config.h
     It specifies baud rate, data bits, parity, stop bits, timeout, and message
    old_tio:
      A pointer to a termios structure used to store the original UART settings.
      The saved settings can later be restored by uart_restore()
  Output:
    Returns 0 on success
    Returns -1 on failure and sets errno
  Function:
    Configure the UART device using POSIX termios
    This function saves the original terminal settings, converts the baud rate
    to a termios speed constant, applies raw mode, sets input/output baud rate,
    configures data bits, parity, stop bits, disables hardware/software flow
    control, sets non-blocking read behavior through VMIN/VTIME, applies the
    new settings, and flushes pending input/output data.
  Error Handling:
    If fd is invalid, the function returns -1 and sets errno to EBADF
    If opts or old_tio is NULL, the function returns -1 and sets errno to EINVAL
    If the baud rate is unsupported, baud_to_constant() returns -1
    If tcgetattr(), cfsetispeed(), cfsetospeed(), tcsetattr(), or tcflush()
    fails, the function returns -1 and preserves the errno set by the failed call
    If data bits, parity, or stop bits are invalid, the corresponding helper
    function returns -1 and sets errno to EINVAL
*/

int uart_configure(int fd,const uart_options_t *opts, struct termios *old_tio){
  struct termios tio;
  speed_t speed;
  
  
  if (fd<0){
    errno=EBADF;
    return -1;
  }
  if (opts==NULL){
    errno=EINVAL;
    return -1;
  }
  if (old_tio==NULL){
    errno=EINVAL;
    return -1;
  }
  if (baud_to_constant(opts->baud_rate,&speed)<0){
    return -1;
  }
  if (tcgetattr(fd,&tio)!=0){
    return -1;
  }
  *old_tio=tio;
  
  cfmakeraw(&tio);
  if (cfsetispeed(&tio,speed)!=0){
    return -1;
  }  
  if (cfsetospeed(&tio,speed)!=0){
    return -1;
  }
  
  if (set_data_bits(opts,&tio)<0){
    return -1;
  }
  
  if (set_parity(opts,&tio)<0){
    return -1;
  }
  
  if (set_stop_bits(opts,&tio)<0){
    return -1;
  }
  // Enable receiver
  tio.c_cflag |= CREAD;
  // Ignore modem control lines, useful for local UART communication
  tio.c_cflag |= CLOCAL;
  // ifdef macro used here since some platforms do not support this
  #ifdef CRTSCTS
    // Disable hardware flow control if supported by the platform
    tio.c_cflag &= ~CRTSCTS;
  #endif
  // Disable software flow control
  tio.c_iflag &= ~(IXON | IXOFF | IXANY);
  // Non-blocking read behavior at the termios level
  tio.c_cc[VMIN] = 0;
  tio.c_cc[VTIME] = 0;
  if (tcsetattr(fd, TCSANOW, &tio) != 0) {
    return -1;
  }
  if (tcflush(fd, TCIOFLUSH) != 0) {
    int saved_errno = errno;
    //tcsetattr() has already applied the new settings
    //try to restore the original settings before returning failure
    tcsetattr(fd, TCSANOW, old_tio);
    errno = saved_errno;
    return -1;
}

  return 0;
}

/*
  Input:
    fd:
      File descriptor of the opened UART device.
    old_tio:
      A pointer to the previously saved termios structure.
      This structure should contain the original UART settings saved by uart_configure()
  Output:
    Returns 0 on success
    Returns -1 on failure and sets errno
  Function:
    Restore the UART device to its original terminal settings using tcsetattr()
  Error Handling:
    If fd is invalid, the function returns -1 and sets errno to EBADF
    If old_tio is NULL, the function returns -1 and sets errno to EINVAL
    If tcsetattr() fails, the function returns -1 and preserves the errno set by tcsetattr()
 */
 
int uart_restore(int fd,const struct termios *old_tio){
   if (fd<0){
    errno=EBADF;
    return -1;
  }
  if (old_tio==NULL){
    errno=EINVAL;
    return -1;
  }
  if (tcsetattr(fd,TCSANOW,old_tio)==-1){
    return -1;
  }

  return 0;
}
