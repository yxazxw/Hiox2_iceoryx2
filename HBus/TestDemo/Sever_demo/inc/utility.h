#pragma once
#include <string>
#include <sys/time.h>
#include <ctime>
#include <unistd.h>
#include <sys/syscall.h>
#include <sstream>
std::string getTimeStr()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm* tm_info = localtime(&tv.tv_sec);

    char buffer[30]={0};
    strftime(buffer, 30, "%Y-%m-%d %H:%M:%S", tm_info);
    char currentTime[40]={0};
    snprintf(currentTime, 40, "%s.%06ld ", buffer, tv.tv_usec);
    return std::string(currentTime);
}

std::string buildPayload(size_t size, int offset)
{
    std::string payload;
    payload.reserve(size);
    for (size_t i = 0; i < size; ++i)
    {
        payload.push_back(static_cast<char>((i + offset) & 0xFF));
    }
    return payload;
}

std::string formatHexSlice(const std::string& data, size_t start, size_t count)
{
    char buf[3] = {0};
    std::string hex;
    hex.reserve(count * 3);
    size_t end = std::min(start + count, data.size());
    for (size_t idx = start; idx < end; ++idx)
    {
        if (!hex.empty())
        {
            hex.push_back(' ');
        }
        snprintf(buf, sizeof(buf), "%02x", static_cast<unsigned char>(data[idx]));
        hex += buf;
    }
    return hex;
}

void print_thread_id(const std::string &thread_name)
{
    pid_t tid = static_cast<pid_t>(syscall(SYS_gettid));
    std::ostringstream oss;
    oss << "Current thread ID (TID): " << "[" << thread_name << "] "
        << "std::thread::id: " << tid;
    printf("%s\n", oss.str().c_str());
}