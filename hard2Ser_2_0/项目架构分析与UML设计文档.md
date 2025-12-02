# hard2Ser工业设备控制系统 - 架构分析与UML设计文档

## 📋 项目概述

hard2Ser是一个基于Qt的工业设备控制系统，主要用于管理和控制多种类型的工业设备，通过WebSocket和HTTP与服务器进行实时通信，实现设备状态监控、任务分发和数据同步等功能。

## 🏗️ 系统架构设计

### 核心模块组成

```
hard2Ser_2_0 (主应用)
├── comm/           (通用模块)
├── ipc/            (进程间通信模块) 
├── ui/             (用户界面模块)
└── work/           (设备工作模块)
```

## 📐 UML类图设计

### 1. 整体系统类图

```mermaid
classDiagram
    class hard2Ser_2_0 {
        -m_connMgr: IWSClientMgr*
        -m_workMgr: IWorkThdMgr*
        -m_devRegTimer: QTimer*
        -m_loginUI: StoreLoginUI
        -m_workUI: ScanUI
        -m_manuWorkUI: ManuUI
        -m_stickWorkUI: StickUI
        +Init()
        +PrintLogInfo(QString)
        +SendAllDeviceReg()
        +OnConnSerOper(LoginMsg)
        +OnDisConnSerOper()
        +OnUpdateConnStatus(bool)
        +OnHandleRecvMsg(QString, WSMsgBase)
    }

    class IWSClientMgr {
        <<interface>>
        +Connect2Ser(string, string)
        +DisconnectFromSer(bool)
        +SendHTTPMsg(HttpMsgBase)
        +SendWSMsg(WSMsgBase)
        +SendUnifiedMsg(UnifiedMessage)
        +CreateHttpMessage(MessageType, string, vector~DeviceInfo~)
        +IsConnected(): bool
        +IsHttpCfg(): bool
        +GetSignals(): WSClientSig*
    }

    class WSClientMgrImpl {
        -m_wsClientWrap: IWSClientWrapper*
        -m_httpClientWrap: IHttpClientWrapper*
        -m_bConnect: atomic~bool~
        -m_bHttpCfg: atomic~bool~
        -m_sendQue: queue~UnifiedMessage~
        -m_sendThd: thread
        -m_heartbeatThd: thread
        -m_wsReconnectThd: thread
        -m_cacheQue: queue~UnifiedMessage~
        -m_cacheMtx: mutex
        +Connect2Ser(string, string)
        +SendViaWS(WSMsgBase)
        +SnedViaHttp(HttpMsgBase)
        +CacheMessage(UnifiedMessage)
        +ProcessCachedMessages()
        +ShouldAutoReconnect(): bool
        -SendThreadFunction()
        -StartWSReconnect()
        -HandleWSDisconnection()
    }

    class IWorkThdMgr {
        <<interface>>
        +StartAllWorkThds()
        +StopAllWorkThds()
        +DispatchTask(BusinessTask)
        +CancelTask(string, bool)
        +GetAllDeviceStatus(): vector~DeviceInfo~
        +AddDevice(string, int): bool
        +RemoveDevice(string): bool
        +GetSignals(): WorkThdSig*
    }

    class WorkThdMgrImpl {
        -m_devMgr: map~string, IDeviceBase*~
        -m_workThds: map~string, IWorkBase*~
        -m_signals: WorkThdSig
        +DispatchTask(BusinessTask)
        +HandleDeviceOperation(DeviceInfo)
        -CreateWorkThread(string, int)
        -CreateDevice(string, int)
    }

    hard2Ser_2_0 --> IWSClientMgr : uses
    hard2Ser_2_0 --> IWorkThdMgr : uses
    IWSClientMgr <|-- WSClientMgrImpl : implements
    IWorkThdMgr <|-- WorkThdMgrImpl : implements
```

### 2. 通信模块详细类图

```mermaid
classDiagram
    class WSClientSig {
        +SigConnectStatusChanged(bool)
        +SigNetworkStatusChanged(ConnectionType, NetworkStatus, QString)
        +SigReconnectAttempt(ConnectionType, int, int)
        +SigReconnectFailed(ConnectionType, QString)
        +SigMsgRecevied(QString, WSMsgBase)
        +SigHeartBeatAckReceived()
    }

    class UnifiedMessage {
        +method: CommunicationMethod
        +httpMsg: HttpMsgBase
        +wsMsg: WSMsgBase
        +UnifiedMessage(HttpMsgBase)
        +UnifiedMessage(WSMsgBase)
    }

    class WSMsgBase {
        +msgId: string
        +msgType: string 
        +storeId: string
        +ts: long long
        +payload: nlohmann::json
        +type: MessageType
        +toJson(): string
        +fromJson(string): WSMsgBase
    }

    class HttpMsgBase {
        +strUrl: string
        +urlData: map~EURLType, string~
        +headerInfo: map~string, string~
        +bodyInfo: map~string, string~
        +GetHttpHeaders(): map~string, string~
        +ToHttpBody(): string
        +BuildFullUrl(): string
    }

    class BusinessTask {
        +taskId: string
        +deviceId: string
        +taskType: int
        +priority: int
        +params: nlohmann::json
        +status: TaskStatus
        +toJson(): string
        +fromJson(string): BusinessTask
    }

    WSClientMgrImpl --> UnifiedMessage : processes
    UnifiedMessage --> WSMsgBase : contains
    UnifiedMessage --> HttpMsgBase : contains
    WSClientMgrImpl --> WSClientSig : emits
```

### 3. 设备工作模块类图

```mermaid
classDiagram
    class IDeviceBase {
        <<interface>>
        +GetDeviceId(): string
        +GetDeviceType(): int
        +GetDeviceStatus(): DeviceStatus
        +StartOperation(BusinessTask): bool
        +StopOperation(): bool
        +GetSignals(): DeviceSignal*
    }

    class IWorkBase {
        <<interface>>
        +StartWork()
        +StopWork()  
        +DispatchTask(BusinessTask)
        +GetWorkStatus(): bool
        +GetSignals(): WorkSignal*
    }

    class DeviceScan {
        -m_devId: string
        -m_status: DeviceStatus
        -m_currentTask: BusinessTask
        +StartScanOperation(BusinessTask): bool
        +StopScanOperation(): bool
        +ProcessScanData()
    }

    class ScanWork {
        -m_device: DeviceScan*
        -m_taskQueue: queue~BusinessTask~
        -m_workThd: thread
        +ProcessTaskQueue()
        +HandleScanResult()
    }

    class DeviceManu {
        -m_devId: string
        -m_manualMode: bool
        +StartManualOperation(BusinessTask): bool
        +SetManualMode(bool)
    }

    class ManuWork {
        -m_device: DeviceManu*
        +ProcessManualTask(BusinessTask)
    }

    class DeviceStick {
        -m_devId: string
        -m_stickStatus: int
        +StartStickOperation(BusinessTask): bool
        +GetStickInfo(): string
    }

    class StickWork {
        -m_device: DeviceStick*
        +ProcessStickTask(BusinessTask)
    }

    IDeviceBase <|-- DeviceScan : implements
    IDeviceBase <|-- DeviceManu : implements  
    IDeviceBase <|-- DeviceStick : implements
    IWorkBase <|-- ScanWork : implements
    IWorkBase <|-- ManuWork : implements
    IWorkBase <|-- StickWork : implements
    
    ScanWork --> DeviceScan : manages
    ManuWork --> DeviceManu : manages
    StickWork --> DeviceStick : manages
```

## 🔄 系统流程图

### 1. 系统启动流程

```mermaid
flowchart TD
    A[系统启动] --> B[初始化主窗口hard2Ser_2_0]
    B --> C[创建通信管理器WSClientMgr]
    B --> D[创建工作线程管理器WorkThdMgr]
    B --> E[初始化UI组件]
    
    C --> F[启动消息发送线程]
    C --> G[初始化消息缓存队列]
    
    D --> H[创建设备实例]
    D --> I[创建工作线程实例]
    
    E --> J[显示登录界面StoreLoginUI]
    
    F --> K[等待消息队列]
    G --> K
    H --> L[设备状态监控]
    I --> M[工作线程待机]
    
    J --> N[用户登录]
    N --> O[连接服务器]
    O --> P{连接成功?}
    P -->|是| Q[系统就绪]
    P -->|否| R[显示错误，重试]
    R --> O
    
    Q --> S[开始设备注册]
    Q --> T[启动心跳机制]
    Q --> U[处理缓存消息]
```

### 2. 网络通信流程

```mermaid
flowchart TD
    A[发送消息请求] --> B{检查网络状态}
    B -->|WebSocket已连接| C[直接通过WebSocket发送]
    B -->|HTTP已配置| D[通过HTTP发送]
    B -->|网络未连接| E[消息加入缓存队列]
    
    C --> F{发送成功?}
    F -->|是| G[发送完成]
    F -->|否| H[消息加入缓存队列]
    
    D --> I{HTTP发送成功?}
    I -->|是| J[处理HTTP响应]
    I -->|否| K[消息加入缓存队列]
    
    E --> L[等待网络恢复]
    H --> L
    K --> L
    
    L --> M[网络重连成功]
    M --> N[处理缓存消息队列]
    N --> O[重新发送缓存消息]
    O --> P[清空缓存队列]
    
    style E fill:#ff9999
    style H fill:#ff9999  
    style K fill:#ff9999
    style L fill:#ffcc99
    style N fill:#99ff99
```

### 3. 设备任务处理流程

```mermaid
flowchart TD
    A[服务器推送任务] --> B[WSClientMgr接收消息]
    B --> C[解析BusinessTask]
    C --> D[WorkThdMgr分发任务]
    
    D --> E{检查设备状态}
    E -->|设备空闲| F[分配任务到设备]
    E -->|设备忙碌| G[任务加入等待队列]
    E -->|设备离线| H[任务失败，通知服务器]
    
    F --> I[设备开始执行任务]
    I --> J[更新任务状态为IN_PROGRESS]
    J --> K[定期上报进度]
    
    G --> L[等待设备空闲]
    L --> E
    
    K --> M{任务完成?}
    M -->|是| N[更新状态为COMPLETED]
    M -->|否| O{是否取消?}
    
    O -->|是| P[更新状态为CANCELLED]
    O -->|否| Q[继续执行任务]
    Q --> K
    
    N --> R[通知服务器任务完成]
    P --> S[通知服务器任务取消]
    H --> T[通知服务器任务失败]
    
    R --> U[设备状态更新为IDLE]
    S --> U
    T --> V[记录错误日志]
```

### 4. 网络重连机制流程

```mermaid
flowchart TD
    A[网络连接断开] --> B[触发断连事件]
    B --> C{检查ShouldAutoReconnect}
    
    C -->|用户手动关闭| D[跳过自动重连]
    C -->|已在重连中| D
    C -->|业务线程工作中| E[允许自动重连]
    C -->|默认允许| E
    
    E --> F[启动WebSocket重连线程]
    F --> G[重连尝试计数器+1]
    G --> H[尝试连接WebSocket]
    
    H --> I{连接成功?}
    I -->|是| J[重连成功]
    I -->|否| K{达到最大重连次数?}
    
    K -->|否| L[等待5秒]
    L --> G
    K -->|是| M[重连失败]
    
    J --> N[更新连接状态]
    N --> O[处理缓存消息队列]
    O --> P[发送状态变更信号]
    
    M --> Q[设置状态为FAILED]
    Q --> R[发送重连失败信号]
    
    D --> S[记录跳过原因]
    
    style J fill:#99ff99
    style M fill:#ff9999
    style O fill:#99ccff
```

## 📊 核心功能模块分析

### 1. 消息缓存机制

**功能描述**：在网络断开时暂存消息，网络恢复后自动重发

**关键组件**：
- `m_cacheQue`: 缓存队列（最大1000条消息）
- `m_cacheMtx`: 线程安全互斥锁  
- `CacheMessage()`: 缓存消息方法
- `ProcessCachedMessages()`: 处理缓存消息方法

**触发条件**：
- WebSocket未连接时
- HTTP未配置时
- 发送异常时
- HTTP响应失败时

### 2. 网络重连机制

**功能描述**：自动检测网络状态，执行智能重连策略

**重连策略**：
- 最大重连次数：6次
- 重连间隔：5秒
- 重连条件：业务线程工作状态检查
- 自动缓存处理：重连成功后处理缓存队列

### 3. 设备管理机制

**功能描述**：管理多种类型设备，处理任务分发和状态同步

**设备类型**：
- 扫描设备（DeviceScan）
- 手动设备（DeviceManu） 
- 设备棒（DeviceStick）

**工作线程**：
- 扫描工作（ScanWork）
- 手动工作（ManuWork）
- 设备棒工作（StickWork）

## 🚨 发现的逻辑问题与修复建议

### 问题1：HTTP重连机制被完全移除

**问题描述**：
从代码变更可以看出，用户移除了所有HTTP重连相关的方法：
- `HandleHTTPDisconnection()`
- `StartHTTPReconnectInternal()`  
- `OnHTTPReconnectSuccess()`
- `OnHTTPReconnectFailed()`

**影响分析**：
- HTTP连接失败后无法自动重连
- HTTP错误处理被注释掉
- 可能导致HTTP通信中断后无法恢复

**修复建议**：
保留简化的HTTP重连机制，至少在HTTP失败时能够重新配置HTTP客户端。

### 问题2：消息缓存构造函数调用不明确

**问题描述**：
代码中使用了 `UnifiedMessage unifiedMsg(msg)` 但UnifiedMessage的构造函数需要明确的消息类型。

**修复建议**：
需要明确指定构造函数调用，确保正确的消息类型设置。

### 问题3：日志编码问题

**问题描述**：
日志输出中混合使用了UTF-8和本地编码，可能导致显示问题。

**修复建议**：
统一使用UTF-8编码或QString::fromUtf8()进行转换。

## 📋 系统优势分析

### 1. 模块化设计
- 清晰的模块边界和接口定义
- 易于扩展和维护
- 符合SOLID原则

### 2. 线程安全
- 使用原子变量和互斥锁
- 消息队列线程安全设计
- 信号槽机制确保UI线程安全

### 3. 容错能力
- 网络断开时的消息缓存
- 自动重连机制
- 设备状态监控和故障处理

### 4. 实时性
- WebSocket长连接保证实时通信
- 心跳机制维持连接活性
- 任务状态实时同步

## 🔧 性能优化建议

### 1. 内存管理优化
- 限制缓存队列大小（已实现：1000条）
- 及时清理无效消息
- 使用智能指针管理对象生命周期

### 2. 网络性能优化
- 消息压缩机制
- 批量发送优化
- 连接池管理

### 3. 并发性能优化
- 读写锁替代互斥锁（适当场景）
- 无锁队列实现
- 线程池管理

## 📚 总结

hard2Ser工业设备控制系统采用了良好的分层架构设计，具备完善的网络通信、设备管理和任务处理能力。系统在容错性、实时性和可扩展性方面表现出色，但在HTTP重连机制和一些细节实现上还有改进空间。

通过合理的架构设计和持续优化，该系统能够很好地满足工业环境下的设备控制需求，为工业自动化提供了可靠的软件基础。


