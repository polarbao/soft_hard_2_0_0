#pragma once

#include "IUnifiedCommunicationMgr.h"
#include "WSClientMgr.h"
#include <memory>
#include <mutex>
#include <QObject>

/**
 * @brief WebSocket通信适配器
 * @brief 将现有的WSClientMgr包装为统一通信接口
 */
class WebSocketCommunicationAdapter : public ICommunicationAdapter, public QObject
{
    Q_OBJECT

public:
    explicit WebSocketCommunicationAdapter(QObject* parent = nullptr);
    ~WebSocketCommunicationAdapter() override;

    // ICommunicationAdapter接口实现
    bool Initialize() override;
    bool Start() override;
    void Stop() override;
    bool IsConnected() const override;

    // 消息发送
    bool SendMessage(const UnifiedCommunicationMessage& message) override;
    bool SendMessageToTarget(const std::string& targetId, const std::string& data) override;
    bool BroadcastMessage(const std::string& data) override;

    // 状态查询
    CommunicationStatus GetStatus() const override;
    std::vector<ConnectionInfo> GetConnections() const override;
    ConnectionInfo GetConnectionById(const std::string& connectionId) const override;

    // 配置管理
    void SetConfiguration(const std::string& key, const std::string& value) override;
    std::string GetConfiguration(const std::string& key) const override;

    // 回调设置
    void SetMessageCallback(std::function<void(const std::string&, const std::string&)> callback) override;
    void SetStatusCallback(std::function<void(CommunicationStatus, const std::string&)> callback) override;
    void SetErrorCallback(std::function<void(int, const std::string&)> callback) override;

    // WebSocket特定方法
    void SetWSClientMgr(std::shared_ptr<IWSClientMgr> wsClientMgr);
    std::shared_ptr<IWSClientMgr> GetWSClientMgr() const;

private slots:
    // WebSocket事件处理
    void OnWSConnectStatusChanged(bool connected);
    void OnWSNetworkStatusChanged(ConnectionType connType, NetworkStatus status, const QString& message);
    void OnWSMessageReceived(const QString& msgTypeStr, const WSMsgBase& payloadStr);
    void OnWSHeartBeatAckReceived();

private:
    // WebSocket管理器
    std::shared_ptr<IWSClientMgr> m_wsClientMgr;
    
    // 配置信息
    std::unordered_map<std::string, std::string> m_configuration;
    mutable std::mutex m_configMutex;
    
    // 状态信息
    std::atomic<CommunicationStatus> m_status;
    std::atomic<bool> m_initialized;
    
    // 统计信息
    std::atomic<int> m_messagesSent;
    std::atomic<int> m_messagesReceived;
    std::atomic<long long> m_lastActivity;
    
    // 回调函数
    std::function<void(const std::string&, const std::string&)> m_messageCallback;
    std::function<void(CommunicationStatus, const std::string&)> m_statusCallback;
    std::function<void(int, const std::string&)> m_errorCallback;
    mutable std::mutex m_callbackMutex;
    
    // 辅助方法
    CommunicationStatus NetworkStatusToCommunicationStatus(NetworkStatus networkStatus) const;
    NetworkStatus CommunicationStatusToNetworkStatus(CommunicationStatus commStatus) const;
    ConnectionInfo CreateConnectionInfo() const;
    void UpdateLastActivity();
    void TriggerStatusCallback(CommunicationStatus status, const std::string& message);
    void TriggerErrorCallback(int errorCode, const std::string& errorMessage);
    void TriggerMessageCallback(const std::string& sourceId, const std::string& data);
    
    // WebSocket消息转换
    std::string ConvertMessageToWSFormat(const UnifiedCommunicationMessage& message);
    WSMsgBase CreateWSMessage(const std::string& msgType, const std::string& data);
};

/**
 * @brief WebSocket适配器工厂类
 */
class WebSocketAdapterFactory
{
public:
    static std::shared_ptr<WebSocketCommunicationAdapter> CreateAdapter(
        std::shared_ptr<IWSClientMgr> wsClientMgr = nullptr);
    
    static std::shared_ptr<WebSocketCommunicationAdapter> CreateAdapterWithConfig(
        const std::unordered_map<std::string, std::string>& config,
        std::shared_ptr<IWSClientMgr> wsClientMgr = nullptr);
};

