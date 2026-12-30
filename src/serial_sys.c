/* POSIX serial port + hardware modem-line + PTY test helper for bloodline.
 * Targets Linux (including custom baud via termios2/BOTHER) and macOS. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#ifdef __APPLE__
#include <IOKit/serial/ioss.h>
#include <mach-o/dyld.h>
#endif

#ifdef __linux__
/* Avoid header conflicts with <termios.h> by declaring asm-generic termios2 constants cleanly. */
#include <asm/ioctls.h>
struct termios2 {
    uint32_t c_iflag;
    uint32_t c_oflag;
    uint32_t c_cflag;
    uint32_t c_lflag;
    uint8_t  c_line;
    uint8_t  c_cc[19];
    uint32_t c_ispeed;
    uint32_t c_ospeed;
};
#ifndef BOTHER
#define BOTHER 0010000
#endif
#ifndef CBAUD
#define CBAUD  0010017
#endif
#endif

/* Bitmask returned by bloodline_serial_get_lines */
#define BC_LINE_DTR (1 << 0)
#define BC_LINE_RTS (1 << 1)
#define BC_LINE_CTS (1 << 2)
#define BC_LINE_DSR (1 << 3)
#define BC_LINE_DCD (1 << 4)
#define BC_LINE_RI  (1 << 5)

static int map_standard_baud(uint32_t baud, speed_t *out) {
    switch (baud) {
        case 0:       *out = B0;       return 1;
        case 300:     *out = B300;     return 1;
        case 1200:    *out = B1200;    return 1;
        case 2400:    *out = B2400;    return 1;
        case 4800:    *out = B4800;    return 1;
        case 9600:    *out = B9600;    return 1;
        case 19200:   *out = B19200;   return 1;
        case 38400:   *out = B38400;   return 1;
        case 57600:   *out = B57600;   return 1;
        case 115200:  *out = B115200;  return 1;
        case 230400:  *out = B230400;  return 1;
#ifdef B460800
        case 460800:  *out = B460800;  return 1;
#endif
#ifdef B500000
        case 500000:  *out = B500000;  return 1;
#endif
#ifdef B576000
        case 576000:  *out = B576000;  return 1;
#endif
#ifdef B921600
        case 921600:  *out = B921600;  return 1;
#endif
#ifdef B1000000
        case 1000000: *out = B1000000; return 1;
#endif
#ifdef B1152000
        case 1152000: *out = B1152000; return 1;
#endif
#ifdef B1500000
        case 1500000: *out = B1500000; return 1;
#endif
#ifdef B2000000
        case 2000000: *out = B2000000; return 1;
#endif
#ifdef B3000000
        case 3000000: *out = B3000000; return 1;
#endif
#ifdef B4000000
        case 4000000: *out = B4000000; return 1;
#endif
        default: return 0;
    }
}

/* parity: 0=None, 1=Odd, 2=Even
 * flow_ctrl: 0=None, 1=Software (XON/XOFF), 2=Hardware (RTS/CTS)
 * Returns fd >= 0 on success, or -errno (< 0) on failure. */
int32_t bloodline_serial_open(
    const char *path,
    uint32_t baud,
    uint8_t data_bits,
    uint8_t parity,
    uint8_t stop_bits,
    uint8_t flow_ctrl
) {
    if (path == NULL || path[0] == '\0') {
        return -EINVAL;
    }

    int flags = O_RDWR | O_NOCTTY | O_NONBLOCK;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(path, flags);
    if (fd < 0) {
        return -errno;
    }

    struct termios tio;
    memset(&tio, 0, sizeof(tio));
    if (tcgetattr(fd, &tio) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }

    cfmakeraw(&tio);
    tio.c_cflag |= (CLOCAL | CREAD);

    /* Data bits */
    tio.c_cflag &= ~(tcflag_t)CSIZE;
    switch (data_bits) {
        case 5: tio.c_cflag |= CS5; break;
        case 6: tio.c_cflag |= CS6; break;
        case 7: tio.c_cflag |= CS7; break;
        case 8: tio.c_cflag |= CS8; break;
        default:
            close(fd);
            return -EINVAL;
    }

    /* Parity */
    tio.c_cflag &= ~(tcflag_t)(PARENB | PARODD);
    tio.c_iflag &= ~(tcflag_t)(INPCK | ISTRIP);
    if (parity == 1) {
        tio.c_cflag |= (PARENB | PARODD);
        tio.c_iflag |= INPCK;
    } else if (parity == 2) {
        tio.c_cflag |= PARENB;
        tio.c_iflag |= INPCK;
    } else if (parity != 0) {
        close(fd);
        return -EINVAL;
    }

    /* Stop bits */
    if (stop_bits == 1) {
        tio.c_cflag &= ~(tcflag_t)CSTOPB;
    } else if (stop_bits == 2) {
        tio.c_cflag |= CSTOPB;
    } else {
        close(fd);
        return -EINVAL;
    }

    /* Flow control */
    tio.c_iflag &= ~(tcflag_t)(IXON | IXOFF | IXANY);
#ifdef CRTSCTS
    tio.c_cflag &= ~(tcflag_t)CRTSCTS;
#endif
    if (flow_ctrl == 1) {
        tio.c_iflag |= (IXON | IXOFF);
    } else if (flow_ctrl == 2) {
#ifdef CRTSCTS
        tio.c_cflag |= CRTSCTS;
#endif
    } else if (flow_ctrl != 0) {
        close(fd);
        return -EINVAL;
    }

    tio.c_cc[VMIN] = 0;
    tio.c_cc[VTIME] = 0;

    speed_t speed = B115200;
    int std_ok = map_standard_baud(baud, &speed);
    if (std_ok) {
        if (cfsetispeed(&tio, speed) != 0 || cfsetospeed(&tio, speed) != 0) {
            int e = errno;
            close(fd);
            return -e;
        }
    }

    if (tcsetattr(fd, TCSANOW, &tio) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }

    if (!std_ok && baud > 0) {
#if defined(__linux__) && defined(TCGETS2) && defined(TCSETS2)
        struct termios2 tio2;
        memset(&tio2, 0, sizeof(tio2));
        if (ioctl(fd, TCGETS2, &tio2) != 0) {
            int e = errno;
            close(fd);
            return -e;
        }
        tio2.c_cflag &= ~(uint32_t)CBAUD;
        tio2.c_cflag |= (uint32_t)BOTHER;
        tio2.c_ispeed = baud;
        tio2.c_ospeed = baud;
        if (ioctl(fd, TCSETS2, &tio2) != 0) {
            int e = errno;
            close(fd);
            return -e;
        }
#elif defined(__APPLE__) && defined(IOSSIOSPEED)
        speed_t custom = (speed_t)baud;
        if (ioctl(fd, IOSSIOSPEED, &custom) != 0) {
            int e = errno;
            close(fd);
            return -e;
        }
#else
        close(fd);
        return -EINVAL;
#endif
    }

    (void)tcflush(fd, TCIOFLUSH);
    return (int32_t)fd;
}

int32_t bloodline_serial_close(int32_t fd) {
    if (fd < 0) return 0;
    if (close(fd) != 0) {
        return -errno;
    }
    return 0;
}

int64_t bloodline_serial_read(int32_t fd, uint8_t *buf, uint64_t len, uint32_t timeout_ms) {
    if (fd < 0) return -EBADF;
    if (len == 0 || buf == NULL) return 0;

    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = POLLIN;
    pfd.revents = 0;

    int pr = poll(&pfd, 1, (int)timeout_ms);
    if (pr < 0) {
        if (errno == EINTR) return 0;
        return -errno;
    }
    if (pr == 0) {
        return 0;
    }
    if ((pfd.revents & POLLIN) != 0) {
        ssize_t n = read(fd, buf, (size_t)len);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                return 0;
            }
            return -errno;
        }
        if (n == 0) {
            /* EOF on serial/PTY typically indicates hangup/unplug */
            return -ENXIO;
        }
        return (int64_t)n;
    }
    if ((pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) != 0) {
        return -ENXIO;
    }
    return 0;
}

int64_t bloodline_serial_write(int32_t fd, const uint8_t *buf, uint64_t len) {
    if (fd < 0) return -EBADF;
    if (len == 0 || buf == NULL) return 0;

    uint64_t written = 0;
    int retries = 0;
    while (written < len) {
        ssize_t n = write(fd, buf + written, (size_t)(len - written));
        if (n > 0) {
            written += (uint64_t)n;
            retries = 0;
            continue;
        }
        if (n < 0 && (errno == EINTR)) {
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (retries++ > 50) {
                return written > 0 ? (int64_t)written : -EAGAIN;
            }
            struct pollfd pfd;
            pfd.fd = fd;
            pfd.events = POLLOUT;
            pfd.revents = 0;
            int pr = poll(&pfd, 1, 20);
            if (pr < 0 && errno != EINTR) {
                return -errno;
            }
            continue;
        }
        return n < 0 ? -errno : -EIO;
    }
    return (int64_t)written;
}

int32_t bloodline_serial_flush(int32_t fd) {
    if (fd < 0) return -EBADF;
    if (tcflush(fd, TCIOFLUSH) != 0) {
        return -errno;
    }
    return 0;
}

/* line_kind: 0 = DTR, 1 = RTS */
int32_t bloodline_serial_set_line(int32_t fd, uint8_t line_kind, uint8_t high) {
    if (fd < 0) return -EBADF;
    int bit = 0;
    if (line_kind == 0) {
        bit = TIOCM_DTR;
    } else if (line_kind == 1) {
        bit = TIOCM_RTS;
    } else {
        return -EINVAL;
    }
    unsigned long req = high ? (unsigned long)TIOCMBIS : (unsigned long)TIOCMBIC;
    if (ioctl(fd, req, &bit) != 0) {
        return -errno;
    }
    return 0;
}

int32_t bloodline_serial_get_lines(int32_t fd) {
    if (fd < 0) return -EBADF;
    int status = 0;
    if (ioctl(fd, TIOCMGET, &status) != 0) {
        return -errno;
    }
    int32_t mask = 0;
    if (status & TIOCM_DTR) mask |= BC_LINE_DTR;
    if (status & TIOCM_RTS) mask |= BC_LINE_RTS;
    if (status & TIOCM_CTS) mask |= BC_LINE_CTS;
    if (status & TIOCM_DSR) mask |= BC_LINE_DSR;
#ifdef TIOCM_CAR
    if (status & TIOCM_CAR) mask |= BC_LINE_DCD;
#elif defined(TIOCM_CD)
    if (status & TIOCM_CD)  mask |= BC_LINE_DCD;
#endif
#ifdef TIOCM_RNG
    if (status & TIOCM_RNG) mask |= BC_LINE_RI;
#elif defined(TIOCM_RI)
    if (status & TIOCM_RI)  mask |= BC_LINE_RI;
#endif
    return mask;
}

int32_t bloodline_serial_send_break(int32_t fd, uint32_t duration_ms) {
    (void)duration_ms;
    if (fd < 0) return -EBADF;
    if (tcsendbreak(fd, 0) != 0) {
        return -errno;
    }
    return 0;
}

/* Test helper: opens a POSIX PTY pair so integration tests can verify the real
 * termios serial driver end-to-end without physical hardware.
 * Returns slave path length (>0) on success, or -errno (<0) on failure. */
int32_t bloodline_serial_open_pty_pair(
    int32_t *out_master_fd,
    uint8_t *slave_path_buf,
    uint64_t slave_path_cap
) {
    if (out_master_fd == NULL || slave_path_buf == NULL || slave_path_cap < 16) {
        return -EINVAL;
    }
    int mfd = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (mfd < 0) return -errno;
    if (grantpt(mfd) != 0 || unlockpt(mfd) != 0) {
        int e = errno;
        close(mfd);
        return -e;
    }
    char path[256];
    memset(path, 0, sizeof(path));
#ifdef __linux__
    if (ptsname_r(mfd, path, sizeof(path)) != 0) {
        int e = errno;
        close(mfd);
        return -e;
    }
#else
    const char *p = ptsname(mfd);
    if (p == NULL) {
        int e = errno;
        close(mfd);
        return -e;
    }
    strncpy(path, p, sizeof(path) - 1);
#endif
    size_t plen = strlen(path);
    if (plen + 1 > (size_t)slave_path_cap) {
        close(mfd);
        return -ENAMETOOLONG;
    }
    memcpy(slave_path_buf, path, plen + 1);
    *out_master_fd = (int32_t)mfd;
    return (int32_t)plen;
}

/* Opens a non-blocking TCP raw serial bridge socket (ser2net, ESP-Link, QEMU UART).
 * Returns fd >= 0 on success, or -errno (< 0) on failure. */
int32_t bloodline_serial_tcp_open(const char *host, uint16_t port, uint32_t timeout_ms) {
    if (host == NULL || host[0] == '\0' || port == 0) {
        return -EINVAL;
    }
    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%u", (unsigned)port);

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *res = NULL;
    int gai = getaddrinfo(host, port_str, &hints, &res);
    if (gai != 0 || res == NULL) {
        return -ENOENT;
    }

    int last_err = ECONNREFUSED;
    int connected_fd = -1;
    for (struct addrinfo *ai = res; ai != NULL; ai = ai->ai_next) {
        int fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            last_err = errno;
            continue;
        }
        int fl = fcntl(fd, F_GETFL, 0);
        if (fl >= 0) {
            (void)fcntl(fd, F_SETFL, fl | O_NONBLOCK);
        }
        int one = 1;
        (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

        int rc = connect(fd, ai->ai_addr, ai->ai_addrlen);
        if (rc == 0) {
            connected_fd = fd;
            break;
        }
        if (errno == EINPROGRESS) {
            struct pollfd pfd;
            pfd.fd = fd;
            pfd.events = POLLOUT;
            pfd.revents = 0;
            int pr = poll(&pfd, 1, (int)(timeout_ms > 0 ? timeout_ms : 2000));
            if (pr > 0) {
                int so_err = 0;
                socklen_t slen = sizeof(so_err);
                if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &slen) == 0 && so_err == 0) {
                    connected_fd = fd;
                    break;
                }
                last_err = so_err != 0 ? so_err : ECONNREFUSED;
            } else if (pr == 0) {
                last_err = ETIMEDOUT;
            } else {
                last_err = errno;
            }
        } else {
            last_err = errno;
        }
        close(fd);
    }

    freeaddrinfo(res);
    if (connected_fd < 0) {
        return -last_err;
    }
    return (int32_t)connected_fd;
}

/* Test helper: binds an ephemeral IPv4 loopback TCP listener for TCP serial bridge tests. */
int32_t bloodline_serial_tcp_listen_loopback(uint16_t *out_port) {
    if (out_port == NULL) return -EINVAL;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -errno;
    int one = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) (void)fcntl(fd, F_SETFL, fl | O_NONBLOCK);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }
    if (listen(fd, 4) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }
    socklen_t alen = sizeof(addr);
    if (getsockname(fd, (struct sockaddr *)&addr, &alen) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }
    *out_port = ntohs(addr.sin_port);
    return (int32_t)fd;
}

int32_t bloodline_serial_tcp_accept(int32_t listen_fd, uint32_t timeout_ms) {
    if (listen_fd < 0) return -EBADF;
    struct pollfd pfd;
    pfd.fd = listen_fd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    int pr = poll(&pfd, 1, (int)timeout_ms);
    if (pr <= 0) return pr == 0 ? -EAGAIN : -errno;
    int cfd = accept(listen_fd, NULL, NULL);
    if (cfd < 0) return -errno;
    int fl = fcntl(cfd, F_GETFL, 0);
    if (fl >= 0) (void)fcntl(cfd, F_SETFL, fl | O_NONBLOCK);
    return (int32_t)cfd;
}

/* Resolves the canonical filesystem path of the currently executing binary.
 * Returns path byte length (>0) on success, or -errno (<0) on failure. */
int32_t bloodline_serial_self_exe_path(uint8_t *out_buf, uint64_t cap) {
    if (out_buf == NULL || cap < 16) return -EINVAL;
    char raw[4096];
    memset(raw, 0, sizeof(raw));
#ifdef __linux__
    ssize_t n = readlink("/proc/self/exe", raw, sizeof(raw) - 1);
    if (n < 0) return -errno;
    raw[n] = '\0';
#elif defined(__APPLE__)
    uint32_t sz = (uint32_t)sizeof(raw);
    if (_NSGetExecutablePath(raw, &sz) != 0) return -ENAMETOOLONG;
#else
    return -ENOSYS;
#endif
    char resolved[4096];
    const char *final_path = realpath(raw, resolved);
    if (final_path == NULL) {
        final_path = raw;
    }
    size_t plen = strlen(final_path);
    if (plen + 1 > (size_t)cap) return -ENAMETOOLONG;
    memcpy(out_buf, final_path, plen + 1);
    return (int32_t)plen;
}

/* Writes the compile-time OS/arch release target string (e.g. "linux-x86_64", "macos-arm64"). */
int32_t bloodline_serial_platform_id(uint8_t *out_buf, uint64_t cap) {
    if (out_buf == NULL || cap < 16) return -EINVAL;
#if defined(__linux__) && (defined(__x86_64__) || defined(_M_X64))
    const char *id = "linux-x86_64";
#elif defined(__linux__) && (defined(__aarch64__) || defined(__arm64__))
    const char *id = "linux-aarch64";
#elif defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
    const char *id = "macos-arm64";
#elif defined(__APPLE__) && (defined(__x86_64__) || defined(_M_X64))
    const char *id = "macos-x86_64";
#else
    const char *id = "unknown";
#endif
    size_t len = strlen(id);
    if (len + 1 > (size_t)cap) return -ENAMETOOLONG;
    memcpy(out_buf, id, len + 1);
    return (int32_t)len;
}

/* Atomically writes `data[0..len]` to a sibling temp file, sets mode 0755, fsyncs,
 * and renames over `target_path`. Returns 0 on success or -errno (<0) on failure. */
int32_t bloodline_serial_atomic_install(
    const char *target_path,
    const uint8_t *data,
    uint64_t len
) {
    if (target_path == NULL || target_path[0] == '\0' || data == NULL || len == 0) {
        return -EINVAL;
    }
    char tmp_path[4200];
    int wn = snprintf(tmp_path, sizeof(tmp_path), "%s.upgrade.%ld.tmp", target_path, (long)getpid());
    if (wn < 0 || (size_t)wn >= sizeof(tmp_path)) {
        return -ENAMETOOLONG;
    }

    int flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(tmp_path, flags, 0755);
    if (fd < 0) {
        return -errno;
    }

    uint64_t written = 0;
    while (written < len) {
        ssize_t n = write(fd, data + written, (size_t)(len - written));
        if (n > 0) {
            written += (uint64_t)n;
            continue;
        }
        if (n < 0 && errno == EINTR) continue;
        int e = n < 0 ? errno : EIO;
        close(fd);
        unlink(tmp_path);
        return -e;
    }

    if (fchmod(fd, 0755) != 0) {
        int e = errno;
        close(fd);
        unlink(tmp_path);
        return -e;
    }
    (void)fsync(fd);
    if (close(fd) != 0) {
        int e = errno;
        unlink(tmp_path);
        return -e;
    }
    if (rename(tmp_path, target_path) != 0) {
        int e = errno;
        unlink(tmp_path);
        return -e;
    }
    return 0;
}
