# TCP/UDP服务器实现说明文档

## 📋 概述

基于项目现有的代码风格和libhv网络库，为hard2Ser工业设备控制系统实现了高性能、易扩展的TCP和UDP服务器组件。采用接口/实现分离和PIMPL设计模式，提供统一的网络服务接口。

## 🏗️ 架构设计

### 设计模式
- **接口/实现分离**：提供纯虚接口类，便于测试和扩展
- **PIMPL惯用法**：隐藏实现细节，减少编译依赖
- **回调机制**：异步事件处理，支持高并发
- **线程安全**：使用互斥锁保护共享数据

### 文件结构
```
ipc/
├── iTcpServerWrapper.h      # TCP服务器接口定义
├── iUdpServerWrapper.h      # UDP服务器接口定义
├── TcpServerWrapper.h       # TCP服务器实现头文件
├── TcpServerWrapper.cpp     # TCP服务器实现源文件
├── UdpServerWrapper.h       # UDP服务器实现头文件
└── UdpServerWrapper.cpp     # UDP服务器实现源文件
```

## 🔧 TCP服务器功能特性

### 核心功能
- **多客户端连接管理**：支持最大1000个并发连接
- **异步消息处理**：非阻塞I/O操作
- **连接状态监控**：实时连接数统计和状态跟踪
- **数据广播**：一对多数据分发
- **连接管理**：主动断开指定客户端
- **心跳保活**：可配置的连接保活机制

### 主要接口

#### 服务器控制
```cpp
bool Start(const std::string& ip = "0.0.0.0", int port = 8080);
void Stop();
bool IsRunning() const;
int GetPort() const;
```

#### 数据传输
```cpp
bool SendData(int connId, const std::string& data);
int BroadcastData(const std::string& data);
bool DisconnectClient(int connId);
```

#### 连接管理
```cpp
int GetConnectionCount() const;
std::map<int, TcpConnection> GetAllConnections() const;
```

#### 事件回调
```cpp
void SetOnConnectionCallback(std::function<void(const TcpConnection&)> callback);
void SetOnDisconnectionCallback(std::function<void(int)> callback);
void SetOnMessageCallback(std::function<void(const TcpMessage&)> callback);
void SetOnErrorCallback(std::function<void(int, const std::string&)> callback);
```

## 🔧 UDP服务器功能特性

### 核心功能
- **无连接通信**：UDP协议特性支持
- **客户端发现**：自动识别和记录活跃客户端
- **超时清理**：自动清理非活跃客户端记录
- **广播支持**：可选的广播功能
- **回复机制**：便捷的消息回复接口

### 主要接口

#### 服务器控制
```cpp
bool Start(const std::string& ip = "0.0.0.0", int port = 8081);
void Stop();
bool IsRunning() const;
int GetPort() const;
```

#### 数据传输
```cpp
bool SendData(const std::string& clientIp, int clientPort, const std::string& data);
bool ReplyData(const UdpMessage& message, const std::string& data);
int BroadcastData(const std::string& data);
```

#### 客户端管理
```cpp
int GetActiveClientCount() const;
std::map<std::string, UdpClient> GetAllClients() const;
int CleanupTimeoutClients(int timeoutSeconds = 300);
```

## 💻 使用示例

### TCP服务器使用示例

```cpp
#include "TcpServerWrapper.h"

// 创建TCP服务器实例
auto tcpServer = std::make_unique<TcpServerWrapper>();

// 设置事件回调
tcpServer->SetOnConnectionCallback([](const TcpConnection& conn) {
    LOG_INFO(QString("新客户端连接: ID=%1, IP=%2:%3")
        .arg(conn.connId)
        .arg(conn.clientIp.c_str())
        .arg(conn.clientPort));
});

tcpServer->SetOnDisconnectionCallback([](int connId) {
    LOG_INFO(QString("客户端断开: ID=%1").arg(connId));
});

tcpServer->SetOnMessageCallback([&](const TcpMessage& message) {
    LOG_INFO(QString("收到消息: ConnID=%1, 内容=%2")
        .arg(message.connId)
        .arg(message.data.c_str()));
    
    // 回显消息
    std::string reply = "Echo: " + message.data;
    tcpServer->SendData(message.connId, reply);
});

tcpServer->SetOnErrorCallback([](int errorCode, const std::string& errorMsg) {
    LOG_INFO(QString("TCP错误 [%1]: %2").arg(errorCode).arg(errorMsg.c_str()));
});

// 配置服务器参数
tcpServer->SetServerConfig(
    1000,  // 最大连接数
    true,  // 启用心跳
    60     // 超时时间(秒)
);

// 启动服务器
if (tcpServer->Start("0.0.0.0", 8080)) {
    LOG_INFO("TCP服务器启动成功，端口：8080");
    
    // 广播消息示例
    int count = tcpServer->BroadcastData("欢迎连接到TCP服务器！");
    LOG_INFO(QString("广播消息发送给 %1 个客户端").arg(count));
    
} else {
    LOG_INFO("TCP服务器启动失败");
}

// 获取连接信息
LOG_INFO(QString("当前连接数: %1").arg(tcpServer->GetConnectionCount()));
auto connections = tcpServer->GetAllConnections();
for (const auto& pair : connections) {
    const TcpConnection& conn = pair.second;
    LOG_INFO(QString("连接: ID=%1, %2:%3")
        .arg(conn.connId)
        .arg(conn.clientIp.c_str())
        .arg(conn.clientPort));
}
```

### UDP服务器使用示例

```cpp
#include "UdpServerWrapper.h"

// 创建UDP服务器实例
auto udpServer = std::make_unique<UdpServerWrapper>();

// 设置事件回调
udpServer->SetOnNewClientCallback([](const UdpClient& client) {
    LOG_INFO(QString("发现新UDP客户端: %1:%2")
        .arg(client.clientIp.c_str())
        .arg(client.clientPort));
});

udpServer->SetOnMessageCallback([&](const UdpMessage& message) {
    LOG_INFO(QString("收到UDP消息: 来自=%1:%2, 内容=%3")
        .arg(message.clientIp.c_str())
        .arg(message.clientPort)
        .arg(message.data.c_str()));
    
    // 回复消息
    std::string reply = "UDP Echo: " + message.data;
    udpServer->ReplyData(message, reply);
});

udpServer->SetOnErrorCallback([](int errorCode, const std::string& errorMsg) {
    LOG_INFO(QString("UDP错误 [%1]: %2").arg(errorCode).arg(errorMsg.c_str()));
});

// 配置服务器参数
udpServer->SetServerConfig(
    8192,  // 缓冲区大小
    true,  // 启用广播
    300    // 客户端超时时间(秒)
);

// 启动服务器
if (udpServer->Start("0.0.0.0", 8081)) {
    LOG_INFO("UDP服务器启动成功，端口：8081");
    
    // 定时清理超时客户端
    QTimer* cleanupTimer = new QTimer();
    QObject::connect(cleanupTimer, &QTimer::timeout, [&]() {
        int cleanupCount = udpServer->CleanupTimeoutClients(300);
        if (cleanupCount > 0) {
            LOG_INFO(QString("清理了 %1 个超时UDP客户端").arg(cleanupCount));
        }
    });
    cleanupTimer->start(60000); // 每分钟清理一次
    
} else {
    LOG_INFO("UDP服务器启动失败");
}

// 获取客户端信息
LOG_INFO(QString("当前活跃客户端数: %1").arg(udpServer->GetActiveClientCount()));
auto clients = udpServer->GetAllClients();
for (const auto& pair : clients) {
    const UdpClient& client = pair.second;
    LOG_INFO(QString("客户端: %1:%2, 最后活跃: %3")
        .arg(client.clientIp.c_str())
        .arg(client.clientPort)
        .arg(client.lastActiveTime));
}
```

## 🔧 高级功能和配置

### TCP服务器高级配置

```cpp
// 自定义连接管理
class CustomTcpHandler {
public:
    void HandleConnection(TcpServerWrapper* server, const TcpConnection& conn) {
        // 验证客户端IP白名单
        if (!IsAllowedIP(conn.clientIp)) {
            server->DisconnectClient(conn.connId);
            return;
        }
        
        // 检查连接数限制
        if (server->GetConnectionCount() > MAX_CONNECTIONS) {
            server->DisconnectClient(conn.connId);
            return;
        }
        
        // 发送欢迎消息
        std::string welcome = "Welcome to hard2Ser TCP Server!";
        server->SendData(conn.connId, welcome);
    }
    
    void HandleMessage(TcpServerWrapper* server, const TcpMessage& message) {
        // 解析协议
        if (message.data.starts_with("CMD:")) {
            ProcessCommand(server, message);
        } else if (message.data.starts_with("DATA:")) {
            ProcessData(server, message);
        } else {
            // 未知协议，断开连接
            server->DisconnectClient(message.connId);
        }
    }
    
private:
    bool IsAllowedIP(const std::string& ip) {
        // IP白名单验证逻辑
        return true;
    }
    
    void ProcessCommand(TcpServerWrapper* server, const TcpMessage& message) {
        // 命令处理逻辑
    }
    
    void ProcessData(TcpServerWrapper* server, const TcpMessage& message) {
        // 数据处理逻辑
    }
    
    static constexpr int MAX_CONNECTIONS = 100;
};
```

### UDP服务器高级配置

```cpp
// 自定义UDP消息处理
class CustomUdpHandler {
public:
    void HandleMessage(UdpServerWrapper* server, const UdpMessage& message) {
        // 解析UDP协议
        if (message.data.starts_with("HEARTBEAT")) {
            HandleHeartbeat(server, message);
        } else if (message.data.starts_with("DISCOVERY")) {
            HandleDiscovery(server, message);
        } else if (message.data.starts_with("DATA:")) {
            HandleDataPacket(server, message);
        }
    }
    
private:
    void HandleHeartbeat(UdpServerWrapper* server, const UdpMessage& message) {
        // 心跳响应
        server->ReplyData(message, "HEARTBEAT_ACK");
    }
    
    void HandleDiscovery(UdpServerWrapper* server, const UdpMessage& message) {
        // 设备发现响应
        std::string response = "DISCOVERY_RESP:hard2Ser_Server";
        server->ReplyData(message, response);
    }
    
    void HandleDataPacket(UdpServerWrapper* server, const UdpMessage& message) {
        // 数据包处理
        std::string data = message.data.substr(5); // 去掉"DATA:"前缀
        
        // 处理数据...
        
        // 确认响应
        server->ReplyData(message, "DATA_ACK");
    }
};
```

## 🚀 性能优化建议

### 1. TCP服务器优化
- **连接池管理**：预分配连接对象，减少内存分配开销
- **消息队列**：使用无锁队列提升消息处理性能
- **线程池**：多线程处理客户端消息
- **内存池**：预分配缓冲区，减少内存碎片

### 2. UDP服务器优化
- **批量处理**：批量读取和发送UDP包
- **客户端缓存**：智能缓存活跃客户端信息
- **负载均衡**：多实例部署，分散负载

### 3. 通用优化
- **零拷贝**：使用libhv的零拷贝特性
- **事件驱动**：充分利用libhv的事件循环机制
- **监控统计**：添加性能监控和统计功能

## 🧪 测试建议

### 单元测试
```cpp
// TCP服务器测试
TEST(TcpServerTest, StartStop) {
    TcpServerWrapper server;
    EXPECT_TRUE(server.Start("127.0.0.1", 0));
    EXPECT_TRUE(server.IsRunning());
    EXPECT_GT(server.GetPort(), 0);
    server.Stop();
    EXPECT_FALSE(server.IsRunning());
}

// UDP服务器测试
TEST(UdpServerTest, MessageHandling) {
    UdpServerWrapper server;
    bool messageReceived = false;
    
    server.SetOnMessageCallback([&](const UdpMessage& msg) {
        messageReceived = true;
        EXPECT_EQ(msg.data, "test message");
    });
    
    EXPECT_TRUE(server.Start("127.0.0.1", 0));
    
    // 发送测试消息...
    
    // 验证消息接收
    EXPECT_TRUE(messageReceived);
}
```

### 性能测试
- **并发连接测试**：测试最大连接数
- **吞吐量测试**：测试消息处理速度
- **稳定性测试**：长时间运行测试
- **内存泄漏测试**：内存使用监控

## 📋 扩展方向

### 1. 协议支持
- **自定义协议**：实现特定的工业控制协议
- **协议转换**：TCP/UDP协议互转
- **加密支持**：SSL/TLS加密通信

### 2. 高可用性
- **故障恢复**：自动重启和故障转移
- **负载均衡**：多实例负载分配
- **监控告警**：状态监控和异常告警

### 3. 管理功能
- **Web管理界面**：基于HTTP的管理接口
- **配置热更新**：运行时配置更新
- **日志管理**：结构化日志记录

## 🎯 总结

本TCP/UDP服务器实现具有以下优势：

✅ **符合项目风格**：遵循现有代码规范和设计模式
✅ **高性能**：基于libhv高性能网络库
✅ **易于使用**：简洁的API接口设计
✅ **线程安全**：完善的并发控制机制
✅ **可扩展性**：灵活的回调机制和配置选项
✅ **工业级**：适合工业设备控制场景

通过这套网络服务器组件，hard2Ser系统可以方便地实现设备间的TCP/UDP通信，为工业自动化提供可靠的网络基础设施。

