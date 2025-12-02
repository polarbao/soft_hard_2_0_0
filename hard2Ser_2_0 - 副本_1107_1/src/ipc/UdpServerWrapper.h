#pragma once

#include "iUdpServerWrapper.h"
#include "hv/UdpServer.h"
#include <memory>
#include <atomic>
#include <mutex>
#include <chrono>

class UdpServerWrapperImpl;

/**
 * @brief UDP服务器包装类
 * @author hard2Ser Team  
 * @brief 基于libhv实现的UDP服务器，提供PIMPL设计模式的封装
 */
class UdpServerWrapper : public IUdpServerWrapper
{
public:
    UdpServerWrapper();
    ~UdpServerWrapper() = default;
    
    bool Start(const std::string& ip = "0.0.0.0", int port = 8081) override;
    void Stop() override;
    bool IsRunning() const override;
    int GetPort() const override;
    
    bool SendData(const std::string& clientIp, int clientPort, const std::string& data) override;
    bool ReplyData(const UdpMessage& message, const std::string& data) override;
    int BroadcastData(const std::string& data) override;
    
    int GetActiveClientCount() const override;
    std::map<std::string, UdpClient> GetAllClients() const override;
    int CleanupTimeoutClients(int timeoutSeconds = 300) override;
    
    void SetOnMessageCallback(std::function<void(const UdpMessage&)> callback) override;
    void SetOnNewClientCallback(std::function<void(const UdpClient&)> callback) override;
    void SetOnErrorCallback(std::function<void(int, const std::string&)> callback) override;
    
    void SetServerConfig(int bufferSize = 8192, bool enableBroadcast = false, int clientTimeout = 300) override;

private:
    std::unique_ptr<UdpServerWrapperImpl> m_pImpl;
};

/**
 * @brief UDP服务器实现类
 * @author hard2Ser Team
 * @brief 基于libhv的UdpServer实现具体功能
 */
class UdpServerWrapperImpl : public IUdpServerWrapper
{
public:
    UdpServerWrapperImpl();
    ~UdpServerWrapperImpl() override;
    
    bool Start(const std::string& ip = "0.0.0.0", int port = 8081) override;
    void Stop() override;
    bool IsRunning() const override;
    int GetPort() const override;
    
    bool SendData(const std::string& clientIp, int clientPort, const std::string& data) override;
    bool ReplyData(const UdpMessage& message, const std::string& data) override;
    int BroadcastData(const std::string& data) override;
    
    int GetActiveClientCount() const override;
    std::map<std::string, UdpClient> GetAllClients() const override;
    int CleanupTimeoutClients(int timeoutSeconds = 300) override;
    
    void SetOnMessageCallback(std::function<void(const UdpMessage&)> callback) override;
    void SetOnNewClientCallback(std::function<void(const UdpClient&)> callback) override;
    void SetOnErrorCallback(std::function<void(int, const std::string&)> callback) override;
    
    void SetServerConfig(int bufferSize = 8192, bool enableBroadcast = false, int clientTimeout = 300) override;

private:
    // libhv回调函数
    void OnMessage(const hv::SocketChannelPtr& channel, hv::Buffer* buf);
    
    // 辅助函数
    void HandleError(int errorCode, const std::string& errorMessage);
    UdpClient CreateClientInfo(const hv::SocketChannelPtr& channel);
    void UpdateClientActiveTime(const std::string& clientKey);
    int64_t GetCurrentTimeMs();
    std::string GetAddressKey(const std::string& ip, int port);
    
private:
    std::unique_ptr<hv::UdpServer> m_server;
    std::string m_bindIp;
    int m_bindPort;
    std::atomic<bool> m_isRunning;
    
    // 客户端管理
    mutable std::mutex m_clientsMutex;
    std::map<std::string, UdpClient> m_clients; // clientKey -> UdpClient
    
    // 配置参数
    int m_bufferSize;
    bool m_enableBroadcast;
    int m_clientTimeout;
    
    // 回调函数
    std::function<void(const UdpMessage&)> m_onMessageCallback;
    std::function<void(const UdpClient&)> m_onNewClientCallback;
    std::function<void(int, const std::string&)> m_onErrorCallback;
};

