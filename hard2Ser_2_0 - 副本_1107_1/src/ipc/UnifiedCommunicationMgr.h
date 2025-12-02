#pragma once

#include "IUnifiedCommunicationMgr.h"
#include <unordered_map>
#include <queue>
#include <mutex>
#include <atomic>
#include <memory>
#include <QObject>
#include <QTimer>

/**
 * @brief 消息队列项
 */
struct MessageQueueItem
{
    UnifiedCommunicationMessage message;
    long long queueTime;
    
    MessageQueueItem(const UnifiedCommunicationMessage& msg)
        : message(msg)
    {
        queueTime = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }
};

/**
 * @brief 统一通信管理器信号类
 */
class UnifiedCommunicationMgrSignals : public QObject
{
    Q_OBJECT

signals:
    // 全局通信事件信号
    void SigMessageReceived(int commType, const QString& sourceId, const QString& data);
    void SigStatusChanged(int commType, int status, const QString& message);
    void SigErrorOccurred(int commType, int errorCode, const QString& errorMessage);
    void SigConnectionEstablished(int commType, const QString& connectionId);
    void SigConnectionLost(int commType, const QString& connectionId);
    
    // 统计信息信号
    void SigStatisticsUpdated(int totalConnections, int activeConnections, long long messagesSent, long long messagesReceived);
};

/**
 * @brief 统一通信管理器实现类
 */
class UnifiedCommunicationMgr : public IUnifiedCommunicationMgr, public QObject
{
    Q_OBJECT

public:
    explicit UnifiedCommunicationMgr(QObject* parent = nullptr);
    ~UnifiedCommunicationMgr() override;

    // 适配器管理
    bool RegisterAdapter(CommunicationType type, std::shared_ptr<ICommunicationAdapter> adapter) override;
    bool UnregisterAdapter(CommunicationType type) override;
    std::shared_ptr<ICommunicationAdapter> GetAdapter(CommunicationType type) override;

    // 统一消息发送
    bool SendMessage(const UnifiedCommunicationMessage& message) override;
    bool SendMessageByType(CommunicationType type, const std::string& targetId, const std::string& data) override;
    bool BroadcastMessage(const std::string& data, CommunicationType type = CommunicationType::WEBSOCKET) override;
    bool SendMessageWithFallback(const UnifiedCommunicationMessage& message, const std::vector<CommunicationType>& fallbackTypes) override;

    // 智能路由
    bool SendMessageSmart(const std::string& targetId, const std::string& data, MessagePriority priority = MessagePriority::NORMAL) override;
    CommunicationType GetOptimalCommunicationType(const std::string& targetId) const override;

    // 状态管理
    bool StartAll() override;
    void StopAll() override;
    bool IsAnyConnected() const override;
    std::vector<ConnectionInfo> GetAllConnections() const override;
    CommunicationStatus GetOverallStatus() const override;

    // 监控和统计
    int GetTotalConnections() const override;
    int GetActiveConnections() const override;
    long long GetTotalMessagesSent() const override;
    long long GetTotalMessagesReceived() const override;

    // 配置管理
    void SetGlobalConfiguration(const std::string& key, const std::string& value) override;
    std::string GetGlobalConfiguration(const std::string& key) const override;
    void LoadConfiguration(const std::string& configFile) override;
    void SaveConfiguration(const std::string& configFile) override;

    // 回调管理
    void SetGlobalMessageCallback(std::function<void(CommunicationType, const std::string&, const std::string&)> callback) override;
    void SetGlobalStatusCallback(std::function<void(CommunicationType, CommunicationStatus, const std::string&)> callback) override;
    void SetGlobalErrorCallback(std::function<void(CommunicationType, int, const std::string&)> callback) override;

    // 信号访问器
    UnifiedCommunicationMgrSignals* GetSignals() { return &m_signals; }
    
    // 高级功能
    void EnableMessageQueue(bool enable, size_t maxQueueSize = 10000);
    void EnableLoadBalancing(bool enable);
    void EnableAutoFailover(bool enable);
    void SetMessageTimeout(int timeoutMs);
    void SetRetryPolicy(int maxRetries, int retryIntervalMs);

private slots:
    // 内部定时器处理
    void OnProcessMessageQueue();
    void OnUpdateStatistics();
    void OnHealthCheck();

private:
    // 适配器管理
    std::unordered_map<CommunicationType, std::shared_ptr<ICommunicationAdapter>> m_adapters;
    mutable std::mutex m_adaptersMutex;

    // 消息队列
    std::queue<MessageQueueItem> m_messageQueue;
    mutable std::mutex m_queueMutex;
    std::atomic<bool> m_queueEnabled;
    std::atomic<size_t> m_maxQueueSize;
    
    // 全局配置
    std::unordered_map<std::string, std::string> m_globalConfig;
    mutable std::mutex m_configMutex;
    
    // 统计信息
    std::atomic<long long> m_totalMessagesSent;
    std::atomic<long long> m_totalMessagesReceived;
    
    // 功能开关
    std::atomic<bool> m_loadBalancingEnabled;
    std::atomic<bool> m_autoFailoverEnabled;
    std::atomic<int> m_messageTimeout;
    std::atomic<int> m_maxRetries;
    std::atomic<int> m_retryInterval;
    
    // 回调函数
    std::function<void(CommunicationType, const std::string&, const std::string&)> m_globalMessageCallback;
    std::function<void(CommunicationType, CommunicationStatus, const std::string&)> m_globalStatusCallback;
    std::function<void(CommunicationType, int, const std::string&)> m_globalErrorCallback;
    mutable std::mutex m_callbackMutex;
    
    // 定时器
    QTimer* m_queueProcessTimer;
    QTimer* m_statisticsTimer;
    QTimer* m_healthCheckTimer;
    
    // 信号对象
    UnifiedCommunicationMgrSignals m_signals;
    
    // 辅助方法
    std::string GenerateMessageId();
    long long GetCurrentTimestamp();
    bool ProcessSingleMessage(const UnifiedCommunicationMessage& message);
    void UpdateStatistics();
    void TriggerCallbacks(CommunicationType type, const std::string& event, const std::string& data);
    bool IsTargetReachable(const std::string& targetId, CommunicationType type) const;
    CommunicationType SelectBestAdapter(const std::string& targetId) const;
    void CleanupExpiredMessages();
    
    // 负载均衡
    CommunicationType GetLeastLoadedAdapter() const;
    int GetAdapterLoad(CommunicationType type) const;
    
    // 健康检查
    bool IsAdapterHealthy(CommunicationType type) const;
    void PerformHealthCheck();
};

