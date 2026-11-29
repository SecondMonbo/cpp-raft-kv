#pragma once

#include <string>
#include <cstdint>
#include <vector>

class WALRecord;

class WALManager
{
public:
    WALManager(const std::string &filepath);
    ~WALManager() = default;

    bool Append(const WALRecord &record); // 日志追加

    bool Sync(); // 强制刷盘

    std::vector<WALRecord> Recover(); // 读取有效日志

private:
    std::string filepath_;
    int fd_; // 系统调用
};
