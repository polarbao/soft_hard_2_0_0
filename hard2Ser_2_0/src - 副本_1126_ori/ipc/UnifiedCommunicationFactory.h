#pragma once

#include "UnifiedCommunicationMgr.h"
#include "WebSocketCommunicationAdapter.h"
#include "HttpCommunicationAdapter.h"
#include "TcpServerCommunicationAdapter.h"
#include <memory>
#include <unordered_map>

/**
 * @brief 通信配置结构
 */
struct CommunicationConfig
{
    // WebSocket配置
    std::string wsServerUrl;
    int wsPort;
    bool wsAutoReconnect;
    int wsHeartbeatInterval;
    
    // HTTP配置
    std::string httpBaseUrl;
    int httpPort;
    int httpTimeout;
    int httpRetryCount;
    
    // TCP服务器配置
    int tcpServerPort;
    int tcpMaxClients;
    int tcpHeartbeatTimeout;
    
    // 全局配置
    bool enableMessageQueue;
    size_t maxQueueSize;
    bool enableLoadBalancing;
    bool enableAutoFailover;
    int messageTimeout;
    int maxRetries;
    int retryInterval;
    
    // 默认配置
    CommunicationConfig()
        : wsServerUrl("ws://localhost:8080")
        , wsPort(8080)
        , wsAutoReconnect(true)
        , wsHeartbeatInterval(30)
        , httpBaseUrl("http://localhost:8080")
        , httpPort(8080)
        , httpTimeout(30000)
        , httpRetryCount(3)
        , tcpServerPort(6001)
        , tcpMaxClients(100)
        , tcpHeartbeatTimeout(60)
        , enableMessageQueue(true)
        , maxQueueSize(10000)
        , enableLoadBalancing(false)
        , enableAutoFailover(true)
        , messageTimeout(30000)
        , maxRetries(3)
        , retryInterval(5000)
    {}
};

/**
 * @brief 统一通信工厂类
 * @brief 负责创建和配置统一通信管理器及其适配器
 */
class UnifiedCommunicationFactory
{
public:
    /**
     * @brief 创建标准配置的统一通信管理器
     * @return 统一通信管理器实例
     */
    static std::unique_ptr<UnifiedCommunicationMgr> CreateStandardManager();
    
    /**
     * @brief 创建自定义配置的统一通信管理器
     * @param config 通信配置
     * @return 统一通信管理器实例
     */
    static std::unique_ptr<UnifiedCommunicationMgr> CreateCustomManager(const CommunicationConfig& config);
    
    /**
     * @brief 创建仅包含指定适配器的管理器
     * @param types 要包含的适配器类型
     * @param config 通信配置
     * @return 统一通信管理器实例
     */
    static std::unique_ptr<UnifiedCommunicationMgr> CreateManagerWithAdapters(
        const std::vector<CommunicationType>& types,
        const CommunicationConfig& config = CommunicationConfig());
    
    /**
     * @brief 创建扫描业务专用管理器
     * @brief 包含WebSocket、HTTP和TCP服务器适配器，针对扫描业务优化
     * @return 扫描业务专用管理器
     */
    static std::unique_ptr<UnifiedCommunicationMgr> CreateScanBusinessManager();
    
    /**
     * @brief 从配置文件创建管理器
     * @param configFilePath 配置文件路径
     * @return 统一通信管理器实例
     */
    static std::unique_ptr<UnifiedCommunicationMgr> CreateFromConfigFile(const std::string& configFilePath);

private:
    /**
     * @brief 创建WebSocket适配器
     */
    static std::shared_ptr<WebSocketCommunicationAdapter> CreateWebSocketAdapter(const CommunicationConfig& config);
    
    /**
     * @brief 创建HTTP适配器
     */
    static std::shared_ptr<HttpCommunicationAdapter> CreateHttpAdapter(const CommunicationConfig& config);
    
    /**
     * @brief 创建TCP服务器适配器
     */
    static std::shared_ptr<TcpServerCommunicationAdapter> CreateTcpServerAdapter(const CommunicationConfig& config);
    
    /**
     * @brief 配置管理器全局设置
     */
    static void ConfigureManager(UnifiedCommunicationMgr* manager, const CommunicationConfig& config);
    
    /**
     * @brief 从配置文件加载配置
     */
    static CommunicationConfig LoadConfigFromFile(const std::string& configFilePath);
    
    /**
     * @brief 验证配置有效性
     */
    static bool ValidateConfig(const CommunicationConfig& config);
};

/**
 * @brief 单例通信管理器
 * @brief 提供全局访问的统一通信管理器实例
 */
class UnifiedCommunicationManagerInstance
{
public:
    /**
     * @brief 获取单例实例
     */
    static UnifiedCommunicationMgr& GetInstance();
    
    /**
     * @brief 初始化单例实例
     * @param config 通信配置
     */
    static bool Initialize(const CommunicationConfig& config = CommunicationConfig());
    
    /**
     * @brief 初始化扫描业务专用实例
     */
    static bool InitializeScanBusiness();
    
    /**
     * @brief 销毁单例实例
     */
    static void Destroy();
    
    /**
     * @brief 检查是否已初始化
     */
    static bool IsInitialized();

private:
    static std::unique_ptr<UnifiedCommunicationMgr> s_instance;
    static std::mutex s_mutex;
    static bool s_initialized;
};

/**
 * @brief 通信管理器助手类
 * @brief 提供便捷的通信操作方法
 */
class CommunicationHelper
{
public:
    /**
     * @brief 发送扫描任务消息
     */
    static bool SendScanTask(const std::string& deviceId, const std::string& taskData);
    
    /**
     * @brief 发送设备状态更新
     */
    static bool SendDeviceStatusUpdate(const std::string& deviceId, const std::string& status);
    
    /**
     * @brief 广播系统消息
     */
    static bool BroadcastSystemMessage(const std::string& message);
    
    /**
     * @brief 发送HTTP请求
     */
    static bool SendHttpRequest(const std::string& endpoint, const std::string& data);
    
    /**
     * @brief 发送WebSocket消息
     */
    static bool SendWebSocketMessage(const std::string& messageType, const std::string& data);
    
    /**
     * @brief 发送TCP消息到相机
     */
    static bool SendTcpMessageToCamera(const std::string& deviceId, const std::string& jsonMessage);
    
    /**
     * @brief 智能发送消息（自动选择最佳通信方式）
     */
    static bool SendMessageSmart(const std::string& targetId, const std::string& data, 
                                MessagePriority priority = MessagePriority::NORMAL);
    
    /**
     * @brief 获取通信状态摘要
     */
    static std::string GetCommunicationStatusSummary();
    
    /**
     * @brief 获取连接统计信息
     */
    static std::string GetConnectionStatistics();

private:
    static UnifiedCommunicationMgr* GetManager();
};

