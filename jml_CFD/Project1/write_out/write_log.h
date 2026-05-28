#pragma once
#include <iostream>
#include <fstream>
#include <streambuf>

class CustomStreamBuffer : public std::streambuf {
public:
    CustomStreamBuffer(char* buffer, size_t size) {
        setp(buffer, buffer + size);  // 设置输出缓冲区
    }

protected:
    // 在需要的时候将缓冲区数据写入实际输出流
    virtual int overflow(int c = EOF) override {
        if (c != EOF) {
            *pptr() = c;  // 在缓冲区中写入字符
            pbump(1);  // 更新缓冲区指针
        }
        return sync();  // 处理缓冲区
    }

    virtual int sync() override {
        std::streamsize size = pptr() - pbase();
        if (size > 0) {
            std::cout.write(pbase(), size);  // 将缓冲区内容写入实际流
            pbump(-static_cast<int>(size));  // 重置缓冲区指针
        }
        return 0;
    }
};
