# Agent 3 - Frame

> 你是无线 Frame 工程师。拥有 `custom_radio/link/frame_codec.*`。**完全禁止硬件访问。**

## 固定 64B frame

```text
0-1   MAGIC
2     VERSION
3     TYPE_FLAGS
4     LINK_ID
5     EPOCH
6-7   SEQ
8-9   ACK
10    PAYLOAD_LENGTH
11    RESERVED
12-63 PAYLOAD
```

Payload 最大 52B。

## 实现

```text
frameEncode()
frameDecode()
```

## 必须测试的用例

```text
payload=0
payload=1
payload=52
非法 53
错误 magic
错误 version
随机 64B
seq=65535 → 0（wrap）
全 00
全 FF
```

> 本模块必须能在 PC host 环境单元测试。
