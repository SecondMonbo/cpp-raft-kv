#pragma once

#include <cstddef>
#include <cstdint>

class ByteReader
{
public:
    ByteReader() : p_(nullptr), remaining_(0) {}
    ByteReader(const char *data, size_t size) : p_(data), remaining_(size) {}

    size_t Remaining() const { return remaining_; }
    bool Empty() const { return remaining_ == 0; }
    bool Need(size_t n) const { return remaining_ >= n; }
    const char *position() const { return p_; }

    bool ReadU8BE(uint8_t &v)
    {
        if (!Need(1))
            return false;
        v = static_cast<uint8_t>(*p_);
        p_ += 1;
        remaining_ -= 1;
        return true;
    }

    bool ReadU16BE(uint16_t &v)
    {
        if (!Need(2))
            return false;
        v = (static_cast<uint16_t>(static_cast<uint8_t>(p_[0])) << 8) |
            (static_cast<uint16_t>(static_cast<uint8_t>(p_[1])));
        p_ += 2;
        remaining_ -= 2;
        return true;
    }

    bool ReadU32BE(uint32_t &v)
    {
        if (!Need(4))
            return false;
        v = (static_cast<uint32_t>(static_cast<uint8_t>(p_[0])) << 24) |
            (static_cast<uint32_t>(static_cast<uint8_t>(p_[1])) << 16) |
            (static_cast<uint32_t>(static_cast<uint8_t>(p_[2])) << 8) |
            static_cast<uint32_t>(static_cast<uint8_t>(p_[3]));
        p_ += 4;
        remaining_ -= 4;
        return true;
    }

    bool ReadU64BE(uint64_t &v)
    {
        if (!Need(8))
            return false;
        uint32_t hi, lo;
        ReadU32BE(hi);
        ReadU32BE(lo);
        v = (static_cast<uint64_t>(hi) << 32) | lo;
        return true;
    }

    bool ReadBytes(size_t n, const char *&out)
    {
        if (!Need(n))
            return false;
        out = p_;
        p_ += n;
        remaining_ -= n;
        return true;
    }

private:
    const char *p_;
    size_t remaining_;
};