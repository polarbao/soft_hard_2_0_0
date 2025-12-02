#pragma once

#include "IUnifiedCommunicationMgr.h"
#include "HttpClientWrapper.h"
#include <memory>
#include <mutex>
#include <unordered_map>
#include <QObject>

/**
 * @brief HTTP通信适配器
 * @brief 将现有的HttpClientWrapper包装为统一通信接口
 */
class HttpCommunicationAdapter : public ICommunicationAdapter, public QObject
{
    Q_OBJECT

public:
    explicit HttpCommunicationAdapter(QObject* parent = nullptr);
    ~HttpCommunicationAdapter() override;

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

    // HTTP特定方法
    void SetHttpClientWrapper(std::shared_ptr<HttpClientWrapper> httpClient);
    std::shared_ptr<HttpClientWrapper> GetHttpClientWrapper() const;
    
    // HTTP配置方法
    void SetBaseUrl(const std::string& baseUrl);
    void SetTimeout(int timeoutMs);
    void SetRetryCount(int retryCount);
    bool TestConnection(const std::string& testEndpoint = "/ping");

private:
    // HTTP客户端
    std::shared_ptr<HttpClientWrapper> m_httpClient;
    
    // 配置信息
    std::unordered_map<std::string, std::string> m_configuration;
    mutable std::mutex m_configMutex;
    
    // 连接信息
    std::string m_baseUrl;
    std::string m_connectionId;
    
    // 状态信息
    std::atomic<CommunicationStatus> m_status;
    std::atomic<bool> m_initialized;
    
    // 统计信息
    std::atomic<int> m_messagesSent;
    std::atomic<int> m_messagesReceived;
    std::atomic<long long> m_lastActivity;
    
    // HTTP配置
    std::atomic<int> m_timeout;
    std::atomic<int> m_retryCount;
    
    // 回调函数
    std::function<void(const std::string&, const std::string&)> m_messageCallback;
    std::function<void(CommunicationStatus, const std::string&)> m_statusCallback;
    std::function<void(int, const std::string&)> m_errorCallback;
    mutable std::mutex m_callbackMutex;
    
    // 辅助方法
    ConnectionInfo CreateConnectionInfo() const;
    void UpdateLastActivity();
    void UpdateStatus(CommunicationStatus newStatus, const std::string& message = "");
    void TriggerStatusCallback(CommunicationStatus status, const std::string& message);
    void TriggerErrorCallback(int errorCode, const std::string& errorMessage);
    void TriggerMessageCallback(const std::string& sourceId, const std::string& data);
    
    // HTTP消息处理
    std::string BuildHttpPath(const std::string& messageType);
    HttpMsgBase CreateHttpMessage(const UnifiedCommunicationMessage& message);
    bool SendHttpRequest(const std::string& path, const std::string& data, bool isAsync = true);
    void HandleHttpResponse(const HttpRep& response, const std::string& originalData);
    
    // 连接管理
    bool EstablishConnection();
    void CloseConnection();
    bool IsHealthy() const;
};

/**
 * @brief HTTP适配器工厂类
 */
class HttpAdapterFactory
{
public:
    static std::shared_ptr<HttpCommunicationAdapter> CreateAdapter(
        std::shared_ptr<HttpClientWrapper> httpClient = nullptr);
    
    static std::shared_ptr<HttpCommunicationAdapter> CreateAdapterWithConfig(
        const std::unordered_map<std::string, std::string>& config,
        std::shared_ptr<HttpClientWrapper> httpClient = nullptr);
        
    // 创建带有默认配置的适配器
    static std::shared_ptr<HttpCommunicationAdapter> CreateDefaultAdapter(
        const std::string& baseUrl,
        int timeout = 30000,
        int retryCount = 3);
};

