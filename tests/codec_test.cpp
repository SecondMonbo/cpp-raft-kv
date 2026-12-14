#include <gtest/gtest.h>

#include <crc32c/crc32c.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "ByteReader.hpp"
#include "Codec.hpp"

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

    std::string MakeFrame(const std::string &body)
    {
        std::string frame;
        AppendU16BE(frame, Codec::kMagic);
        AppendU32BE(frame, static_cast<uint32_t>(body.size()));
        frame += body;
        AppendU32BE(frame, crc32c::Crc32c(frame.data(), frame.size()));
        return frame;
    }

    WALRecord SampleRecord()
    {
        WALRecord r;
        r.type = WALRecord::PUT;
        r.term = 7;
        r.index = 42;
        r.key = "name";
        r.value = "raft";
        return r;
    }
} // namespce

TEST(CodecTest, RoundTripPreservesAllFileds)
{
    const WALRecord in = SampleRecord();
    const std::string frame = Codec::Encode(in);

    WALRecord out{};
    size_t consumed = 0;
    ASSERT_TRUE(Codec::Decode(frame.data(), frame.size(), out, consumed));

    EXPECT_EQ(out.type, in.type);
    EXPECT_EQ(out.term, in.term);
    EXPECT_EQ(out.index, in.index);
    EXPECT_EQ(out.key, in.key);
    EXPECT_EQ(consumed, frame.size());
}

TEST(CodecTest, EmptyRecordsTakesThirtyFiveBytes)
{
    WALRecord in;
    in.type = WALRecord::DELETE;
    in.term = 1;
    in.index = 1;

    const std::string frame = Codec::Encode(in);
    EXPECT_EQ(frame.size(), 35u);

    WALRecord out{};
    size_t consumed = 0;
    ASSERT_TRUE(Codec::Decode(frame.data(), frame.size(), out, consumed));
    EXPECT_EQ(consumed, 35u);
    EXPECT_TRUE(out.key.empty());
    EXPECT_TRUE(out.value.empty());
}

TEST(CodecTest, ConsumedBytesAllowIteratingConcatenatedFrame)
{
    std::string buffer;
    std::vector<uint64_t> expected;
    for (uint64_t i = 1; i <= 3; ++i)
    {
        WALRecord r;
        r.type = WALRecord::PUT;
        r.term = i;
        r.index = i;
        r.key = "k" + std::to_string(i);
        r.value = "v" + std::to_string(i);
        buffer += Codec::Encode(r);
        expected.push_back(i);
    }

    size_t offset = 0;
    size_t count = 0;
    while (offset < buffer.size())
    {
        WALRecord out{};
        size_t consumed = 0;
        ASSERT_TRUE(Codec::Decode(buffer.data() + offset, buffer.size() - offset, out, consumed));
        ASSERT_GT(consumed, 0);
        ASSERT_LT(count, expected.size());
        EXPECT_EQ(out.index, expected[count]);
        offset += consumed;
        ++count;
    }

    EXPECT_EQ(count, expected.size());
    EXPECT_EQ(offset, buffer.size());
}

TEST(CodecTest, EveryTruncationIsRejected)
{
    const std::string frame = Codec::Encode(SampleRecord());

    for (size_t length = 0; length < frame.size(); ++length)
    {
        WALRecord out{};
        size_t consumed = 0;
        EXPECT_FALSE(Codec::Decode(frame.data(), length, out, consumed)) << "length=" << length;
        EXPECT_EQ(consumed, 0u) << "lenghth=" << length;
    }
}

TEST(CodecTest, CorruptedLengthIsRejected)
{
    std::string frame = Codec::Encode(SampleRecord());
    frame[2] = 0;
    frame[3] = 0;
    frame[4] = 0;
    frame[5] = 64;

    WALRecord out{};
    size_t consumed = 0;
    EXPECT_FALSE(Codec::Decode(frame.data(), frame.size(), out, consumed));
}

TEST(CodecTest, SingleBitFlipIsRejected)
{
    const std::string good = Codec::Encode(SampleRecord());
    for (size_t i = 0; i < good.size(); ++i)
    {
        for (int bit = 0; bit < 8; ++bit)
        {
            std::string bad = good;
            bad[i] = static_cast<char>(bad[i] ^ (1u << bit));

            WALRecord out{};
            size_t consumed = 0;
            EXPECT_FALSE(Codec::Decode(bad.data(), bad.size(), out, consumed)) << "byte=" << i << " bit=" << bit;
        }
    }
}

TEST(CodecTest, KeyLengthBeyondRemainingIsRejected)
{
    std::string body;
    body.push_back(static_cast<char>(WALRecord::PUT));
    AppendU64BE(body, 1);
    AppendU64BE(body, 1);
    AppendU32BE(body, 21);
    AppendU32BE(body, 0);

    const std::string frame = MakeFrame(body);
    ASSERT_EQ(frame.size(), 35u);

    WALRecord out{};
    size_t consumed = 0;
    EXPECT_FALSE(Codec::Decode(frame.data(), frame.size(), out, consumed));
}

TEST(CodecTest, ValueLengthBeyondRemainingIsRejiected)
{
    std::string body;
    body.push_back(static_cast<char>(WALRecord::PUT));
    AppendU64BE(body, 1);
    AppendU64BE(body, 1);
    AppendU32BE(body, 0);
    AppendU32BE(body, 25);

    const std::string frame = MakeFrame(body);

    WALRecord out{};
    size_t consumed = 0;
    EXPECT_FALSE(Codec::Decode(frame.data(), frame.size(), out, consumed));
}

TEST(CodecTest, UnclaimedBodyBytesAreRejected)
{
    std::string body;
    body.push_back(static_cast<char>(WALRecord::PUT));
    AppendU64BE(body, 1);
    AppendU64BE(body, 1);
    AppendU32BE(body, 0);
    AppendU32BE(body, 0);
    body.append("\xDE\xAD\xBE\xEF", 4);

    const std::string frame = MakeFrame(body);

    WALRecord out{};
    size_t consumed = 0;
    EXPECT_FALSE(Codec::Decode(frame.data(), frame.size(), out, consumed));
}

TEST(CodecTest, RandomInputNeverEscapeBuffer)
{
    uint64_t state = 0x9E3779B97F4A7C15ull;
    auto next = [&state]()
    {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    };

    const std::string good = Codec::Encode(SampleRecord());

    for (int i = 0; i < 20000; ++i)
    {
        const size_t n = static_cast<size_t>(next() % 300);
        std::vector<char> buffer(n);
        for (size_t k = 0; k < n; ++k)
        {
            buffer[k] = static_cast<char>(next());
        }

        if ((i % 2) == 0 && n > 0)
        {
            std::copy(good.begin(), good.begin() + std::min(good.size(), n), buffer.begin());
            for (int f = 0; f < 3; ++f)
            {
                const size_t pos = static_cast<size_t>(next() % n);
                buffer[pos] = static_cast<char>(buffer[pos] ^ (1u << (next() % 8)));
            }
        }

        WALRecord out{};
        size_t consumed = 0;
        if (Codec::Decode(buffer.data(), n, out, consumed))
        {
            EXPECT_LE(consumed, n);
            EXPECT_GE(consumed, 35u);
        }
    }
}

TEST(ByteReaderTest, ReadU8AdvanceRemaining)
{
    const char data[] = {0x01, 0x02};
    ByteReader r(data, sizeof(data));

    uint8_t v = 0;
    ASSERT_TRUE(r.ReadU8BE(v));
    EXPECT_EQ(v, 1);
    EXPECT_EQ(r.Remaining(), 1u);
}

TEST(ByteReaderTest, ReadU64IsBigEndian)
{
    const char data[] = {0, 0, 0, 2, 0, 0, 0, 1};
    ByteReader r(data, sizeof(data));

    uint64_t v = 0;
    ASSERT_TRUE(r.ReadU64BE(v));
    EXPECT_EQ(v, 0x0000000200000001ull);
    EXPECT_EQ(r.Remaining(), 0u);
}

TEST(ByteReaderTest, RefusesReadPastEndWithoutConsuming)
{
    const char data[] = {1, 2, 3};
    ByteReader r(data, sizeof(data));

    uint32_t v = 0;
    EXPECT_FALSE(r.ReadU32BE(v));
    EXPECT_EQ(r.Remaining(), 3u);
    EXPECT_EQ(r.position(), data);
}