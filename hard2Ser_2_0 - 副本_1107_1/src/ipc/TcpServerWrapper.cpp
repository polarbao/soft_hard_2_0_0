#include "TcpServerWrapper.h"
#include "global.h"
#include <algorithm>
#include <sstream>

// TcpServerWrapper Implementation
TcpServerWrapper::TcpServerWrapper()
    : m_pImpl(std::make_unique<TcpServerWrapperImpl>())
{
}

bool TcpServerWrapper::Start(const std::string& ip, int port)
{
    return m_pImpl ? m_pImpl->Start(ip, port) : false;
}

void TcpServerWrapper::Stop()
{
    if (m_pImpl) {
        m_pImpl->Stop();
    }
}

bool TcpServerWrapper::IsRunning() const
{
    return m_pImpl ? m_pImpl->IsRunning() : false;
}

int TcpServerWrapper::GetPort() const
{
    return m_pImpl ? m_pImpl->GetPort() : 0;
}

bool TcpServerWrapper::SendData(int connId, const std::string& data)
{
    return m_pImpl ? m_pImpl->SendData(connId, data) : false;
}

int TcpServerWrapper::BroadcastData(const std::string& data)
{
    return m_pImpl ? m_pImpl->BroadcastData(data) : 0;
}

bool TcpServerWrapper::DisconnectClient(int connId)
{
    return m_pImpl ? m_pImpl->DisconnectClient(connId) : false;
}

int TcpServerWrapper::GetConnectionCount() const
{
    return m_pImpl ? m_pImpl->GetConnectionCount() : 0;
}

std::map<int, TcpConnection> TcpServerWrapper::GetAllConnections() const
{
    return m_pImpl ? m_pImpl->GetAllConnections() : std::map<int, TcpConnection>();
}

void TcpServerWrapper::SetOnConnectionCallback(std::function<void(const TcpConnection&)> callback)
{
    if (m_pImpl) {
        m_pImpl->SetOnConnectionCallback(std::move(callback));
    }
}

void TcpServerWrapper::SetOnDisconnectionCallback(std::function<void(int)> callback)
{
    if (m_pImpl) {
        m_pImpl->SetOnDisconnectionCallback(std::move(callback));
    }
}

void TcpServerWrapper::SetOnMessageCallback(std::function<void(const TcpMessage&)> callback)
{
    if (m_pImpl) {
        m_pImpl->SetOnMessageCallback(std::move(callback));
    }
}

void TcpServerWrapper::SetOnErrorCallback(std::function<void(int, const std::string&)> callback)
{
    if (m_pImpl) {
        m_pImpl->SetOnErrorCallback(std::move(callback));
    }
}

void TcpServerWrapper::SetServerConfig(int maxConnections, bool keepAlive, int timeout)
{
    if (m_pImpl) {
        m_pImpl->SetServerConfig(maxConnections, keepAlive, timeout);
    }
}

// TcpServerWrapperImpl Implementation
TcpServerWrapperImpl::TcpServerWrapperImpl()
    : m_server(std::make_unique<hv::TcpServer>())
    , m_bindPort(0)
    , m_isRunning(false)
    , m_connectionIdCounter(0)
    , m_maxConnections(1000)
    , m_keepAlive(true)
    , m_timeout(60)
{
}

TcpServerWrapperImpl::~TcpServerWrapperImpl()
{
    Stop();
}

bool TcpServerWrapperImpl::Start(const std::string& ip, int port)
{
    if (m_isRunning) {
        LOG_INFO(QString("TCP Server is already running on %1:%2").arg(ip.c_str()).arg(port));
        return true;
    }
    
    try {
        m_bindIp = ip;
        m_bindPort = port;
        
        // 设置服务器配置
        m_server->setMaxConnectionCount(m_maxConnections);
        m_server->setKeepalive(m_keepAlive);
        if (m_timeout > 0) {
            m_server->setReadTimeout(m_timeout * 1000); // 转换为毫秒
        }
        
        // 设置回调函数
        m_server->onConnection = [this](const hv::SocketChannelPtr& channel) {
            OnConnection(channel);
        };
        
        m_server->onMessage = [this](const hv::SocketChannelPtr& channel, hv::Buffer* buf) {
            OnMessage(channel, buf);
        };
        
        m_server->onWriteComplete = [this](const hv::SocketChannelPtr& channel, hv::Buffer* buf) {
            OnWriteComplete(channel, buf);
        };
        
        // 启动服务器
        int ret = m_server->createsocket(port, ip.c_str());
        if (ret != 0) {
            HandleError(ret, "Failed to create socket");
            return false;
        }
        
        ret = m_server->start();
        if (ret != 0) {
            HandleError(ret, "Failed to start TCP server");
            return false;
        }
        
        m_isRunning = true;
        LOG_INFO(QString("TCP Server started successfully on %1:%2").arg(ip.c_str()).arg(port));
        return true;
        
    } catch (const std::exception& e) {
        HandleError(-1, std::string("Exception starting TCP server: ") + e.what());
        return false;
    }
}

void TcpServerWrapperImpl::Stop()
{
    if (!m_isRunning) {
        return;
    }
    
    try {
        // 清理所有连接
        {
            std::lock_guard<std::mutex> lock(m_connectionsMutex);
            m_connections.clear();
            m_channelToConnId.clear();
            m_connIdToChannel.clear();
        }
        
        // 停止服务器
        m_server->stop();
        m_isRunning = false;
        
        LOG_INFO(QString("TCP Server stopped on %1:%2").arg(m_bindIp.c_str()).arg(m_bindPort));
        
    } catch (const std::exception& e) {
        HandleError(-1, std::string("Exception stopping TCP server: ") + e.what());
    }
}

bool TcpServerWrapperImpl::IsRunning() const
{
    return m_isRunning;
}

int TcpServerWrapperImpl::GetPort() const
{
    return m_isRunning ? m_bindPort : 0;
}

bool TcpServerWrapperImpl::SendData(int connId, const std::string& data)
{
    std::lock_guard<std::mutex> lock(m_connectionsMutex);
    
    auto it = m_connIdToChannel.find(connId);
    if (it == m_connIdToChannel.end()) {
        HandleError(-1, "Connection not found: " + std::to_string(connId));
        return false;
    }
    
    try {
        hv::SocketChannelPtr channel = it->second;
        if (channel && channel->isConnected()) {
            int ret = channel->write(data.c_str(), data.size());
            if (ret < 0) {
                HandleError(ret, "Failed to send data to connection: " + std::to_string(connId));
                return false;
            }
            return true;
        } else {
            HandleError(-1, "Channel is disconnected: " + std::to_string(connId));
            return false;
        }
    } catch (const std::exception& e) {
        HandleError(-1, std::string("Exception sending data: ") + e.what());
        return false;
    }
}

int TcpServerWrapperImpl::BroadcastData(const std::string& data)
{
    std::lock_guard<std::mutex> lock(m_connectionsMutex);
    
    int successCount = 0;
    for (const auto& pair : m_connIdToChannel) {
        try {
            hv::SocketChannelPtr channel = pair.second;
            if (channel && channel->isConnected()) {
                int ret = channel->write(data.c_str(), data.size());
                if (ret >= 0) {
                    successCount++;
                }
            }
        } catch (const std::exception& e) {
            LOG_INFO(QString("Exception broadcasting to connection %1: %2")
                .arg(pair.first).arg(e.what()));
        }
    }
    
    LOG_INFO(QString("Broadcast data to %1/%2 connections")
        .arg(successCount).arg(m_connIdToChannel.size()));
    
    return successCount;
}

bool TcpServerWrapperImpl::DisconnectClient(int connId)
{
    std::lock_guard<std::mutex> lock(m_connectionsMutex);
    
    auto it = m_connIdToChannel.find(connId);
    if (it == m_connIdToChannel.end()) {
        return false;
    }
    
    try {
        hv::SocketChannelPtr channel = it->second;
        if (channel) {
            channel->close();
            return true;
        }
    } catch (const std::exception& e) {
        HandleError(-1, std::string("Exception disconnecting client: ") + e.what());
    }
    
    return false;
}

int TcpServerWrapperImpl::GetConnectionCount() const
{
    std::lock_guard<std::mutex> lock(m_connectionsMutex);
    return static_cast<int>(m_connections.size());
}

std::map<int, TcpConnection> TcpServerWrapperImpl::GetAllConnections() const
{
    std::lock_guard<std::mutex> lock(m_connectionsMutex);
    return m_connections;
}

void TcpServerWrapperImpl::SetOnConnectionCallback(std::function<void(const TcpConnection&)> callback)
{
    m_onConnectionCallback = std::move(callback);
}

void TcpServerWrapperImpl::SetOnDisconnectionCallback(std::function<void(int)> callback)
{
    m_onDisconnectionCallback = std::move(callback);
}

void TcpServerWrapperImpl::SetOnMessageCallback(std::function<void(const TcpMessage&)> callback)
{
    m_onMessageCallback = std::move(callback);
}

void TcpServerWrapperImpl::SetOnErrorCallback(std::function<void(int, const std::string&)> callback)
{
    m_onErrorCallback = std::move(callback);
}

void TcpServerWrapperImpl::SetServerConfig(int maxConnections, bool keepAlive, int timeout)
{
    m_maxConnections = maxConnections;
    m_keepAlive = keepAlive;
    m_timeout = timeout;
    
    LOG_INFO(QString("TCP Server config updated: maxConn=%1, keepAlive=%2, timeout=%3")
        .arg(maxConnections).arg(keepAlive).arg(timeout));
}

void TcpServerWrapperImpl::OnConnection(const hv::SocketChannelPtr& channel)
{
    if (!channel) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(m_connectionsMutex);
    
    if (channel->isConnected()) {
        // 新连接
        int connId = GenerateConnectionId();
        TcpConnection conn = CreateConnectionInfo(channel);
        conn.connId = connId;
        
        m_connections[connId] = conn;
        m_channelToConnId[channel] = connId;
        m_connIdToChannel[connId] = channel;
        
        LOG_INFO(QString("New TCP connection: ID=%1, Client=%2:%3, Total=%4")
            .arg(connId).arg(conn.clientIp.c_str()).arg(conn.clientPort).arg(m_connections.size()));
        
        // 触发回调
        if (m_onConnectionCallback) {
            m_onConnectionCallback(conn);
        }
    } else {
        // 连接断开
        auto it = m_channelToConnId.find(channel);
        if (it != m_channelToConnId.end()) {
            int connId = it->second;
            
            m_connections.erase(connId);
            m_channelToConnId.erase(channel);
            m_connIdToChannel.erase(connId);
            
            LOG_INFO(QString("TCP connection closed: ID=%1, Total=%2")
                .arg(connId).arg(m_connections.size()));
            
            // 触发回调
            if (m_onDisconnectionCallback) {
                m_onDisconnectionCallback(connId);
            }
        }
    }
}

void TcpServerWrapperImpl::OnMessage(const hv::SocketChannelPtr& channel, hv::Buffer* buf)
{
    if (!channel || !buf) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(m_connectionsMutex);
    
    auto it = m_channelToConnId.find(channel);
    if (it == m_channelToConnId.end()) {
        HandleError(-1, "Received message from unknown connection");
        return;
    }
    
    int connId = it->second;
    std::string data(static_cast<const char*>(buf->data()), buf->size());
    
    TcpMessage message(connId, data);
    
    LOG_INFO(QString("TCP message received: ConnID=%1, Size=%2 bytes")
        .arg(connId).arg(data.size()));
    
    // 触发回调
    if (m_onMessageCallback) {
        m_onMessageCallback(message);
    }
}

void TcpServerWrapperImpl::OnWriteComplete(const hv::SocketChannelPtr& channel, hv::Buffer* buf)
{
    // 可以在这里处理写入完成事件，比如统计发送数据量等
    if (buf) {
        std::lock_guard<std::mutex> lock(m_connectionsMutex);
        auto it = m_channelToConnId.find(channel);
        if (it != m_channelToConnId.end()) {
            LOG_INFO(QString("TCP data sent: ConnID=%1, Size=%2 bytes")
                .arg(it->second).arg(buf->size()));
        }
    }
}

void TcpServerWrapperImpl::HandleError(int errorCode, const std::string& errorMessage)
{
    LOG_INFO(QString("TCP Server Error [%1]: %2").arg(errorCode).arg(errorMessage.c_str()));
    
    if (m_onErrorCallback) {
        m_onErrorCallback(errorCode, errorMessage);
    }
}

TcpConnection TcpServerWrapperImpl::CreateConnectionInfo(const hv::SocketChannelPtr& channel)
{
    TcpConnection conn;
    if (channel) {
        conn.clientIp = channel->peeraddr();
        conn.clientPort = channel->peerport();
        conn.isConnected = channel->isConnected();
    }
    return conn;
}

int TcpServerWrapperImpl::GenerateConnectionId()
{
    return ++m_connectionIdCounter;
}

