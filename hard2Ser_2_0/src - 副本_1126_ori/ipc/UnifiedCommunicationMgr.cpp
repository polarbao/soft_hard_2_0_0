#include "UnifiedCommunicationMgr.h"
#include "WebSocketCommunicationAdapter.h"
#include "HttpCommunicationAdapter.h"
#include "TcpServerCommunicationAdapter.h"
#include "global.h"
#include <algorithm>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <fstream>

UnifiedCommunicationMgr::UnifiedCommunicationMgr(QObject* parent)
    : QObject(parent)
    , m_queueEnabled(false)
    , m_maxQueueSize(10000)
    , m_totalMessagesSent(0)
    , m_totalMessagesReceived(0)
    , m_loadBalancingEnabled(false)
    , m_autoFailoverEnabled(true)
    , m_messageTimeout(30000)
    , m_maxRetries(3)
    , m_retryInterval(5000)
    , m_queueProcessTimer(new QTimer(this))
    , m_statisticsTimer(new QTimer(this))
    , m_healthCheckTimer(new QTimer(this))
{
    // 初始化定时器
    connect(m_queueProcessTimer, &QTimer::timeout, this, &UnifiedCommunicationMgr::OnProcessMessageQueue);
    connect(m_statisticsTimer, &QTimer::timeout, this, &UnifiedCommunicationMgr::OnUpdateStatistics);
    connect(m_healthCheckTimer, &QTimer::timeout, this, &UnifiedCommunicationMgr::OnHealthCheck);
    
    // 启动定时器
    m_queueProcessTimer->start(1000);    // 每秒处理一次消息队列
    m_statisticsTimer->start(5000);      // 每5秒更新一次统计
    m_healthCheckTimer->start(30000);    // 每30秒进行一次健康检查
    
    LOG_INFO("统一通信管理器初始化完成");
}

UnifiedCommunicationMgr::~UnifiedCommunicationMgr()
{
    StopAll();
    LOG_INFO("统一通信管理器已销毁");
}

bool UnifiedCommunicationMgr::RegisterAdapter(CommunicationType type, std::shared_ptr<ICommunicationAdapter> adapter)
{
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    if (!adapter) {
        LOG_INFO(QString("注册适配器失败：适配器为空，类型=%1").arg(static_cast<int>(type)));
        return false;
    }
    
    // 检查是否已存在该类型的适配器
    if (m_adapters.find(type) != m_adapters.end()) {
        LOG_INFO(QString("适配器类型已存在，将覆盖：类型=%1").arg(static_cast<int>(type)));
    }
    
    // 注册适配器
    m_adapters[type] = adapter;
    
    // 设置适配器回调
    adapter->SetMessageCallback([this, type](const std::string& sourceId, const std::string& data) {
        m_totalMessagesReceived++;
        if (m_globalMessageCallback) {
            m_globalMessageCallback(type, sourceId, data);
        }
        emit m_signals.SigMessageReceived(static_cast<int>(type), QString::fromStdString(sourceId), QString::fromStdString(data));
    });
    
    adapter->SetStatusCallback([this, type](CommunicationStatus status, const std::string& message) {
        if (m_globalStatusCallback) {
            m_globalStatusCallback(type, status, message);
        }
        emit m_signals.SigStatusChanged(static_cast<int>(type), static_cast<int>(status), QString::fromStdString(message));
    });
    
    adapter->SetErrorCallback([this, type](int errorCode, const std::string& errorMessage) {
        if (m_globalErrorCallback) {
            m_globalErrorCallback(type, errorCode, errorMessage);
        }
        emit m_signals.SigErrorOccurred(static_cast<int>(type), errorCode, QString::fromStdString(errorMessage));
    });
    
    LOG_INFO(QString("适配器注册成功：类型=%1").arg(static_cast<int>(type)));
    return true;
}

bool UnifiedCommunicationMgr::UnregisterAdapter(CommunicationType type)
{
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    auto it = m_adapters.find(type);
    if (it == m_adapters.end()) {
        return false;
    }
    
    // 停止适配器
    it->second->Stop();
    
    // 移除适配器
    m_adapters.erase(it);
    
    LOG_INFO(QString("适配器注销成功：类型=%1").arg(static_cast<int>(type)));
    return true;
}

std::shared_ptr<ICommunicationAdapter> UnifiedCommunicationMgr::GetAdapter(CommunicationType type)
{
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    auto it = m_adapters.find(type);
    if (it != m_adapters.end()) {
        return it->second;
    }
    
    return nullptr;
}

bool UnifiedCommunicationMgr::SendMessage(const UnifiedCommunicationMessage& message)
{
    // 如果启用了消息队列，将消息加入队列
    if (m_queueEnabled) {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        
        if (m_messageQueue.size() >= m_maxQueueSize) {
            LOG_INFO("消息队列已满，丢弃最早的消息");
            m_messageQueue.pop();
        }
        
        m_messageQueue.emplace(message);
        return true;
    }
    
    // 直接处理消息
    return ProcessSingleMessage(message);
}

bool UnifiedCommunicationMgr::ProcessSingleMessage(const UnifiedCommunicationMessage& message)
{
    std::shared_ptr<ICommunicationAdapter> adapter = GetAdapter(message.targetType);
    if (!adapter) {
        LOG_INFO(QString("找不到适配器：类型=%1").arg(static_cast<int>(message.targetType)));
        
        // 如果启用了自动故障转移，尝试其他适配器
        if (m_autoFailoverEnabled) {
            std::vector<CommunicationType> fallbackTypes;
            for (const auto& pair : m_adapters) {
                if (pair.first != message.targetType) {
                    fallbackTypes.push_back(pair.first);
                }
            }
            
            if (!fallbackTypes.empty()) {
                UnifiedCommunicationMessage fallbackMessage = message;
                return SendMessageWithFallback(fallbackMessage, fallbackTypes);
            }
        }
        
        return false;
    }
    
    bool success = adapter->SendMessage(message);
    if (success) {
        m_totalMessagesSent++;
    }
    
    return success;
}

bool UnifiedCommunicationMgr::SendMessageByType(CommunicationType type, const std::string& targetId, const std::string& data)
{
    UnifiedCommunicationMessage message;
    message.messageId = GenerateMessageId();
    message.targetType = type;
    message.targetId = targetId;
    message.payload = data;
    message.timestamp = GetCurrentTimestamp();
    
    return SendMessage(message);
}

bool UnifiedCommunicationMgr::BroadcastMessage(const std::string& data, CommunicationType type)
{
    std::shared_ptr<ICommunicationAdapter> adapter = GetAdapter(type);
    if (!adapter) {
        return false;
    }
    
    bool success = adapter->BroadcastMessage(data);
    if (success) {
        m_totalMessagesSent++;
    }
    
    return success;
}

bool UnifiedCommunicationMgr::SendMessageWithFallback(const UnifiedCommunicationMessage& message, const std::vector<CommunicationType>& fallbackTypes)
{
    // 首先尝试原始目标类型
    if (ProcessSingleMessage(message)) {
        return true;
    }
    
    // 尝试故障转移类型
    for (CommunicationType fallbackType : fallbackTypes) {
        UnifiedCommunicationMessage fallbackMessage = message;
        fallbackMessage.targetType = fallbackType;
        
        if (ProcessSingleMessage(fallbackMessage)) {
            LOG_INFO(QString("消息通过故障转移发送成功：原类型=%1，故障转移类型=%2")
                .arg(static_cast<int>(message.targetType))
                .arg(static_cast<int>(fallbackType)));
            return true;
        }
    }
    
    return false;
}

bool UnifiedCommunicationMgr::SendMessageSmart(const std::string& targetId, const std::string& data, MessagePriority priority)
{
    CommunicationType optimalType = GetOptimalCommunicationType(targetId);
    
    UnifiedCommunicationMessage message;
    message.messageId = GenerateMessageId();
    message.targetType = optimalType;
    message.targetId = targetId;
    message.priority = priority;
    message.payload = data;
    message.timestamp = GetCurrentTimestamp();
    
    return SendMessage(message);
}

CommunicationType UnifiedCommunicationMgr::GetOptimalCommunicationType(const std::string& targetId) const
{
    // 智能选择最佳通信类型的算法
    
    // 1. 检查目标是否可达
    for (const auto& pair : m_adapters) {
        if (IsTargetReachable(targetId, pair.first)) {
            // 2. 如果启用了负载均衡，选择负载最低的适配器
            if (m_loadBalancingEnabled) {
                return GetLeastLoadedAdapter();
            }
            
            return pair.first;
        }
    }
    
    // 3. 默认选择WebSocket
    return CommunicationType::WEBSOCKET;
}

bool UnifiedCommunicationMgr::StartAll()
{
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    bool allStarted = true;
    
    for (const auto& pair : m_adapters) {
        if (!pair.second->Start()) {
            LOG_INFO(QString("启动适配器失败：类型=%1").arg(static_cast<int>(pair.first)));
            allStarted = false;
        } else {
            LOG_INFO(QString("启动适配器成功：类型=%1").arg(static_cast<int>(pair.first)));
        }
    }
    
    return allStarted;
}

void UnifiedCommunicationMgr::StopAll()
{
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    for (const auto& pair : m_adapters) {
        pair.second->Stop();
        LOG_INFO(QString("停止适配器：类型=%1").arg(static_cast<int>(pair.first)));
    }
}

bool UnifiedCommunicationMgr::IsAnyConnected() const
{
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    for (const auto& pair : m_adapters) {
        if (pair.second->IsConnected()) {
            return true;
        }
    }
    
    return false;
}

std::vector<ConnectionInfo> UnifiedCommunicationMgr::GetAllConnections() const
{
    std::vector<ConnectionInfo> allConnections;
    
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    for (const auto& pair : m_adapters) {
        std::vector<ConnectionInfo> adapterConnections = pair.second->GetConnections();
        allConnections.insert(allConnections.end(), adapterConnections.begin(), adapterConnections.end());
    }
    
    return allConnections;
}

CommunicationStatus UnifiedCommunicationMgr::GetOverallStatus() const
{
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    if (m_adapters.empty()) {
        return CommunicationStatus::DISCONNECTED;
    }
    
    bool hasConnected = false;
    bool hasConnecting = false;
    bool hasError = false;
    
    for (const auto& pair : m_adapters) {
        CommunicationStatus status = pair.second->GetStatus();
        
        switch (status) {
        case CommunicationStatus::CONNECTED:
            hasConnected = true;
            break;
        case CommunicationStatus::CONNECTING:
        case CommunicationStatus::RECONNECTING:
            hasConnecting = true;
            break;
        case CommunicationStatus::ERROR:
            hasError = true;
            break;
        }
    }
    
    if (hasConnected) {
        return CommunicationStatus::CONNECTED;
    } else if (hasConnecting) {
        return CommunicationStatus::CONNECTING;
    } else if (hasError) {
        return CommunicationStatus::ERROR;
    } else {
        return CommunicationStatus::DISCONNECTED;
    }
}

int UnifiedCommunicationMgr::GetTotalConnections() const
{
    return static_cast<int>(GetAllConnections().size());
}

int UnifiedCommunicationMgr::GetActiveConnections() const
{
    std::vector<ConnectionInfo> allConnections = GetAllConnections();
    
    int activeCount = 0;
    for (const auto& conn : allConnections) {
        if (conn.status == CommunicationStatus::CONNECTED) {
            activeCount++;
        }
    }
    
    return activeCount;
}

long long UnifiedCommunicationMgr::GetTotalMessagesSent() const
{
    return m_totalMessagesSent.load();
}

long long UnifiedCommunicationMgr::GetTotalMessagesReceived() const
{
    return m_totalMessagesReceived.load();
}

void UnifiedCommunicationMgr::SetGlobalConfiguration(const std::string& key, const std::string& value)
{
    std::lock_guard<std::mutex> lock(m_configMutex);
    m_globalConfig[key] = value;
}

std::string UnifiedCommunicationMgr::GetGlobalConfiguration(const std::string& key) const
{
    std::lock_guard<std::mutex> lock(m_configMutex);
    
    auto it = m_globalConfig.find(key);
    if (it != m_globalConfig.end()) {
        return it->second;
    }
    
    return "";
}

void UnifiedCommunicationMgr::LoadConfiguration(const std::string& configFile)
{
    // TODO: 实现配置文件加载
    LOG_INFO(QString("加载配置文件: %1").arg(configFile.c_str()));
}

void UnifiedCommunicationMgr::SaveConfiguration(const std::string& configFile)
{
    // TODO: 实现配置文件保存
    LOG_INFO(QString("保存配置文件: %1").arg(configFile.c_str()));
}

void UnifiedCommunicationMgr::SetGlobalMessageCallback(std::function<void(CommunicationType, const std::string&, const std::string&)> callback)
{
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_globalMessageCallback = callback;
}

void UnifiedCommunicationMgr::SetGlobalStatusCallback(std::function<void(CommunicationType, CommunicationStatus, const std::string&)> callback)
{
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_globalStatusCallback = callback;
}

void UnifiedCommunicationMgr::SetGlobalErrorCallback(std::function<void(CommunicationType, int, const std::string&)> callback)
{
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_globalErrorCallback = callback;
}

void UnifiedCommunicationMgr::EnableMessageQueue(bool enable, size_t maxQueueSize)
{
    m_queueEnabled = enable;
    m_maxQueueSize = maxQueueSize;
    
    LOG_INFO(QString("消息队列%1，最大大小: %2")
        .arg(enable ? "已启用" : "已禁用")
        .arg(maxQueueSize));
}

void UnifiedCommunicationMgr::EnableLoadBalancing(bool enable)
{
    m_loadBalancingEnabled = enable;
    LOG_INFO(QString("负载均衡%1").arg(enable ? "已启用" : "已禁用"));
}

void UnifiedCommunicationMgr::EnableAutoFailover(bool enable)
{
    m_autoFailoverEnabled = enable;
    LOG_INFO(QString("自动故障转移%1").arg(enable ? "已启用" : "已禁用"));
}

void UnifiedCommunicationMgr::SetMessageTimeout(int timeoutMs)
{
    m_messageTimeout = timeoutMs;
}

void UnifiedCommunicationMgr::SetRetryPolicy(int maxRetries, int retryIntervalMs)
{
    m_maxRetries = maxRetries;
    m_retryInterval = retryIntervalMs;
}

void UnifiedCommunicationMgr::OnProcessMessageQueue()
{
    if (!m_queueEnabled) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(m_queueMutex);
    
    int processedCount = 0;
    const int maxProcessPerCycle = 100; // 每次最多处理100条消息
    
    while (!m_messageQueue.empty() && processedCount < maxProcessPerCycle) {
        MessageQueueItem item = m_messageQueue.front();
        m_messageQueue.pop();
        
        // 检查消息是否超时
        long long currentTime = GetCurrentTimestamp();
        if ((currentTime - item.queueTime) > m_messageTimeout) {
            LOG_INFO("丢弃超时消息");
            processedCount++;
            continue;
        }
        
        // 处理消息
        if (!ProcessSingleMessage(item.message)) {
            // 如果处理失败且没有超过重试次数，重新加入队列
            if (item.message.retryCount < m_maxRetries) {
                UnifiedCommunicationMessage retryMessage = item.message;
                retryMessage.retryCount++;
                m_messageQueue.emplace(retryMessage);
            }
        }
        
        processedCount++;
    }
    
    if (processedCount > 0) {
        LOG_INFO(QString("处理消息队列：%1条，剩余：%2条")
            .arg(processedCount).arg(m_messageQueue.size()));
    }
}

void UnifiedCommunicationMgr::OnUpdateStatistics()
{
    UpdateStatistics();
}

void UnifiedCommunicationMgr::OnHealthCheck()
{
    PerformHealthCheck();
}

std::string UnifiedCommunicationMgr::GenerateMessageId()
{
    static std::atomic<int> counter(0);
    return "UNIFIED_MSG_" + std::to_string(++counter) + "_" + std::to_string(GetCurrentTimestamp());
}

long long UnifiedCommunicationMgr::GetCurrentTimestamp()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

void UnifiedCommunicationMgr::UpdateStatistics()
{
    int totalConnections = GetTotalConnections();
    int activeConnections = GetActiveConnections();
    long long messagesSent = GetTotalMessagesSent();
    long long messagesReceived = GetTotalMessagesReceived();
    
    emit m_signals.SigStatisticsUpdated(totalConnections, activeConnections, messagesSent, messagesReceived);
}

bool UnifiedCommunicationMgr::IsTargetReachable(const std::string& targetId, CommunicationType type) const
{
    std::shared_ptr<ICommunicationAdapter> adapter = const_cast<UnifiedCommunicationMgr*>(this)->GetAdapter(type);
    if (!adapter) {
        return false;
    }
    
    // 检查适配器是否连接且目标可达
    if (!adapter->IsConnected()) {
        return false;
    }
    
    // 尝试查找目标连接
    ConnectionInfo connInfo = adapter->GetConnectionById(targetId);
    return !connInfo.connectionId.empty() && connInfo.status == CommunicationStatus::CONNECTED;
}

CommunicationType UnifiedCommunicationMgr::GetLeastLoadedAdapter() const
{
    CommunicationType leastLoaded = CommunicationType::WEBSOCKET;
    int minLoad = INT_MAX;
    
    for (const auto& pair : m_adapters) {
        int load = GetAdapterLoad(pair.first);
        if (load < minLoad) {
            minLoad = load;
            leastLoaded = pair.first;
        }
    }
    
    return leastLoaded;
}

int UnifiedCommunicationMgr::GetAdapterLoad(CommunicationType type) const
{
    std::shared_ptr<ICommunicationAdapter> adapter = const_cast<UnifiedCommunicationMgr*>(this)->GetAdapter(type);
    if (!adapter) {
        return INT_MAX;
    }
    
    // 简单的负载计算：连接数
    return static_cast<int>(adapter->GetConnections().size());
}

bool UnifiedCommunicationMgr::IsAdapterHealthy(CommunicationType type) const
{
    std::shared_ptr<ICommunicationAdapter> adapter = const_cast<UnifiedCommunicationMgr*>(this)->GetAdapter(type);
    if (!adapter) {
        return false;
    }
    
    return adapter->GetStatus() == CommunicationStatus::CONNECTED;
}

void UnifiedCommunicationMgr::PerformHealthCheck()
{
    std::lock_guard<std::mutex> lock(m_adaptersMutex);
    
    for (const auto& pair : m_adapters) {
        bool healthy = IsAdapterHealthy(pair.first);
        if (!healthy) {
            LOG_INFO(QString("适配器健康检查失败：类型=%1").arg(static_cast<int>(pair.first)));
            // 可以在这里触发重连或其他恢复机制
        }
    }
}

#include "UnifiedCommunicationMgr.moc"

