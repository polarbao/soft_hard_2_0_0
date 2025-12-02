#pragma once

#include "MessageDefine.h"
#include <memory>
#include <functional>
#include <string>
#include <vector>
#include <QObject>

/**
 * @brief 通信类型枚举
 */
enum class CommunicationType : int
{
    WEBSOCKET = 0,      // WebSocket连接
    HTTP = 1,           // HTTP连接
    TCP_SERVER = 2      // TCP服务器
};

/**
 * @brief 通信状态枚举
 */
enum class CommunicationStatus : int
{
    DISCONNECTED = 0,   // 断开
    CONNECTING = 1,     // 连接中
    CONNECTED = 2,      // 已连接
    RECONNECTING = 3,   // 重连中
    ERROR = 4           // 错误状态
};

/**
 * @brief 消息优先级枚举
 */
enum class MessagePriority : int
{
    LOW = 0,            // 低优先级
    NORMAL = 1,         // 普通优先级
    HIGH = 2,           // 高优先级
    CRITICAL = 3        // 关键优先级
};

/**
 * @brief 统一消息结构
 */
struct UnifiedCommunicationMessage
{
    std::string messageId;          // 消息ID
    CommunicationType targetType;   // 目标通信类型
    std::string targetId;           // 目标ID（设备ID或连接ID）
    MessagePriority priority;       // 消息优先级
    std::string messageType;        // 消息类型
    std::string payload;            // 消息内容
    long long timestamp;            // 时间戳
    int retryCount;                 // 重试次数
    
    UnifiedCommunicationMessage()
        : targetType(CommunicationType::WEBSOCKET)
        , priority(MessagePriority::NORMAL)
        , timestamp(0)
        , retryCount(0) {}
};

/**
 * @brief 连接信息结构
 */
struct ConnectionInfo
{
    CommunicationType type;         // 连接类型
    std::string connectionId;       // 连接ID
    CommunicationStatus status;     // 连接状态
    std::string endpoint;           // 连接端点信息
    long long lastActivity;         // 最后活动时间
    int messagesSent;               // 已发送消息数
    int messagesReceived;           // 已接收消息数
    
    ConnectionInfo()
        : type(CommunicationType::WEBSOCKET)
        , status(CommunicationStatus::DISCONNECTED)
        , lastActivity(0)
        , messagesSent(0)
        , messagesReceived(0) {}
};

/**
 * @brief 通信适配器接口
 */
class ICommunicationAdapter
{
public:
    virtual ~ICommunicationAdapter() = default;
    
    // 基本操作
    virtual bool Initialize() = 0;
    virtual bool Start() = 0;
    virtual void Stop() = 0;
    virtual bool IsConnected() const = 0;
    
    // 消息发送
    virtual bool SendMessage(const UnifiedCommunicationMessage& message) = 0;
    virtual bool SendMessageToTarget(const std::string& targetId, const std::string& data) = 0;
    virtual bool BroadcastMessage(const std::string& data) = 0;
    
    // 状态查询
    virtual CommunicationStatus GetStatus() const = 0;
    virtual std::vector<ConnectionInfo> GetConnections() const = 0;
    virtual ConnectionInfo GetConnectionById(const std::string& connectionId) const = 0;
    
    // 配置管理
    virtual void SetConfiguration(const std::string& key, const std::string& value) = 0;
    virtual std::string GetConfiguration(const std::string& key) const = 0;
    
    // 回调设置
    virtual void SetMessageCallback(std::function<void(const std::string&, const std::string&)> callback) = 0;
    virtual void SetStatusCallback(std::function<void(CommunicationStatus, const std::string&)> callback) = 0;
    virtual void SetErrorCallback(std::function<void(int, const std::string&)> callback) = 0;
};

/**
 * @brief 统一通信管理器接口
 */
class IUnifiedCommunicationMgr
{
public:
    virtual ~IUnifiedCommunicationMgr() = default;
    
    // 适配器管理
    virtual bool RegisterAdapter(CommunicationType type, std::shared_ptr<ICommunicationAdapter> adapter) = 0;
    virtual bool UnregisterAdapter(CommunicationType type) = 0;
    virtual std::shared_ptr<ICommunicationAdapter> GetAdapter(CommunicationType type) = 0;
    
    // 统一消息发送
    virtual bool SendMessage(const UnifiedCommunicationMessage& message) = 0;
    virtual bool SendMessageByType(CommunicationType type, const std::string& targetId, const std::string& data) = 0;
    virtual bool BroadcastMessage(const std::string& data, CommunicationType type = CommunicationType::WEBSOCKET) = 0;
    virtual bool SendMessageWithFallback(const UnifiedCommunicationMessage& message, const std::vector<CommunicationType>& fallbackTypes) = 0;
    
    // 智能路由
    virtual bool SendMessageSmart(const std::string& targetId, const std::string& data, MessagePriority priority = MessagePriority::NORMAL) = 0;
    virtual CommunicationType GetOptimalCommunicationType(const std::string& targetId) const = 0;
    
    // 状态管理
    virtual bool StartAll() = 0;
    virtual void StopAll() = 0;
    virtual bool IsAnyConnected() const = 0;
    virtual std::vector<ConnectionInfo> GetAllConnections() const = 0;
    virtual CommunicationStatus GetOverallStatus() const = 0;
    
    // 监控和统计
    virtual int GetTotalConnections() const = 0;
    virtual int GetActiveConnections() const = 0;
    virtual long long GetTotalMessagesSent() const = 0;
    virtual long long GetTotalMessagesReceived() const = 0;
    
    // 配置管理
    virtual void SetGlobalConfiguration(const std::string& key, const std::string& value) = 0;
    virtual std::string GetGlobalConfiguration(const std::string& key) const = 0;
    virtual void LoadConfiguration(const std::string& configFile) = 0;
    virtual void SaveConfiguration(const std::string& configFile) = 0;
    
    // 回调管理
    virtual void SetGlobalMessageCallback(std::function<void(CommunicationType, const std::string&, const std::string&)> callback) = 0;
    virtual void SetGlobalStatusCallback(std::function<void(CommunicationType, CommunicationStatus, const std::string&)> callback) = 0;
    virtual void SetGlobalErrorCallback(std::function<void(CommunicationType, int, const std::string&)> callback) = 0;
};

