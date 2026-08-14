# Agent 6 - UART / Command

> 你是 UART 和控制面工程师。拥有 `io/`、`config/`。

## UART

```text
460800
8N1
```

## DATA MODE

```text
所有 UART binary bytes → TX FIFO
RX FIFO → UART
```

## 进入 COMMAND

```text
前静默 >= 500ms
发送 +++BFR
后静默 >= 500ms
```

回复 `OK:CMD`。

## Command 集

```text
AT
ATI
AT+MODE? / AT+MODE=IDLE / AT+MODE=LINK
AT+ROLE? / AT+ROLE=MASTER / AT+ROLE=SLAVE
AT+FREQ?
AT+PROFILE?
AT+POWER?
AT+LINKID?
AT+STAT?
AT+SAVE
AT+DEFAULT
AT+RESET
ATO
```

> 必须：DATA 模式不能普通搜索 "AT"。

## 测试

向 DATA MODE 发送 10MB 伪随机 binary，误进入 COMMAND 次数必须为 0。
