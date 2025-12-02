#pragma once

#include "iTcpServerWrapper.h"
#include "hv/TcpServer.h"
#include <memory>
#include <atomic>
#include <mutex>

class TcpServerWrapperImpl;

/**
 * @brief TCP服务器包装类
 * @author hard2Ser Team  
 * @brief 基于libhv实现的TCP服务器，提供PIMPL设计模式的封装
 */
class TcpServerWrapper : public ITcpServerWrapper
{
public:
    TcpServerWrapper();
    ~TcpServerWrapper() = default;
    
    bool Start(const std::string& ip = "0.0.0.0", int port = 8080) override;
    void Stop() override;
    bool IsRunning() const override;
    int GetPort() const override;
    
    bool SendData(int connId, const std::string& data) override;
    int BroadcastData(const std::string& data) override;
    bool DisconnectClient(int connId) override;
    
    int GetConnectionCount() const override;
    std::map<int, TcpConnection> GetAllConnections() const override;
    
    void SetOnConnectionCallback(std::function<void(const TcpConnection&)> callback) override;
    void SetOnDisconnectionCallback(std::function<void(int)> callback) override;
    void SetOnMessageCallback(std::function<void(const TcpMessage&)> callback) override;
    void SetOnErrorCallback(std::function<void(int, const std::string&)> callback) override;
    
    void SetServerConfig(int maxConnections = 1000, bool keepAlive = true, int timeout = 60) override;

private:
    std::unique_ptr<TcpServerWrapperImpl> m_pImpl;
};

/**
 * @brief TCP服务器实现类
 * @author hard2Ser Team
 * @brief 基于libhv的TcpServer实现具体功能
 */
class TcpServerWrapperImpl : public ITcpServerWrapper
{
public:
    TcpServerWrapperImpl();
    ~TcpServerWrapperImpl() override;
    
    bool Start(const std::string& ip = "0.0.0.0", int port = 8080) override;
    void Stop() override;
    bool IsRunning() const override;
    int GetPort() const override;
    
    bool SendData(int connId, const std::string& data) override;
    int BroadcastData(const std::string& data) override;
    bool DisconnectClient(int connId) override;
    
    int GetConnectionCount() const override;
    std::map<int, TcpConnection> GetAllConnections() const override;
    
    void SetOnConnectionCallback(std::function<void(const TcpConnection&)> callback) override;
    void SetOnDisconnectionCallback(std::function<void(int)> callback) override;
    void SetOnMessageCallback(std::function<void(const TcpMessage&)> callback) override;
    void SetOnErrorCallback(std::function<void(int, const std::string&)> callback) override;
    
    void SetServerConfig(int maxConnections = 1000, bool keepAlive = true, int timeout = 60) override;

private:
    // libhv回调函数
    void OnConnection(const hv::SocketChannelPtr& channel);
    void OnMessage(const hv::SocketChannelPtr& channel, hv::Buffer* buf);
    void OnWriteComplete(const hv::SocketChannelPtr& channel, hv::Buffer* buf);
    
    // 辅助函数
    void HandleError(int errorCode, const std::string& errorMessage);
    TcpConnection CreateConnectionInfo(const hv::SocketChannelPtr& channel);
    int GenerateConnectionId();
    
private:
    std::unique_ptr<hv::TcpServer> m_server;
    std::string m_bindIp;
    int m_bindPort;
    std::atomic<bool> m_isRunning;
    std::atomic<int> m_connectionIdCounter;
    
    // 连接管理
    mutable std::mutex m_connectionsMutex;
    std::map<int, TcpConnection> m_connections;            // connId -> TcpConnection
    std::map<hv::SocketChannelPtr, int> m_channelToConnId; // channel -> connId
    std::map<int, hv::SocketChannelPtr> m_connIdToChannel; // connId -> channel
    
    // 配置参数
    int m_maxConnections;
    bool m_keepAlive;
    int m_timeout;
    
    // 回调函数
    std::function<void(const TcpConnection&)> m_onConnectionCallback;
    std::function<void(int)> m_onDisconnectionCallback;
    std::function<void(const TcpMessage&)> m_onMessageCallback;
    std::function<void(int, const std::string&)> m_onErrorCallback;
};

