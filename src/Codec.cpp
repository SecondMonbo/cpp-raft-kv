#include "Codec.hpp"
#include "ByteReader.hpp"

#include <stdexcept>

#include <crc32c/crc32c.h>

namespace
{
    void AppendU16BE(std::string &out, uint16_t v)
    {
        out.push_back(static_cast<char>((v >> 8) & 0xFF));
        out.push_back(static_cast<char>(v & 0xFF));
    }

    void AppendU32BE(std::string &out, uint32_t v)
    {
        out.push_back(static_cast<char>((v >> 24) & 0xFF));
        out.push_back(static_cast<char>((v >> 16) & 0xFF));
        out.push_back(static_cast<char>((v >> 8) & 0xFF));
        out.push_back(static_cast<char>(v & 0xFF));
    }

    void AppendU64BE(std::string &out, uint64_t v)
    {
        // big-endian: high 32 bits first, then low 32 bits;
        AppendU32BE(out, static_cast<uint32_t>(v >> 32));
        AppendU32BE(out, static_cast<uint32_t>(v));
    }
}

std::string Codec::Encode(const WALRecord &record)
{
    std::string body;
    body.push_back(static_cast<char>(record.type));
    AppendU64BE(body, record.term);
    AppendU64BE(body, record.index);

    if (record.key.size() + record.value.size() > kMaxRecordSize)
    {
        throw std::length_error("WAL record too large");
    }

    AppendU32BE(body, static_cast<uint32_t>(record.key.size()));
    body.append(record.key);
    AppendU32BE(body, static_cast<uint32_t>(record.value.size()));
    body.append(record.value);

    std::string header;
    AppendU16BE(header, kMagic);
    AppendU32BE(header, static_cast<uint32_t>(body.size()));

    std::string frame = header + body;

    uint32_t crc = crc32c::Crc32c(frame.data(), frame.size());
    AppendU32BE(frame, crc);

    return frame;
}

bool Codec::Decode(const char *data, size_t length, WALRecord &out, size_t &consumed)
{
    consumed = 0;

    ByteReader in(data, length);

    if (length < kHdr + kMinBody + kCrc)
        return false;

    uint16_t magic = 0;
    if (!in.ReadU16BE(magic) || magic != kMagic)
        return false;

    uint32_t body_len = 0;
    if (!in.ReadU32BE(body_len))
        return false;
    if (body_len < kMinBody || body_len > kMaxRecordSize)
        return false;
    if (!in.Need(static_cast<size_t>(body_len) + kCrc))
        return false;

    const char *body_start = in.position();
    ByteReader body(body_start, body_len);
    ByteReader trailer(body_start + body_len, kCrc);

    uint32_t stored_crc = 0;
    if (!trailer.ReadU32BE(stored_crc))
        return false;
    uint32_t computed_crc = crc32c::Crc32c(data, kHdr + body_len);
    if (stored_crc != computed_crc)
        return false;

    uint8_t type = 0;
    uint64_t term = 0, index = 0;
    uint32_t key_len = 0, val_len = 0;
    const char *key = nullptr, *value = nullptr;

    if (!body.ReadU8BE(type))
        return false;
    if (type != WALRecord::PUT && type != WALRecord::DELETE)
        return false;
    if (!body.ReadU64BE(term))
        return false;
    if (!body.ReadU64BE(index))
        return false;
    if (!body.ReadU32BE(key_len))
        return false;
    if (!body.ReadBytes(key_len, key))
        return false;
    if (!body.ReadU32BE(val_len))
        return false;
    if (!body.ReadBytes(val_len, value))
        return false;
    if (!body.Empty())
        return false;

    out.type = static_cast<WALRecord::Type>(type);
    out.term = term;
    out.index = index;
    out.key.assign(key, key_len);
    out.value.assign(value, val_len);

    consumed = kHdr + body_len + kCrc;
    return true;
}
