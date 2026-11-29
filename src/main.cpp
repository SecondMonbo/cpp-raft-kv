#include "Codec.hpp"
#include <cstdio>

int main()
{
    WALRecord r;
    r.type = WALRecord::PUT;
    r.term = 7;
    r.index = 42;
    r.key = "name";
    r.value = "raft";

    std::string frame = Codec::Encode(r);
    printf("encoded %zu bytes\n", frame.size());

    WALRecord out{};
    size_t consumed = 0;
    if (!Codec::Decode(frame.data(), frame.size(), out, consumed))
    {
        printf("decode failed\n");
        return 1;
    }
    printf("decoded term=%lu index=%lu key=%s value=%s consumed=%zu\n",
           (unsigned long)out.term, (unsigned long)out.index,
           out.key.c_str(), out.value.c_str(), consumed);
    return 0;
}