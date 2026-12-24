/*
 * uart.h - 板端串口驱动统一接口（606 / SCM905 平台）
 *
 * 实现承载在板端 USB CDC-ACM 设备（默认 /dev/ttyGS0）上，主机侧对应 /dev/ttyACM0。
 * 全部接口为阻塞语义，内部自带写超时保护与断线重开，调用方不用管设备拔插。
 *
 * 注意：板上的 board-serial 服务独占 ttyGS0，跑本驱动前先停掉它：
 *   systemctl stop board-serial
 */
#ifndef UART_H
#define UART_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 默认设备路径。编译期可用 -DUART_DEV='"/dev/ttyGS1"' 覆盖；
 * 运行时可用环境变量 UART_DEV 覆盖（自测脚本用 pty 走这条路）。
 */
#ifndef UART_DEV
#define UART_DEV "/dev/ttyGS0"
#endif

/*
 * 初始化并打开串口。
 * baud_div：按波特率数值解释（如 115200、9600），非标准值就近取档。
 * USB CDC-ACM 的实际速率由 USB 总线决定，该参数只写入 termios，不影响真实吞吐。
 */
void UART_Init(unsigned int baud_div);

/* 阻塞发送 1 字节。主机关着设备时最多等 2 秒，超时丢包不卡死。 */
void UART_SendChar(unsigned char data);

/* 阻塞接收 1 字节。设备断开（EIO）会自动重开并继续等。 */
unsigned char UART_RcvChar(void);

/* 阻塞发送 num 字节，写满或 2 秒超时为止。 */
void UART_SendData(unsigned char *buff, unsigned int num);

/* 阻塞收满 num 字节。 */
void UART_RcvData(unsigned char *buff, unsigned int num);

/*
 * 基本收发自测：
 *   1) 发出探测串 "UART_DEMO: ...\r\n"
 *   2) 最多等 5 秒收对端任意回包（串口终端里随便敲个字符即可）
 *   3) 把收到的内容原样回发
 * 返回 0 = 收发都通；-1 = 超时没收到任何数据。
 */
int Uart_demo(void);

#ifdef __cplusplus
}
#endif

#endif /* UART_H */
