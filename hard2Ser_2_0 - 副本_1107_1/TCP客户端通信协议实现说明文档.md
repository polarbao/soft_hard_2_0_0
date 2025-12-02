# TCP客户端通信协议实现说明文档

## 📋 概述

为hard2Ser工业设备控制系统实现了完整的TCP客户端通信协议，支持扫描任务的TCP客户端连接。该实现包括JSON报文定义、TCP客户端管理器以及设备ID与Socket ID的映射管理机制。

## 🏗️ 系统架构

### 核心组件
1. **MessageDefine**：定义所有TCP通信相关的JSON报文格式
2. **TcpServerWrapper**：基于libhv的TCP服务器封装
3. **TcpClientManager**：TCP客户端管理器，维护连接和设备映射
4. **TCP通信协议**：统一的JSON消息格式

### 架构图
```
┌─────────────────┐    TCP连接    ┌─────────────────┐
│   TCP客户端     │◄─────────────►│  TcpServerWrapper │
│  (扫描设备)     │               │  (libhv服务器)   │
└─────────────────┘               └─────────────────┘
                                           │
                                    JSON消息解析
                                           │
                                  ┌─────────────────┐
                                  │ TcpClientManager │
                                  │   连接管理器     │
                                  └─────────────────┘
                                           │
                                    设备映射管理
                                           │
                                  ┌─────────────────┐
                                  │   业务线程      │
                                  │  (按设备ID)     │
                                  └─────────────────┘
```

## 📋 JSON报文协议定义

### 1. 客户端类型枚举
```cpp
enum class TcpClientType : int
{
    UNKNOWN = 0,        // 未知客户端
    SCAN_CLIENT = 1,    // 扫描客户端
    MANU_CLIENT = 2,    // 手工客户端
    STICK_CLIENT = 3,   // 贴片客户端
    MONITOR_CLIENT = 4  // 监控客户端
};
```

### 2. 业务线程状态枚举
```cpp
enum class TcpThreadStatus : int
{
    IDLE = 0,           // 空闲状态
    BUSY = 1,           // 忙碌状态
    ERROR = 2,          // 错误状态
    OFFLINE = 3         // 离线状态
};
```

### 3. 消息类型枚举
```cpp
enum class MessageType : int
{
    // TCP客户端相关消息类型
    TCP_CLIENT_REGISTER,        // TCP客户端注册
    TCP_CLIENT_HEARTBEAT,       // TCP客户端心跳
    TCP_CLIENT_DEVICE_STATUS,   // TCP客户端设备状态上报
    TCP_CLIENT_TASK_STATUS,     // TCP客户端任务状态上报
    TCP_SERVER_TASK_DISPATCH,   // TCP服务器任务分发
    TCP_SERVER_TASK_START,      // TCP服务器任务开始指令
    TCP_SERVER_TASK_CANCEL,     // TCP服务器任务取消指令
    TCP_SERVER_HEARTBEAT_ACK    // TCP服务器心跳应答
};
```

## 📋 JSON报文格式详细说明

### 1. 客户端注册报文 (TCP_CLIENT_REGISTER)

#### 功能说明
- 客户端连接后必须发送的第一个消息
- 包含客户端基本信息和当前业务线程状态
- 服务器根据此信息建立设备ID映射关系

#### JSON格式
```json
{
    "messageType": 42,
    "messageId": "MSG_001_1698765432123",
    "sourceId": "SCAN_CLIENT_001",
    "targetId": "SERVER",
    "payload": {
        "clientId": "SCAN_CLIENT_001",
        "deviceId": "DEVICE_SCAN_001", 
        "clientType": 1,
        "clientVersion": "v2.1.0",
        "threadStatus": 0,
        "clientName": "扫描设备客户端001",
        "registerTime": 1698765432123
    },
    "timestamp": 1698765432123,
    "version": "1.0"
}
```

#### 字段说明
- **clientId**: 客户端唯一标识符
- **deviceId**: 设备ID（用于业务线程映射）
- **clientType**: 客户端类型（1=扫描客户端）
- **threadStatus**: 当前业务线程状态（0=空闲, 1=忙碌, 2=错误, 3=离线）

### 2. 心跳报文 (TCP_CLIENT_HEARTBEAT)

#### 功能说明
- 定期发送以维持连接活性
- 包含当前业务线程状态信息
- 服务器收到后会发送心跳应答

#### JSON格式
```json
{
    "messageType": 43,
    "messageId": "MSG_002_1698765433123", 
    "sourceId": "SCAN_CLIENT_001",
    "targetId": "SERVER",
    "payload": {
        "clientId": "SCAN_CLIENT_001",
        "deviceId": "DEVICE_SCAN_001",
        "threadStatus": 0,
        "timestamp": 1698765433123,
        "statusMessage": "设备运行正常"
    },
    "timestamp": 1698765433123,
    "version": "1.0"
}
```

### 3. 设备状态上报 (TCP_CLIENT_DEVICE_STATUS)

#### 功能说明
- 上报设备当前状态
- 包含设备状态和业务线程状态
- 发生错误时包含错误信息

#### JSON格式
```json
{
    "messageType": 44,
    "messageId": "MSG_003_1698765434123",
    "sourceId": "SCAN_CLIENT_001", 
    "targetId": "SERVER",
    "payload": {
        "clientId": "SCAN_CLIENT_001",
        "deviceId": "DEVICE_SCAN_001",
        "deviceStatus": 2,
        "threadStatus": 0,
        "errorCode": "",
        "errorMessage": "",
        "deviceInfo": "{\"temperature\":25.6,\"humidity\":45.2}",
        "updateTime": 1698765434123
    },
    "timestamp": 1698765434123,
    "version": "1.0"
}
```

#### 字段说明
- **deviceStatus**: 设备状态（2=空闲, 3=忙碌, 4=错误, 1=离线）
- **deviceInfo**: 设备详细信息的JSON字符串

### 4. 任务状态上报 (TCP_CLIENT_TASK_STATUS)

#### 功能说明
- 上报任务执行状态和进度
- 任务完成时包含扫描结果数据
- 包含手指ID数组和文件路径信息

#### JSON格式
```json
{
    "messageType": 45,
    "messageId": "MSG_004_1698765435123",
    "sourceId": "SCAN_CLIENT_001",
    "targetId": "SERVER", 
    "payload": {
        "clientId": "SCAN_CLIENT_001",
        "deviceId": "DEVICE_SCAN_001",
        "taskId": "TASK_20231101_001",
        "projectId": "PROJECT_001",
        "taskStatus": 2,
        "statusMessage": "扫描任务完成",
        "resultData": {
            "fingerIds": [1, 2, 3, 4, 5],
            "filePath": "/data/scans/20231101/",
            "fileName": "scan_001.bmp",
            "fileFormat": "bmp",
            "fileSize": 2048576,
            "checksum": "abc123def456",
            "scanQuality": "HIGH"
        },
        "updateTime": 1698765435123,
        "progressPercent": 100
    },
    "timestamp": 1698765435123,
    "version": "1.0"
}
```

#### 扫描结果数据说明
- **fingerIds**: 手指ID数组（如[1,2,3,4,5]表示五个手指）
- **filePath**: 文件存储路径
- **fileName**: 扫描文件名
- **fileFormat**: 文件格式（bmp, jpg, png等）
- **scanQuality**: 扫描质量评级（LOW, MEDIUM, HIGH）

### 5. 服务器任务分发 (TCP_SERVER_TASK_DISPATCH)

#### 功能说明
- 服务器向客户端分发新任务
- 包含任务详细信息和执行参数
- 客户端收到后开始执行任务

#### JSON格式
```json
{
    "messageType": 46,
    "messageId": "MSG_005_1698765436123",
    "sourceId": "SERVER",
    "targetId": "DEVICE_SCAN_001",
    "payload": {
        "taskId": "TASK_20231101_002", 
        "projectId": "PROJECT_001",
        "targetDeviceId": "DEVICE_SCAN_001",
        "taskType": "FINGERPRINT_SCAN",
        "taskData": "{\"fingers\":[1,2,3,4,5],\"quality\":\"HIGH\",\"timeout\":30000}",
        "priority": "NORMAL",
        "expectedDuration": 30000,
        "dispatchTime": 1698765436123,
        "operatorId": "OPERATOR_001"
    },
    "timestamp": 1698765436123,
    "version": "1.0"
}
```

### 6. 服务器任务控制指令 (TCP_SERVER_TASK_START/CANCEL)

#### 功能说明
- 服务器发送任务控制指令
- 支持启动、暂停、恢复、取消操作
- 包含控制参数

#### JSON格式
```json
{
    "messageType": 47, // 47=TASK_START, 49=TASK_CANCEL
    "messageId": "MSG_006_1698765437123",
    "sourceId": "SERVER", 
    "targetId": "DEVICE_SCAN_001",
    "payload": {
        "taskId": "TASK_20231101_002",
        "deviceId": "DEVICE_SCAN_001",
        "controlType": "START", // START, PAUSE, RESUME, CANCEL
        "controlData": "{\"immediateStart\":true}",
        "controlTime": 1698765437123,
        "operatorId": "OPERATOR_001"
    },
    "timestamp": 1698765437123,
    "version": "1.0"
}
```

## 💻 TcpClientManager使用示例

### 1. 服务器端集成示例

```cpp
#include "TcpClientManager.h"

class ScanTaskManager : public QObject
{
public:
    ScanTaskManager() {
        // 获取TCP客户端管理器实例
        m_tcpManager = &TcpClientManagerInstance::GetInstance();
        
        // 连接信号
        connect(m_tcpManager->GetSignals(), &TcpClientManagerSignals::SigClientRegistered,
                this, &ScanTaskManager::OnClientRegistered);
        
        connect(m_tcpManager->GetSignals(), &TcpClientManagerSignals::SigClientTaskStatusUpdate,
                this, &ScanTaskManager::OnTaskStatusUpdate);
        
        connect(m_tcpManager->GetSignals(), &TcpClientManagerSignals::SigClientDisconnected,
                this, &ScanTaskManager::OnClientDisconnected);
    }
    
    bool StartService() {
        // 启动TCP服务器，监听9000端口
        if (m_tcpManager->StartServer("0.0.0.0", 9000)) {
            LOG_INFO("TCP客户端管理服务启动成功，端口：9000");
            return true;
        }
        return false;
    }
    
    // 分发扫描任务到指定设备
    bool DispatchScanTask(const std::string& deviceId, const std::string& taskId) {
        TcpServerTaskDispatch taskDispatch;
        taskDispatch.taskId = taskId;
        taskDispatch.projectId = "PROJECT_001";
        taskDispatch.targetDeviceId = deviceId;
        taskDispatch.taskType = "FINGERPRINT_SCAN";
        taskDispatch.taskData = R"({"fingers":[1,2,3,4,5],"quality":"HIGH","timeout":30000})";
        taskDispatch.priority = "NORMAL";
        taskDispatch.expectedDuration = 30000;
        taskDispatch.dispatchTime = GetCurrentTimestamp();
        taskDispatch.operatorId = "SYSTEM";
        
        return m_tcpManager->SendTaskDispatch(deviceId, taskDispatch);
    }
    
    // 发送任务开始指令
    bool StartTask(const std::string& deviceId, const std::string& taskId) {
        TcpServerTaskControl taskControl;
        taskControl.taskId = taskId;
        taskControl.deviceId = deviceId;
        taskControl.controlType = "START";
        taskControl.controlData = R"({"immediateStart":true})";
        taskControl.controlTime = GetCurrentTimestamp();
        taskControl.operatorId = "SYSTEM";
        
        return m_tcpManager->SendTaskControl(deviceId, taskControl);
    }

private slots:
    void OnClientRegistered(const TcpClientInfo& clientInfo) {
        LOG_INFO(QString("新扫描客户端注册: 设备ID=%1, 类型=%2")
            .arg(clientInfo.deviceId.c_str())
            .arg(static_cast<int>(clientInfo.clientType)));
        
        // 将设备添加到可用设备列表
        AddAvailableDevice(clientInfo.deviceId, clientInfo.clientType);
    }
    
    void OnTaskStatusUpdate(const TcpClientTaskStatus& taskStatus) {
        LOG_INFO(QString("任务状态更新: TaskID=%1, 设备=%2, 状态=%3, 进度=%4%%")
            .arg(taskStatus.taskId.c_str())
            .arg(taskStatus.deviceId.c_str())
            .arg(static_cast<int>(taskStatus.taskStatus))
            .arg(taskStatus.progressPercent));
        
        // 处理任务完成
        if (taskStatus.taskStatus == TaskStatus::COMPLETED) {
            ProcessScanResults(taskStatus);
        }
    }
    
    void OnClientDisconnected(const std::string& deviceId) {
        LOG_INFO(QString("扫描客户端断开: 设备ID=%1").arg(deviceId.c_str()));
        
        // 从可用设备列表移除
        RemoveAvailableDevice(deviceId);
    }
    
private:
    void ProcessScanResults(const TcpClientTaskStatus& taskStatus) {
        const ScanTaskResultData& resultData = taskStatus.resultData;
        
        LOG_INFO(QString("处理扫描结果: 文件=%1, 手指数=%2, 质量=%3")
            .arg(resultData.fileName.c_str())
            .arg(resultData.fingerIds.size())
            .arg(resultData.scanQuality.c_str()));
        
        // 保存扫描结果到数据库
        SaveScanResultsToDatabase(taskStatus);
        
        // 通知业务模块任务完成
        emit TaskCompleted(taskStatus.taskId, taskStatus.deviceId);
    }

private:
    TcpClientManager* m_tcpManager;
    std::map<std::string, TcpClientType> m_availableDevices;
};
```

### 2. 与业务线程集成示例

```cpp
// 在业务线程中使用TCP客户端管理器
class ScanWorkThread : public QObject
{
public:
    void ExecuteTask(const BusinessTask& task) {
        // 根据设备ID获取TCP客户端连接
        TcpClientManager& tcpManager = TcpClientManagerInstance::GetInstance();
        TcpClientInfo clientInfo = tcpManager.GetClientByDeviceId(task.devId);
        
        if (clientInfo.socketId == -1) {
            LOG_INFO(QString("设备 %1 的TCP客户端未连接").arg(task.devId.c_str()));
            return;
        }
        
        LOG_INFO(QString("向设备 %1 (Socket: %2) 发送任务指令")
            .arg(task.devId.c_str()).arg(clientInfo.socketId));
        
        // 发送任务分发指令
        TcpServerTaskDispatch taskDispatch;
        taskDispatch.taskId = task.proId;
        taskDispatch.targetDeviceId = task.devId;
        taskDispatch.taskType = DetermineTaskType(task);
        taskDispatch.taskData = task.data;
        taskDispatch.dispatchTime = GetCurrentTimestamp();
        
        if (tcpManager.SendTaskDispatch(task.devId, taskDispatch)) {
            // 发送任务开始指令
            TcpServerTaskControl taskControl;
            taskControl.taskId = task.proId;
            taskControl.deviceId = task.devId;
            taskControl.controlType = "START";
            taskControl.controlTime = GetCurrentTimestamp();
            
            tcpManager.SendTaskControl(task.devId, taskControl);
            
            LOG_INFO(QString("任务 %1 已分发到设备 %2")
                .arg(task.proId.c_str()).arg(task.devId.c_str()));
        }
    }
    
private:
    std::string DetermineTaskType(const BusinessTask& task) {
        // 根据业务任务确定TCP任务类型
        if (task.devId.find("SCAN") != std::string::npos) {
            return "FINGERPRINT_SCAN";
        } else if (task.devId.find("MANU") != std::string::npos) {
            return "MANUAL_PROCESS"; 
        } else if (task.devId.find("STICK") != std::string::npos) {
            return "STICKER_PROCESS";
        }
        return "UNKNOWN_TASK";
    }
};
```

### 3. 查询和管理接口使用

```cpp
void ShowTcpClientStatus() {
    TcpClientManager& tcpManager = TcpClientManagerInstance::GetInstance();
    
    // 获取所有连接的客户端
    std::vector<TcpClientInfo> allClients = tcpManager.GetAllClients();
    
    LOG_INFO(QString("当前连接客户端数: %1").arg(allClients.size()));
    
    for (const auto& client : allClients) {
        LOG_INFO(QString("客户端: ID=%1, 设备=%2, 类型=%3, 状态=%4")
            .arg(client.clientId.c_str())
            .arg(client.deviceId.c_str())
            .arg(static_cast<int>(client.clientType))
            .arg(static_cast<int>(client.threadStatus)));
    }
    
    // 获取特定类型的客户端
    std::vector<TcpClientInfo> scanClients = 
        tcpManager.GetClientsByType(TcpClientType::SCAN_CLIENT);
    
    LOG_INFO(QString("扫描客户端数: %1").arg(scanClients.size()));
    
    // 广播消息到所有客户端
    std::string broadcastMsg = R"({
        "messageType": 50,
        "content": "系统维护通知：请准备停机维护"
    })";
    
    tcpManager.BroadcastData(broadcastMsg);
}
```

## 🔧 配置和管理

### 1. 服务器配置
```cpp
TcpClientManager& tcpManager = TcpClientManagerInstance::GetInstance();

// 设置心跳超时时间（30秒）
tcpManager.SetHeartbeatTimeout(30);

// 设置最大客户端数（200个）
tcpManager.SetMaxClients(200);

// 启用自动清理，每60秒清理一次超时客户端
tcpManager.EnableAutoCleanup(true, 60);
```

### 2. 错误处理和监控
```cpp
connect(tcpManager.GetSignals(), &TcpClientManagerSignals::SigManagerError,
        this, [](int errorCode, const std::string& errorMessage) {
    LOG_INFO(QString("TCP管理器错误 [%1]: %2")
        .arg(errorCode).arg(errorMessage.c_str()));
    
    // 记录错误到文件
    LogErrorToFile(errorCode, errorMessage);
    
    // 发送告警通知
    SendAlarmNotification(errorCode, errorMessage);
});
```

## 📋 客户端实现参考

### 扫描客户端示例 (C++)
```cpp
class ScanTcpClient
{
public:
    bool ConnectToServer(const std::string& serverIP, int port) {
        // 建立TCP连接
        m_socket = socket(AF_INET, SOCK_STREAM, 0);
        
        sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        inet_pton(AF_INET, serverIP.c_str(), &serverAddr.sin_addr);
        
        if (connect(m_socket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == 0) {
            LOG_INFO("TCP连接成功");
            
            // 发送注册消息
            SendRegistrationMessage();
            
            // 启动心跳线程
            StartHeartbeatThread();
            
            return true;
        }
        
        return false;
    }
    
private:
    void SendRegistrationMessage() {
        TcpClientRegisterInfo registerInfo;
        registerInfo.clientId = "SCAN_CLIENT_001";
        registerInfo.deviceId = "DEVICE_SCAN_001";
        registerInfo.clientType = TcpClientType::SCAN_CLIENT;
        registerInfo.clientVersion = "v2.1.0";
        registerInfo.threadStatus = TcpThreadStatus::IDLE;
        registerInfo.clientName = "扫描设备客户端001";
        registerInfo.registerTime = GetCurrentTimestamp();
        
        TcpMessage message;
        message.messageType = MessageType::TCP_CLIENT_REGISTER;
        message.messageId = GenerateMessageId();
        message.sourceId = registerInfo.clientId;
        message.targetId = "SERVER";
        message.payload = registerInfo.toJson();
        message.timestamp = GetCurrentTimestamp();
        message.version = "1.0";
        
        std::string jsonData = message.toJson();
        send(m_socket, jsonData.c_str(), jsonData.length(), 0);
        
        LOG_INFO("注册消息已发送");
    }
    
    void StartHeartbeatThread() {
        m_heartbeatThread = std::thread([this]() {
            while (m_running) {
                SendHeartbeat();
                std::this_thread::sleep_for(std::chrono::seconds(15)); // 每15秒发送心跳
            }
        });
    }
    
    void SendHeartbeat() {
        TcpClientHeartbeat heartbeat;
        heartbeat.clientId = "SCAN_CLIENT_001";
        heartbeat.deviceId = "DEVICE_SCAN_001";
        heartbeat.threadStatus = GetCurrentThreadStatus();
        heartbeat.timestamp = GetCurrentTimestamp();
        heartbeat.statusMessage = "设备运行正常";
        
        TcpMessage message;
        message.messageType = MessageType::TCP_CLIENT_HEARTBEAT;
        message.messageId = GenerateMessageId();
        message.sourceId = heartbeat.clientId;
        message.targetId = "SERVER";
        message.payload = heartbeat.toJson();
        message.timestamp = GetCurrentTimestamp();
        message.version = "1.0";
        
        std::string jsonData = message.toJson();
        send(m_socket, jsonData.c_str(), jsonData.length(), 0);
    }
    
    void SendTaskStatus(const std::string& taskId, TaskStatus status, int progress = 0) {
        TcpClientTaskStatus taskStatus;
        taskStatus.clientId = "SCAN_CLIENT_001";
        taskStatus.deviceId = "DEVICE_SCAN_001";
        taskStatus.taskId = taskId;
        taskStatus.taskStatus = status;
        taskStatus.progressPercent = progress;
        taskStatus.updateTime = GetCurrentTimestamp();
        
        if (status == TaskStatus::COMPLETED) {
            // 添加扫描结果数据
            taskStatus.resultData.fingerIds = {1, 2, 3, 4, 5};
            taskStatus.resultData.filePath = "/data/scans/20231101/";
            taskStatus.resultData.fileName = "scan_001.bmp";
            taskStatus.resultData.fileFormat = "bmp";
            taskStatus.resultData.fileSize = 2048576;
            taskStatus.resultData.checksum = "abc123def456";
            taskStatus.resultData.scanQuality = "HIGH";
        }
        
        TcpMessage message;
        message.messageType = MessageType::TCP_CLIENT_TASK_STATUS;
        message.messageId = GenerateMessageId();
        message.sourceId = taskStatus.clientId;
        message.targetId = "SERVER";
        message.payload = taskStatus.toJson();
        message.timestamp = GetCurrentTimestamp();
        message.version = "1.0";
        
        std::string jsonData = message.toJson();
        send(m_socket, jsonData.c_str(), jsonData.length(), 0);
        
        LOG_INFO(QString("任务状态已发送: %1, 进度: %2%%")
            .arg(static_cast<int>(status)).arg(progress));
    }

private:
    int m_socket;
    std::thread m_heartbeatThread;
    std::atomic<bool> m_running{true};
    TcpThreadStatus m_currentStatus{TcpThreadStatus::IDLE};
};
```

## 🚀 部署和集成指南

### 1. 在主程序中集成TCP客户端管理器

```cpp
// 在hard2Ser_2_0.cpp的Init()函数中添加
void hard2Ser_2_0::Init()
{
    // ... 原有初始化代码 ...
    
    // 初始化TCP客户端管理器
    InitTcpClientManager();
}

void hard2Ser_2_0::InitTcpClientManager()
{
    // 获取TCP客户端管理器实例
    TcpClientManager& tcpManager = TcpClientManagerInstance::GetInstance();
    
    // 连接TCP客户端事件信号
    connect(tcpManager.GetSignals(), &TcpClientManagerSignals::SigClientRegistered,
            this, &hard2Ser_2_0::OnTcpClientRegistered);
    
    connect(tcpManager.GetSignals(), &TcpClientManagerSignals::SigClientTaskStatusUpdate,
            this, &hard2Ser_2_0::OnTcpTaskStatusUpdate);
    
    connect(tcpManager.GetSignals(), &TcpClientManagerSignals::SigClientDisconnected,
            this, &hard2Ser_2_0::OnTcpClientDisconnected);
    
    // 启动TCP服务器
    if (tcpManager.StartServer("0.0.0.0", 9000)) {
        LOG_INFO("TCP客户端管理服务启动成功");
    } else {
        LOG_INFO("TCP客户端管理服务启动失败");
    }
}

void hard2Ser_2_0::OnTcpClientRegistered(const TcpClientInfo& clientInfo)
{
    LOG_INFO(QString("TCP客户端注册: 设备=%1, 类型=%2")
        .arg(clientInfo.deviceId.c_str())
        .arg(static_cast<int>(clientInfo.clientType)));
    
    // 根据客户端类型更新对应的UI
    switch (clientInfo.clientType) {
    case TcpClientType::SCAN_CLIENT:
        // 更新扫描设备UI状态
        UpdateScanDeviceUI(clientInfo.deviceId, true);
        break;
    case TcpClientType::MANU_CLIENT:
        // 更新手工设备UI状态  
        UpdateManuDeviceUI(clientInfo.deviceId, true);
        break;
    case TcpClientType::STICK_CLIENT:
        // 更新贴片设备UI状态
        UpdateStickDeviceUI(clientInfo.deviceId, true);
        break;
    }
}

void hard2Ser_2_0::OnTcpTaskStatusUpdate(const TcpClientTaskStatus& taskStatus)
{
    // 处理任务状态更新，同步到WebSocket和HTTP模块
    OnHandleTaskStatusUpdate(
        QString::fromStdString(taskStatus.taskId),
        static_cast<int>(taskStatus.taskStatus),
        QString::fromStdString(taskStatus.deviceId)
    );
}
```

### 2. 与现有业务线程集成

```cpp
// 修改workBase.cpp中的PerformTaskInThread函数
void WorkThdBaseImpl::PerformTaskInThread(const BusinessTask& task)
{
    try {
        // ... 原有代码 ...
        
        // 检查是否为TCP客户端设备
        TcpClientManager& tcpManager = TcpClientManagerInstance::GetInstance();
        TcpClientInfo clientInfo = tcpManager.GetClientByDeviceId(task.devId);
        
        if (clientInfo.socketId != -1) {
            // 这是TCP客户端设备，发送任务指令
            SendTaskToTcpClient(task, clientInfo);
        } else {
            // 这是本地设备，使用原有逻辑
            auto it = m_devicesMap.find(task.devId);
            if (it != m_devicesMap.end()) {
                bool taskSuccess = it->second->PerformTask(task);
                // ... 原有处理逻辑 ...
            }
        }
        
    } catch (const std::exception& e) {
        LOG_INFO(QString("任务执行异常: %1").arg(e.what()));
    }
}

void WorkThdBaseImpl::SendTaskToTcpClient(const BusinessTask& task, const TcpClientInfo& clientInfo)
{
    TcpClientManager& tcpManager = TcpClientManagerInstance::GetInstance();
    
    // 构建任务分发消息
    TcpServerTaskDispatch taskDispatch;
    taskDispatch.taskId = task.proId;
    taskDispatch.projectId = task.ordersId;
    taskDispatch.targetDeviceId = task.devId;
    taskDispatch.taskType = DetermineTaskTypeFromOp(task.op);
    taskDispatch.taskData = task.data;
    taskDispatch.priority = "NORMAL";
    taskDispatch.expectedDuration = 30000; // 30秒预期时长
    taskDispatch.dispatchTime = GetCurrentTimestamp();
    taskDispatch.operatorId = "SYSTEM";
    
    // 发送任务分发
    if (tcpManager.SendTaskDispatch(task.devId, taskDispatch)) {
        LOG_INFO(QString("任务已分发到TCP客户端: TaskID=%1, DeviceID=%2")
            .arg(task.proId.c_str()).arg(task.devId.c_str()));
        
        // 如果操作类型是开始执行，发送开始指令
        if (task.op == "1") {
            TcpServerTaskControl taskControl;
            taskControl.taskId = task.proId;
            taskControl.deviceId = task.devId;
            taskControl.controlType = "START";
            taskControl.controlData = R"({"immediateStart":true})";
            taskControl.controlTime = GetCurrentTimestamp();
            taskControl.operatorId = "SYSTEM";
            
            tcpManager.SendTaskControl(task.devId, taskControl);
            
            LOG_INFO(QString("任务开始指令已发送: TaskID=%1").arg(task.proId.c_str()));
        }
    }
}

std::string WorkThdBaseImpl::DetermineTaskTypeFromOp(const std::string& op)
{
    if (op == "1") {
        return "TASK_START";
    } else if (op == "2") {
        return "TASK_UPDATE_TIME";
    } else if (op == "3") {
        return "TASK_REQUEUE";
    } else if (op == "4") {
        return "TASK_TERMINATE";
    }
    return "TASK_UNKNOWN";
}
```

## 🎯 总结

本TCP客户端通信协议实现提供了以下核心功能：

✅ **完整的JSON报文协议**：支持注册、心跳、状态上报、任务分发等
✅ **设备ID映射管理**：实现Socket ID与设备ID的一一对应关系  
✅ **业务线程集成**：可根据设备ID直接找到对应的TCP连接
✅ **扫描任务支持**：专门支持扫描客户端的手指ID和文件路径数据
✅ **高可用性设计**：包含心跳检测、自动清理、错误处理机制
✅ **易于扩展**：支持多种客户端类型，便于后续功能扩展

通过这套完整的TCP通信协议，hard2Ser系统可以有效管理各种TCP客户端设备，实现统一的任务分发和状态监控，为工业自动化提供可靠的网络通信基础。

