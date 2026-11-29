# cpp-raft-kv

用 C++17 从零实现一个基于 Raft 的分布式 KV 存储。
。

目前处于**单机阶段**，已完成 WAL 记录的编解码层。

## 设计要点

**WAL 帧格式**（大端）

```
+--------+----------+----------------------------------+----------+
| Magic  | Length   | Body                             | CRC32C   |
| 2B     | 4B       | Length bytes                     | 4B       |
+--------+----------+----------------------------------+----------+

Body = Type(1) | Term(8) | Index(8) | KeyLen(4) | Key | ValLen(4) | Value
```

决策：

- **CRC 放在帧尾**：追加路径无需回填校验和，header 与 body 可以一次写出。
- **CRC 覆盖 `Magic + Length + Body`**：Length 被篡改也能发现，而不只是校验 payload。
- **解析使用带边界检查的游标（`ByteReader`）**：任何从数据中读出的长度，先证明它落在缓冲区之内才允许使用；读取失败返回 `false`，输出参数保持原样。
- **CRC32C（Castagnoli）**：有 SSE4.2 硬件指令支持，库会在运行时自动选择实现。

## 构建

依赖：CMake ≥ 3.20、支持 C++17 的编译器。第三方库 `crc32c` 由 CMake `FetchContent` 自动拉取（首次构建需要网络）。

```bash
cmake -S . -B build
cmake --build build -j
./build/raftkv
```

输出：

```
encoded 43 bytes
decoded term=7 index=42 key=name value=raft consumed=43
```

## 目录

```
include/
  Codec.hpp        记录结构、帧格式常量
  ByteReader.hpp   带边界检查的只读游标
  WALManager.hpp   WAL 管理（待实现）
src/
  Codec.cpp        编解码实现
  main.cpp         临时验证入口
```

## Roadmap

- [x] WAL 记录编解码（CRC32C、边界检查）
- [ ] WAL 管理：追加、fsync、崩溃恢复、尾部截断
- [ ] 内存状态机 + 单机 KV
- [ ] Raft 核心：选举、日志复制、持久化状态
- [ ] 网络层（RPC）
- [ ] 快照与日志压缩
- [ ] 线性一致性测试

## 参考

- _In Search of an Understandable Consensus Algorithm_（Raft, USENIX ATC 2014）
- Google [crc32c](https://github.com/google/crc32c)
