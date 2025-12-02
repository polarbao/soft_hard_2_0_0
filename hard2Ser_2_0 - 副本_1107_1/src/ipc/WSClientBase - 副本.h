#pragma once

#include <string>
#include <functional>
//#include "common.h"

struct NetMsg
{

};

class WSClientBase {
public:
    using ConnectCallback = std::function<void(bool)>;       // 连接结果回调
    using MessageCallback = std::function<void(const NetMsg&)>; // 消息接收回调
    using ErrorCallback = std::function<void(const std::string&)>; // 错误回调

    virtual ~WSClientBase() = default;

    virtual void connect(const std::string& url) = 0;
    virtual void disconnect() = 0;
    virtual bool send(const NetMsg& msg) = 0; // 无锁，外部保证线程安全
    virtual bool is_connected() const = 0;

    virtual void set_connect_callback(ConnectCallback cb) = 0;
    virtual void set_message_callback(MessageCallback cb) = 0;
    virtual void set_error_callback(ErrorCallback cb) = 0;
};

