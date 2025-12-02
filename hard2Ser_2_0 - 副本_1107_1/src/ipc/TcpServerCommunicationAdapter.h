#pragma once

#include "IUnifiedCommunicationMgr.h"
#include "CameraTcpManager.h"
#include <memory>
#include <mutex>
#include <unordered_map>
#include <QObject>

/**
 * @brief TCP服务器通信适配器
 * @brief 将现有的CameraTcpManager包装为统一通信接口
 */
class TcpServerCommunicationAdapter : public ICommunicationAdapter, public QObject
{
    Q_OBJECT

public:
    explicit TcpServerCommunicationAdapter(QObject* parent = nullptr);
    ~TcpServerCommunicationAdapter() override;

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

    // TCP服务器特定方法
    void SetCameraTcpManager(CameraTcpManager* tcpManager);
    CameraTcpManager* GetCameraTcpManager() const;
    
    // TCP服务器配置
    void SetServerPort(int port);
    void SetMaxClients(int maxClients);
    void SetHeartbeatTimeout(int timeoutSeconds);
    bool DisconnectClient(const std::string& deviceId);

private slots:
    // TCP服务器事件处理
    void OnCameraConnected(const std::string& deviceId);
    void OnCameraDisconnected(const std::string& deviceId);
    void OnCameraDeviceStatus(const std::string& deviceId, const std::string& status);
    void OnCameraTaskFinished(const std::string& deviceId, const std::vector<CameraScanData>& scanData);
    void OnCameraTaskError(const std::string& deviceId, const std::string& errorMsg);
    void OnManagerError(int errorCode, const std::string& errorMessage);

private:
    // TCP管理器
    CameraTcpManager* m_tcpManager;  // 使用指针引用，因为CameraTcpManager是单例
    bool m_ownManager;               // 是否拥有管理器的所有权
    
    // 配置信息
    std::unordered_map<std::string, std::string> m_configuration;
    mutable std::mutex m_configMutex;
    
    // 服务器配置
    std::atomic<int> m_serverPort;
    std::atomic<int> m_maxClients;
    std::atomic<int> m_heartbeatTimeout;
    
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
    void UpdateLastActivity();
    void UpdateStatus(CommunicationStatus newStatus, const std::string& message = "");
    void TriggerStatusCallback(CommunicationStatus status, const std::string& message);
    void TriggerErrorCallback(int errorCode, const std::string& errorMessage);
    void TriggerMessageCallback(const std::string& sourceId, const std::string& data);
    
    // TCP消息处理
    CameraJsonMessage CreateCameraMessage(const UnifiedCommunicationMessage& message);
    std::string ConvertMessageToCameraFormat(const UnifiedCommunicationMessage& message);
    UnifiedCommunicationMessage ConvertCameraMessageToUnified(const std::string& deviceId, const std::string& cameraData);
    
    // 连接信息转换
    ConnectionInfo ConvertCameraClientInfo(const CameraTcpClientInfo& cameraInfo);
    std::vector<ConnectionInfo> ConvertAllCameraClients();
    
    // 状态管理
    CommunicationStatus DetermineOverallStatus();
    bool IsAnyClientConnected() const;
};

/**
 * @brief TCP服务器适配器工厂类
 */
class TcpServerAdapterFactory
{
public:
    // 使用现有的CameraTcpManager单例创建适配器
    static std::shared_ptr<TcpServerCommunicationAdapter> CreateAdapter();
    
    // 创建带有配置的适配器
    static std::shared_ptr<TcpServerCommunicationAdapter> CreateAdapterWithConfig(
        const std::unordered_map<std::string, std::string>& config);
        
    // 创建带有默认配置的适配器
    static std::shared_ptr<TcpServerCommunicationAdapter> CreateDefaultAdapter(
        int serverPort = 6001,
        int maxClients = 100,
        int heartbeatTimeout = 60);
};

