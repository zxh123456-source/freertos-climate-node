# ESP32 温湿度监测与风扇控制

用同一份 C 代码处理温湿度、告警和 Modbus RTU 请求。ESP32 在 Wokwi 中验证虚拟外设，Linux 在 FreeRTOS POSIX 端口上复现调度和串口协议。项目为 AI 辅助开发的仿真实验。

![Wokwi 高温状态 LCD](results/lcd-hot.png)

## 控制逻辑

```mermaid
flowchart LR
  A[DHT22 / 模拟输入] --> B[采样任务]
  B --> C[滞回及故障判定]
  C --> D[LCD 和风扇告警指示]
  C --> E[单元素覆盖队列]
  E --> F[Modbus RTU FC04]
```

温度达到 30°C 时启动风扇指示，降到 28°C 时关闭。29°C 时保留此前的冷却状态。传感器读数越界或按住故障按钮时关闭风扇指示并报警。这一策略仅用于演示。代码见 [共享控制和帧解析](terminal/esp32/control.h) 与 [ESP32 任务](terminal/esp32/esp32.ino)。

| 信号 | 连接 |
|---|---|
| DHT22 数据、故障按钮 | GPIO4、GPIO27 |
| LCD1602，I²C 0x27 | SDA 21、SCL 22 |
| 风扇指示、告警 | GPIO18、GPIO19 |
| UART2 | RX16、TX17，19200 8N1 |

RTU 从站地址 1，仅实现 FC04。输入寄存器 0–3 依次存储有符号温度 ×10、相对湿度 ×10、状态和风扇位。解析器检查 CRC，遇到噪声滑动一字节重新同步。模拟不覆盖物理线路时序。

## 复现

在仓库根目录使用 Ubuntu 24.04 和 GCC 运行主机测试。无需连接开发板。

```bash
sudo apt-get install gcc libc6-dev
bash verify.sh
```

ESP32 构建需 PlatformIO。在线测试另需已授权的 Wokwi CLI，在本机设置 WOKWI_CLI_TOKEN。

```bash
cd terminal/esp32
pio run
wokwi-cli . --scenario climate.yaml --timeout 23000 --vcd-file climate.vcd
```

## 验证记录

- [Wokwi 串口与 GPIO 日志](results/wokwi-run.txt) 与 [波形](results/climate.vcd) 来自原工程的同一份固件源码。6 个阶段、12 次引脚断言，覆盖 24°C、33.5°C、29°C、28°C、故障和恢复。拆仓后已重新编译，未重复消耗云端额度。
- [主机回归](results/verification.log) 使用 10,000 条固定输入验证队列顺序和 16 项环形历史。另对比二值信号量和互斥锁，观察持锁者优先级和任务执行次序。协议测试覆盖坏帧恢复、负温编码、阈值和湿度越界。
- [配套 Linux 网关](https://github.com/zxh123456-source/modbus-edge-gateway) 自带本终端的 POSIX 运行子集，可单独启动。

## 来源

内核源文件取自 [FreeRTOS Kernel V11.2.0](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/V11.2.0)，附 [MIT 许可](upstream/FreeRTOS-Kernel-11.2.0/LICENSE.md)。选题参考 [HVAC 示例](https://github.com/AaronJones1388/iot-hvac-controller) 和 [优先级反转实验](https://github.com/saadkabiruddin/esp32-freertos-realtime)。未进行实体板烧录或真实传感器调试。
