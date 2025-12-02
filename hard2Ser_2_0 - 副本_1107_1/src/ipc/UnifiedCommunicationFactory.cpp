#include "UnifiedCommunicationFactory.h"
#include "WSClientMgr.h"
#include "CameraTcpManager.h"
#include "global.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <fstream>

// 单例实例定义
std::unique_ptr<UnifiedCommunicationMgr> UnifiedCommunicationManagerInstance::s_instance = nullptr;
std::mutex UnifiedCommunicationManagerInstance::s_mutex;
bool UnifiedCommunicationManagerInstance::s_initialized = false;

std::unique_ptr<UnifiedCommunicationMgr> UnifiedCommunicationFactory::CreateStandardManager()
{
    CommunicationConfig config;
    return CreateCustomManager(config);
}

std::unique_ptr<UnifiedCommunicationMgr> UnifiedCommunicationFactory::CreateCustomManager(const CommunicationConfig& config)
{
    if (!ValidateConfig(config)) {
        LOG_INFO("通信配置验证失败");
        return nullptr;
    }
    
    auto manager = std::make_unique<UnifiedCommunicationMgr>();
    
    // 创建并注册WebSocket适配器
    auto wsAdapter = CreateWebSocketAdapter(config);
    if (wsAdapter) {
        manager->RegisterAdapter(CommunicationType::WEBSOCKET, wsAdapter);
    }
    
    // 创建并注册HTTP适配器
    auto httpAdapter = CreateHttpAdapter(config);
    if (httpAdapter) {
        manager->RegisterAdapter(CommunicationType::HTTP, httpAdapter);
    }
    
    // 创建并注册TCP服务器适配器
    auto tcpAdapter = CreateTcpServerAdapter(config);
    if (tcpAdapter) {
        manager->RegisterAdapter(CommunicationType::TCP_SERVER, tcpAdapter);
    }
    
    // 配置管理器全局设置
    ConfigureManager(manager.get(), config);
    
    LOG_INFO("统一通信管理器创建成功");
    return manager;
}

std::unique_ptr<UnifiedCommunicationMgr> UnifiedCommunicationFactory::CreateManagerWithAdapters(
    const std::vector<CommunicationType>& types,
    const CommunicationConfig& config)
{
    if (!ValidateConfig(config)) {
        LOG_INFO("通信配置验证失败");
        return nullptr;
    }
    
    auto manager = std::make_unique<UnifiedCommunicationMgr>();
    
    for (CommunicationType type : types) {
        switch (type) {
        case CommunicationType::WEBSOCKET:
            {
                auto wsAdapter = CreateWebSocketAdapter(config);
                if (wsAdapter) {
                    manager->RegisterAdapter(CommunicationType::WEBSOCKET, wsAdapter);
                }
            }
            break;
            
        case CommunicationType::HTTP:
            {
                auto httpAdapter = CreateHttpAdapter(config);
                if (httpAdapter) {
                    manager->RegisterAdapter(CommunicationType::HTTP, httpAdapter);
                }
            }
            break;
            
        case CommunicationType::TCP_SERVER:
            {
                auto tcpAdapter = CreateTcpServerAdapter(config);
                if (tcpAdapter) {
                    manager->RegisterAdapter(CommunicationType::TCP_SERVER, tcpAdapter);
                }
            }
            break;
        }
    }
    
    ConfigureManager(manager.get(), config);
    
    LOG_INFO(QString("统一通信管理器创建成功，适配器数量: %1").arg(types.size()));
    return manager;
}

std::unique_ptr<UnifiedCommunicationMgr> UnifiedCommunicationFactory::CreateScanBusinessManager()
{
    CommunicationConfig config;
    
    // 扫描业务优化配置
    config.enableMessageQueue = true;
    config.maxQueueSize = 5000;
    config.enableAutoFailover = true;
    config.enableLoadBalancing = false; // 扫描业务通常不需要负载均衡
    config.messageTimeout = 60000;      // 扫描任务可能需要更长时间
    config.maxRetries = 5;
    config.retryInterval = 3000;
    
    // TCP服务器配置（相机通信）
    config.tcpServerPort = 6001;
    config.tcpMaxClients = 50;
    config.tcpHeartbeatTimeout = 120;  // 相机设备心跳间隔较长
    
    std::vector<CommunicationType> types = {
        CommunicationType::WEBSOCKET,
        CommunicationType::HTTP,
        CommunicationType::TCP_SERVER
    };
    
    auto manager = CreateManagerWithAdapters(types, config);
    
    if (manager) {
        LOG_INFO("扫描业务专用通信管理器创建成功");
    }
    
    return manager;
}

std::shared_ptr<WebSocketCommunicationAdapter> UnifiedCommunicationFactory::CreateWebSocketAdapter(const CommunicationConfig& config)
{
    auto adapter = std::make_shared<WebSocketCommunicationAdapter>();
    
    // 配置WebSocket适配器
    adapter->SetConfiguration("server_url", config.wsServerUrl);
    adapter->SetConfiguration("port", std::to_string(config.wsPort));
    adapter->SetConfiguration("auto_reconnect", config.wsAutoReconnect ? "true" : "false");
    adapter->SetConfiguration("heartbeat_interval", std::to_string(config.wsHeartbeatInterval));
    
    // 设置现有的WSClientMgr实例（如果存在）
    // adapter->SetWSClientMgr(existingWSClientMgr);
    
    if (adapter->Initialize()) {
        LOG_INFO("WebSocket适配器创建成功");
        return adapter;
    } else {
        LOG_INFO("WebSocket适配器初始化失败");
        return nullptr;
    }
}

std::shared_ptr<HttpCommunicationAdapter> UnifiedCommunicationFactory::CreateHttpAdapter(const CommunicationConfig& config)
{
    auto adapter = std::make_shared<HttpCommunicationAdapter>();
    
    // 配置HTTP适配器
    adapter->SetConfiguration("base_url", config.httpBaseUrl);
    adapter->SetConfiguration("port", std::to_string(config.httpPort));
    adapter->SetConfiguration("timeout", std::to_string(config.httpTimeout));
    adapter->SetConfiguration("retry_count", std::to_string(config.httpRetryCount));
    
    if (adapter->Initialize()) {
        LOG_INFO("HTTP适配器创建成功");
        return adapter;
    } else {
        LOG_INFO("HTTP适配器初始化失败");
        return nullptr;
    }
}

std::shared_ptr<TcpServerCommunicationAdapter> UnifiedCommunicationFactory::CreateTcpServerAdapter(const CommunicationConfig& config)
{
    auto adapter = std::make_shared<TcpServerCommunicationAdapter>();
    
    // 配置TCP服务器适配器
    adapter->SetConfiguration("server_port", std::to_string(config.tcpServerPort));
    adapter->SetConfiguration("max_clients", std::to_string(config.tcpMaxClients));
    adapter->SetConfiguration("heartbeat_timeout", std::to_string(config.tcpHeartbeatTimeout));
    
    // 使用现有的CameraTcpManager单例
    adapter->SetCameraTcpManager(&CameraTcpManager::GetInstance());
    
    if (adapter->Initialize()) {
        LOG_INFO("TCP服务器适配器创建成功");
        return adapter;
    } else {
        LOG_INFO("TCP服务器适配器初始化失败");
        return nullptr;
    }
}

void UnifiedCommunicationFactory::ConfigureManager(UnifiedCommunicationMgr* manager, const CommunicationConfig& config)
{
    if (!manager) {
        return;
    }
    
    // 配置消息队列
    manager->EnableMessageQueue(config.enableMessageQueue, config.maxQueueSize);
    
    // 配置负载均衡
    manager->EnableLoadBalancing(config.enableLoadBalancing);
    
    // 配置自动故障转移
    manager->EnableAutoFailover(config.enableAutoFailover);
    
    // 配置消息超时和重试策略
    manager->SetMessageTimeout(config.messageTimeout);
    manager->SetRetryPolicy(config.maxRetries, config.retryInterval);
    
    // 设置全局配置
    manager->SetGlobalConfiguration("message_timeout", std::to_string(config.messageTimeout));
    manager->SetGlobalConfiguration("max_retries", std::to_string(config.maxRetries));
    manager->SetGlobalConfiguration("retry_interval", std::to_string(config.retryInterval));
    
    LOG_INFO("统一通信管理器配置完成");
}

bool UnifiedCommunicationFactory::ValidateConfig(const CommunicationConfig& config)
{
    // 验证端口范围
    if (config.wsPort <= 0 || config.wsPort > 65535) {
        LOG_INFO(QString("WebSocket端口无效: %1").arg(config.wsPort));
        return false;
    }
    
    if (config.httpPort <= 0 || config.httpPort > 65535) {
        LOG_INFO(QString("HTTP端口无效: %1").arg(config.httpPort));
        return false;
    }
    
    if (config.tcpServerPort <= 0 || config.tcpServerPort > 65535) {
        LOG_INFO(QString("TCP服务器端口无效: %1").arg(config.tcpServerPort));
        return false;
    }
    
    // 验证超时值
    if (config.httpTimeout <= 0) {
        LOG_INFO(QString("HTTP超时无效: %1").arg(config.httpTimeout));
        return false;
    }
    
    if (config.messageTimeout <= 0) {
        LOG_INFO(QString("消息超时无效: %1").arg(config.messageTimeout));
        return false;
    }
    
    // 验证队列大小
    if (config.maxQueueSize == 0) {
        LOG_INFO("消息队列大小不能为0");
        return false;
    }
    
    return true;
}

// 单例管理器实现
UnifiedCommunicationMgr& UnifiedCommunicationManagerInstance::GetInstance()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    
    if (!s_instance) {
        LOG_INFO("统一通信管理器实例未初始化，使用默认配置创建");
        Initialize();
    }
    
    return *s_instance;
}

bool UnifiedCommunicationManagerInstance::Initialize(const CommunicationConfig& config)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    
    if (s_initialized) {
        LOG_INFO("统一通信管理器已初始化");
        return true;
    }
    
    s_instance = UnifiedCommunicationFactory::CreateCustomManager(config);
    if (s_instance) {
        s_initialized = true;
        LOG_INFO("统一通信管理器单例初始化成功");
        return true;
    } else {
        LOG_INFO("统一通信管理器单例初始化失败");
        return false;
    }
}

bool UnifiedCommunicationManagerInstance::InitializeScanBusiness()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    
    if (s_initialized) {
        LOG_INFO("统一通信管理器已初始化");
        return true;
    }
    
    s_instance = UnifiedCommunicationFactory::CreateScanBusinessManager();
    if (s_instance) {
        s_initialized = true;
        LOG_INFO("扫描业务专用通信管理器单例初始化成功");
        return true;
    } else {
        LOG_INFO("扫描业务专用通信管理器单例初始化失败");
        return false;
    }
}

void UnifiedCommunicationManagerInstance::Destroy()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    
    if (s_instance) {
        s_instance->StopAll();
        s_instance.reset();
        s_initialized = false;
        LOG_INFO("统一通信管理器单例已销毁");
    }
}

bool UnifiedCommunicationManagerInstance::IsInitialized()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_initialized;
}

// 通信助手实现
UnifiedCommunicationMgr* CommunicationHelper::GetManager()
{
    if (!UnifiedCommunicationManagerInstance::IsInitialized()) {
        LOG_INFO("通信管理器未初始化，尝试自动初始化");
        UnifiedCommunicationManagerInstance::InitializeScanBusiness();
    }
    
    return &UnifiedCommunicationManagerInstance::GetInstance();
}

bool CommunicationHelper::SendScanTask(const std::string& deviceId, const std::string& taskData)
{
    auto* manager = GetManager();
    if (!manager) {
        return false;
    }
    
    return manager->SendMessageSmart(deviceId, taskData, MessagePriority::HIGH);
}

bool CommunicationHelper::SendDeviceStatusUpdate(const std::string& deviceId, const std::string& status)
{
    auto* manager = GetManager();
    if (!manager) {
        return false;
    }
    
    return manager->SendMessageByType(CommunicationType::WEBSOCKET, deviceId, status);
}

bool CommunicationHelper::BroadcastSystemMessage(const std::string& message)
{
    auto* manager = GetManager();
    if (!manager) {
        return false;
    }
    
    return manager->BroadcastMessage(message, CommunicationType::WEBSOCKET);
}

bool CommunicationHelper::SendHttpRequest(const std::string& endpoint, const std::string& data)
{
    auto* manager = GetManager();
    if (!manager) {
        return false;
    }
    
    return manager->SendMessageByType(CommunicationType::HTTP, endpoint, data);
}

bool CommunicationHelper::SendWebSocketMessage(const std::string& messageType, const std::string& data)
{
    auto* manager = GetManager();
    if (!manager) {
        return false;
    }
    
    return manager->SendMessageByType(CommunicationType::WEBSOCKET, messageType, data);
}

bool CommunicationHelper::SendTcpMessageToCamera(const std::string& deviceId, const std::string& jsonMessage)
{
    auto* manager = GetManager();
    if (!manager) {
        return false;
    }
    
    return manager->SendMessageByType(CommunicationType::TCP_SERVER, deviceId, jsonMessage);
}

bool CommunicationHelper::SendMessageSmart(const std::string& targetId, const std::string& data, MessagePriority priority)
{
    auto* manager = GetManager();
    if (!manager) {
        return false;
    }
    
    return manager->SendMessageSmart(targetId, data, priority);
}

std::string CommunicationHelper::GetCommunicationStatusSummary()
{
    auto* manager = GetManager();
    if (!manager) {
        return "通信管理器未初始化";
    }
    
    CommunicationStatus status = manager->GetOverallStatus();
    int totalConnections = manager->GetTotalConnections();
    int activeConnections = manager->GetActiveConnections();
    
    std::string statusStr;
    switch (status) {
    case CommunicationStatus::CONNECTED:
        statusStr = "已连接";
        break;
    case CommunicationStatus::CONNECTING:
        statusStr = "连接中";
        break;
    case CommunicationStatus::DISCONNECTED:
        statusStr = "已断开";
        break;
    case CommunicationStatus::ERROR:
        statusStr = "错误状态";
        break;
    default:
        statusStr = "未知状态";
        break;
    }
    
    return QString("状态: %1, 总连接数: %2, 活跃连接数: %3")
        .arg(statusStr.c_str())
        .arg(totalConnections)
        .arg(activeConnections)
        .toStdString();
}

std::string CommunicationHelper::GetConnectionStatistics()
{
    auto* manager = GetManager();
    if (!manager) {
        return "通信管理器未初始化";
    }
    
    long long messagesSent = manager->GetTotalMessagesSent();
    long long messagesReceived = manager->GetTotalMessagesReceived();
    
    return QString("已发送消息: %1, 已接收消息: %2")
        .arg(messagesSent)
        .arg(messagesReceived)
        .toStdString();
}

