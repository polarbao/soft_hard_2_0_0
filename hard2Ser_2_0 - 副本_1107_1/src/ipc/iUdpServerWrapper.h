#pragma once

#include <memory>
#include <string>
#include <functional>
#include <map>

/**
 * @brief UDP客户端信息结构
 */
struct UdpClient
{
    std::string clientIp;    // 客户端IP
    int clientPort;          // 客户端端口
    int64_t lastActiveTime;  // 最后活跃时间
    
    UdpClient() : clientPort(0), lastActiveTime(0) {}
    UdpClient(const std::string& ip, int port, int64_t activeTime = 0) 
        : clientIp(ip), clientPort(port), lastActiveTime(activeTime) {}
    
    // 生成唯一标识符
    std::string GetKey() const {
        return clientIp + ":" + std::to_string(clientPort);
    }
};

/**
 * @brief UDP消息结构
 */
struct UdpMessage
{
    std::string clientIp;    // 发送方IP
    int clientPort;          // 发送方端口
    std::string data;        // 消息数据
    size_t dataSize;         // 数据大小
    
    UdpMessage() : clientPort(0), dataSize(0) {}
    UdpMessage(const std::string& ip, int port, const std::string& msg) 
        : clientIp(ip), clientPort(port), data(msg), dataSize(msg.size()) {}
    
    // 生成客户端唯一标识符
    std::string GetClientKey() const {
        return clientIp + ":" + std::to_string(clientPort);
    }
};

/**
 * @brief UDP服务器接口类
 * @author hard2Ser Team
 * @brief 提供UDP服务器的统一接口，支持无连接通信
 */
class IUdpServerWrapper
{
public:
    virtual ~IUdpServerWrapper() = default;
    
    /**
     * @brief 启动UDP服务器
     * @param ip 绑定的IP地址，默认为"0.0.0.0"
     * @param port 监听端口
     * @return 成功返回true，失败返回false
     */
    virtual bool Start(const std::string& ip = "0.0.0.0", int port = 8081) = 0;
    
    /**
     * @brief 停止UDP服务器
     */
    virtual void Stop() = 0;
    
    /**
     * @brief 检查服务器是否正在运行
     * @return 运行中返回true，否则返回false
     */
    virtual bool IsRunning() const = 0;
    
    /**
     * @brief 获取当前监听的端口
     * @return 端口号，未启动时返回0
     */
    virtual int GetPort() const = 0;
    
    /**
     * @brief 发送数据到指定客户端
     * @param clientIp 客户端IP
     * @param clientPort 客户端端口
     * @param data 要发送的数据
     * @return 成功返回true，失败返回false
     */
    virtual bool SendData(const std::string& clientIp, int clientPort, const std::string& data) = 0;
    
    /**
     * @brief 回复消息（向最后一个发送方发送数据）
     * @param message 原始消息（包含发送方信息）
     * @param data 要发送的数据
     * @return 成功返回true，失败返回false
     */
    virtual bool ReplyData(const UdpMessage& message, const std::string& data) = 0;
    
    /**
     * @brief 广播数据到所有已知客户端
     * @param data 要广播的数据
     * @return 成功发送的客户端数
     */
    virtual int BroadcastData(const std::string& data) = 0;
    
    /**
     * @brief 获取当前活跃客户端数
     * @return 客户端数
     */
    virtual int GetActiveClientCount() const = 0;
    
    /**
     * @brief 获取所有已知客户端信息
     * @return 客户端信息列表 (key -> UdpClient)
     */
    virtual std::map<std::string, UdpClient> GetAllClients() const = 0;
    
    /**
     * @brief 清理超时的客户端记录
     * @param timeoutSeconds 超时时间(秒)，默认300秒
     * @return 清理的客户端数
     */
    virtual int CleanupTimeoutClients(int timeoutSeconds = 300) = 0;
    
    /**
     * @brief 设置消息接收回调
     * @param callback 回调函数 (UdpMessage)
     */
    virtual void SetOnMessageCallback(std::function<void(const UdpMessage&)> callback) = 0;
    
    /**
     * @brief 设置新客户端发现回调
     * @param callback 回调函数 (UdpClient)
     */
    virtual void SetOnNewClientCallback(std::function<void(const UdpClient&)> callback) = 0;
    
    /**
     * @brief 设置错误回调
     * @param callback 回调函数 (errorCode, errorMessage)
     */
    virtual void SetOnErrorCallback(std::function<void(int, const std::string&)> callback) = 0;
    
    /**
     * @brief 设置服务器配置
     * @param bufferSize 接收缓冲区大小，默认8192字节
     * @param enableBroadcast 是否启用广播，默认false
     * @param clientTimeout 客户端超时时间(秒)，默认300秒
     */
    virtual void SetServerConfig(int bufferSize = 8192, bool enableBroadcast = false, int clientTimeout = 300) = 0;
};

