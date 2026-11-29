#pragma once

/*
 * WALRecord / Codec — durable append-only log framing
 * (single-node Raft KV, phase 1)
 *
 * Wire format (big-endian, CRC32C/Castagnoli):
 *
 *   +--------+----------+------------------------------------------+----------+
 *   | Magic  | Length   | Body                                     | CRC32C   |
 *   | 2B     | 4B       | Length bytes                             | 4B       |
 *   +--------+----------+------------------------------------------+----------+
 *
 *   Body = Type(1) | Term(8) | Index(8) | KeyLen(4) | Key | ValLen(4) | Value
 *
 * Invariants:
 *   - Magic = 0xBEAF, use d as the framing sentinel for WAL scanning.
 *   - Length := size(Body), i.e. from Type through Value. It excludes
 *     Magic, Length and CRC itself.
 *   - CRC32C covers Magic || Length || Body. The trailer CRC keeps the
 *     append path seek-free: header and payload can be streamed via
 *     writev/bufio without back-filling a leading checksum.
 *   - All integers are big-endian so the on-disk format is
 *     platform-independent.
 *   - Type is an entry-type slot, not merely a KV opcode: PUT/DELET are
 *     the phase-1 values; ConfChange/NoOp are reserved for the
 *     distributed phase. Do not overload it with state-machine ops.
 *
 * Recovery contract:
 *   read Magic+Length -> bound-check Length -> read Body -> read CRC ->
 *   verify. On magic mismatch, insane length, short read, or CRC failure:
 *   truncate at the beginning of this record. This is an append-only WAL,
 *   not a resync-able heap; the tail-truncate rule bounds damage to the
 *   last incomplete record.
 *
 * Deliberate trade-off:
 *   Single trailing CRC over the whole frame, plus a cheap Length sanity
 *   check, instead of a second length-CRC. This avoids dual-CRC
 *   complexity while still catching Length corruption before it can
 *   steer the reader into a bogus offset.
 *
 * Evolution note:
 *   In the single-node KV phase, Body carries Key/Value directly. When
 *   the Raft layer grows ConfChange/NoOp/snapshot semantics, move the
 *   state-machine payload into an opaque Data field and keep the Raft
 *   core ignorant of the KV schema.
 *
 * Non-goals:
 *   This is the local WAL framing, not the RPC wire format.
 *   AppendEntries should use protobuf/batched entries; keep persistence
 *   format and network format decoupled so each can evolve independently.
 */

#include <string>
#include <cstdint>
#include <vector>

struct WALRecord
{
    enum Type : uint8_t
    {
        PUT = 1,
        DELETE = 2,
    };

    Type type; // 操作类型
    uint64_t index;
    uint64_t term;
    std::string key;   // 键
    std::string value; // 值
};

class Codec
{
public:
    static std::string Encode(const WALRecord &record); // 编码

    static bool Decode(const char *data, size_t length, WALRecord &out_record, size_t &consumed); // 解码

    static constexpr uint16_t kMagic = 0xBEAF;
    static constexpr size_t kHdr = 2 + 4; // magic + body_len;
    static constexpr size_t kMinBody = 1 + 8 + 8 + 4 + 4;
    static constexpr size_t kCrc = 4;
    static constexpr size_t kMaxRecordSize = 64 * 1024 * 1024;
};