# BAYCKRC_FLRC_RADIO / ExpressLRS 3.5.3 集成说明（修正版）

## 1. 放置头文件

把：

```text
bayckrc_boot_cmd_elrs353.h
```

放到：

```text
src/src/custom_radio/board/bayckrc_boot_cmd_elrs353.h
```

这样 `main.cpp` 可以直接：

```cpp
#include "board/bayckrc_boot_cmd_elrs353.h"
```

## 2. 不要让 Boot parser 和业务 parser 同时吃同一个字节

定义：

```cpp
static BayckrcBoot353::Router boot353Router;
```

在你现有 UART 接收循环中改成：

```cpp
while (Serial.available())
{
    const uint8_t c = static_cast<uint8_t>(Serial.read());

    const bool enterBoot = boot353Router.feed(
        c,
        [](uint8_t businessByte)
        {
            // 替换成你工程里真正的业务协议入口。
            flrcProtocolFeed(businessByte);
        });

    if (enterBoot)
    {
        BayckrcBoot353::enter(Serial);
    }
}
```

这个 Router 会暂存可能属于：

```text
BAYCKRC:BOOT353\n
```

的字节。

如果最终不匹配，暂存字节按原顺序重新喂给业务协议；如果完整匹配，整条 Boot magic 不会进入业务 parser。

## 3. 自动模式的正确顺序

新版 PC 工具不会先用 esptool SYNC 探测正在运行的应用。

正确顺序：

```text
发送 ASCII BOOT353
→ 收到 ACK
→ ESP.rebootIntoUartDownloadMode()
→ esptool 实际 probe ROM
→ probe 成功
→ write_flash
```

只有没有 ACK 时，才额外 probe 一次，以兼容“板子本来就在 ROM”这种情况。

## 4. ACK 不等于进入 ROM 成功

新版 `enter` 在 ACK 之后还会实际执行 ROM probe。

如果看到：

```text
已收到 ACK，但 esptool 无法同步 ROM Bootloader
```

优先检查：

```text
Serial.swap()
TTL 实际接的 GPIO
TX/RX 是否交叉
GND 是否共地
```

尤其是应用如果用了 `Serial.swap()`，应用 UART 能通信，不代表 ROM downloader 会继续走那组应用映射后的引脚。

## 5. 安装

```bash
python -m pip install -r requirements_bayckrc_elrs353_fixed.txt
```

## 6. 测试进入 Bootloader

```bash
python bayckrc_flrc_flash_elrs353_fixed.py enter \
  -p COM7 \
  --app-baud 115200
```

## 7. 自动烧录

```bash
python bayckrc_flrc_flash_elrs353_fixed.py flash \
  -p COM7 \
  -f firmware.bin \
  --app-baud 115200
```

ESP8285 的 `firmware.bin` 默认地址：

```text
0x0
```

默认烧录速率：

```text
460800
```

## 8. 第一次手动烧录

旧固件还没有 Boot353 hook 时：

```text
GPIO0 -> GND
复位/重新上电
```

然后：

```bash
python bayckrc_flrc_flash_elrs353_fixed.py flash \
  -p COM7 \
  -f firmware.bin \
  --manual-boot
```

`--manual-boot` 会先实际确认 ROM 可同步，失败就不会继续 write_flash。

## 9. 编译 + 烧录

```bash
python bayckrc_flrc_flash_elrs353_fixed.py build-flash \
  -p COM7 \
  -d /c/github/ExpressLRS/src \
  -e BAYCKRC_FLRC_RADIO \
  --app-baud 115200
```

默认从这里取固件：

```text
.pio/build/BAYCKRC_FLRC_RADIO/firmware.bin
```

## 10. 建议先检查工程实际环境

```bash
pio run -e BAYCKRC_FLRC_RADIO -t envdump
```

确认最终仍是 ESP8285 / ESP8266 环境，并检查是否存在：

```bash
grep -R "Serial.swap\|Serial.begin" src/src/custom_radio
```
