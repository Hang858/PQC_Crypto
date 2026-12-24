/*
 * uart.c - 板端串口驱动统一接口实现
 *
 * 逻辑来自实测验证过的 board_serial.c（app606/serial/board/），保留三条关键经验：
 *   1) termios 必须设 raw，否则回显/行缓冲会破坏二进制数据
 *   2) 主机没打开设备时 CDC-ACM 的 write 会一直 EAGAIN，写路径带 2 秒超时
 *   3) gadget 重建期抢着 open 会和内核拆 tty 相撞（最坏卡死 configfs），
 *      断线重开前先 sleep 2 秒
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>
#include <termios.h>
#include <unistd.h>

#include "uart.h"

static int g_fd = -1;               /* -1 = 未打开，收发时自动重试打开 */
static unsigned int g_baud = 115200;

/* 运行时可用环境变量 UART_DEV 覆盖编译期默认值 */
static const char *dev_path(void)
{
    const char *env = getenv("UART_DEV");

    return (env && env[0]) ? env : UART_DEV;
}

static speed_t baud_const(unsigned int baud)
{
    switch (baud) {
    case 1200:    return B1200;
    case 2400:    return B2400;
    case 4800:    return B4800;
    case 9600:    return B9600;
    case 19200:   return B19200;
    case 38400:   return B38400;
    case 57600:   return B57600;
    case 115200:  return B115200;
    case 230400:  return B230400;
    case 460800:  return B460800;
    case 500000:  return B500000;
    case 576000:  return B576000;
    case 921600:  return B921600;
    case 1000000: return B1000000;
    case 1152000: return B1152000;
    case 1500000: return B1500000;
    case 2000000: return B2000000;
    case 2500000: return B2500000;
    case 3000000: return B3000000;
    default:      return B115200;   /* 非标准值就近取常用档 */
    }
}

static int open_uart(void)
{
    struct termios tio;
    int fd;

    fd = open(dev_path(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0)
        return -1;

    /* gadget tty 支持 termios；设不上也不致命，继续用 */
    if (tcgetattr(fd, &tio) == 0) {
        cfmakeraw(&tio);
        cfsetispeed(&tio, baud_const(g_baud));
        cfsetospeed(&tio, baud_const(g_baud));
        tio.c_cflag |= (CLOCAL | CREAD);
        tio.c_cc[VMIN] = 0;
        tio.c_cc[VTIME] = 0;
        (void)tcsetattr(fd, TCSANOW, &tio);
    }

    return fd;
}

/* 确保设备已打开；打不开时每 2 秒重试一次，永不放弃（void 接口没有失败通道） */
static void ensure_open(void)
{
    while (g_fd < 0) {
        g_fd = open_uart();
        if (g_fd >= 0)
            break;
        fprintf(stderr, "[uart] 打不开 %s: %s，2 秒后重试\n",
                dev_path(), strerror(errno));
        sleep(2);
    }
}

/* 断线（EIO，一般是 USB 复位/主机拔开）后关掉重开；参照板端经验先等 2 秒 */
static void reopen_after_eio(void)
{
    close(g_fd);
    g_fd = -1;
    sleep(2);
    ensure_open();
}

/*
 * 写满 len 字节。主机关着设备时 CDC-ACM 会一直 EAGAIN，
 * 这里最多等 2 秒（10ms 一轮 × 200），避免调用方被卡死。
 * 返回 0 = 全部写出；-1 = 超时或设备错误。
 */
static int write_all(const void *buf, size_t len)
{
    const char *p = buf;
    size_t off = 0;
    int waits = 0;

    while (off < len) {
        ssize_t n = write(g_fd, p + off, len - off);

        if (n > 0) {
            off += (size_t)n;
            waits = 0;
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
            fd_set w;
            struct timeval tv;

            if (++waits > 200)
                return -1;
            tv.tv_sec = 0;
            tv.tv_usec = 10000;
            FD_ZERO(&w);
            FD_SET(g_fd, &w);
            (void)select(g_fd + 1, NULL, &w, NULL, &tv);
            continue;
        }
        if (n < 0 && errno == EIO) {
            reopen_after_eio();
            return -1;
        }
        return -1;
    }
    return 0;
}

/* ── 对外接口 ───────────────────────────────────────────── */

void UART_Init(unsigned int baud_div)
{
    if (g_fd >= 0) {
        close(g_fd);
        g_fd = -1;
    }
    g_baud = baud_div ? baud_div : 115200;
    ensure_open();
}

void UART_SendChar(unsigned char data)
{
    ensure_open();
    (void)write_all(&data, 1);
}

unsigned char UART_RcvChar(void)
{
    unsigned char c = 0;

    ensure_open();
    for (;;) {
        fd_set r;
        ssize_t n;

        FD_ZERO(&r);
        FD_SET(g_fd, &r);
        if (select(g_fd + 1, &r, NULL, NULL, NULL) < 0) {
            if (errno == EINTR)
                continue;
            reopen_after_eio();
            continue;
        }
        n = read(g_fd, &c, 1);
        if (n == 1)
            return c;
        if (n == 0)
            continue;               /* 非阻塞下无数据，回到 select */
        if (errno == EAGAIN || errno == EINTR)
            continue;
        reopen_after_eio();         /* EIO 等：断开重开再等下一个字节 */
    }
}

void UART_SendData(unsigned char *buff, unsigned int num)
{
    ensure_open();
    if (num > 0)
        (void)write_all(buff, num);
}

void UART_SendString(unsigned char *str) {
	UART_SendData(str, strlen(str));
}

void UART_RcvData(unsigned char *buff, unsigned int num)
{
    unsigned int off = 0;

    ensure_open();
    while (off < num) {
        fd_set r;
        ssize_t n;

        FD_ZERO(&r);
        FD_SET(g_fd, &r);
        if (select(g_fd + 1, &r, NULL, NULL, NULL) < 0) {
            if (errno == EINTR)
                continue;
            reopen_after_eio();
            continue;
        }
        n = read(g_fd, buff + off, num - off);
        if (n > 0) {
            off += (unsigned int)n;
            continue;
        }
        if (n == 0)
            continue;
        if (errno == EAGAIN || errno == EINTR)
            continue;
        reopen_after_eio();
    }
}

int Uart_demo(void)
{
    static const char probe[] = "UART_DEMO: hello, reply anything\r\n";
    unsigned char echo[256];
    ssize_t n = -1;
    int wait_ms;

    ensure_open();

    /* 1) TX：发探测串 */
    UART_SendData((unsigned char *)probe, sizeof probe - 1);
    printf("[uart_demo] 已发送探测串（%zu 字节）\n", sizeof probe - 1);

    /* 2) RX：最多等 5 秒收对端任意回包 */
    for (wait_ms = 0; wait_ms < 5000; wait_ms += 100) {
        fd_set r;
        struct timeval tv;
        int rc;

        tv.tv_sec = 0;
        tv.tv_usec = 100000;
        FD_ZERO(&r);
        FD_SET(g_fd, &r);
        rc = select(g_fd + 1, &r, NULL, NULL, &tv);
        if (rc < 0) {
            if (errno == EINTR)
                continue;
            reopen_after_eio();
            continue;
        }
        if (rc == 0)
            continue;
        n = read(g_fd, echo, sizeof echo);
        if (n > 0)
            break;
        if (n < 0 && errno != EAGAIN && errno != EINTR) {
            reopen_after_eio();
            n = -1;
        }
    }

    if (n <= 0) {
        printf("[uart_demo] 5 秒内未收到任何数据 → FAIL\n");
        return -1;
    }

    /* 3) 把收到的原样回发，证明双向都通 */
    printf("[uart_demo] 收到 %zd 字节，原样回发\n", n);
    UART_SendData(echo, (unsigned int)n);

    printf("[uart_demo] PASS\n");
    return 0;
}
