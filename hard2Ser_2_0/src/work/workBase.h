#pragma once
#include "WSClient.h"
#include "comm/LockOrderManager.h"  // 🔧 添加锁顺序管理器

#include <QObject>
#include <QThread>
#include <QString>
#include <QQueue>
#include <QMutex>
#include <QTimer>

#include <thread>
#include <memory>
#include <atomic>
#include <condition_variable>
#include <map>
#include <vector>
#include <queue>
#include <string>

#include "deviceBase.h"
#include "iWorkBase.h"
 

/** 
*  @author      
*  @class       任务线程接口基类 
*  @brief       brief 
*/

class WorkThdBaseImpl;

class WorkThdBase : public IWorkThd
{
	
public:
	WorkThdBase(const std::string& work_type);
	~WorkThdBase() = default;

	void Start() override;

	void Stop() override;

	void AddTask(const BusinessTask& task) override;

	bool TestAddDev(const std::string& devId);

	bool HasDevice(const std::string& devId) const override;

	bool RemoveDevice(const std::string&devId) override;

	void CancelTaskOnDevice(const std::string& devId, bool bStopped) override;

	void CancelAllTasks() override;

	std::string GetWorkType() const override;

	std::vector <DeviceInfo> GetDeviceStatus() const override;

	//void RegisterTaskStatusCallBack(std::function<void(const std::string&, const std::string&, const std::string&)> callback);
	void RegisterTaskStatusCallBack1(std::function<void(const SyncBusinessTask&)> callback);

	void RegisterDeviceStatusCallBack(std::function<void(const DeviceInfo&)> callback);

protected:
	std::unique_ptr<IWorkThd> m_pImpl;
};


class WorkThdBaseImpl : public IWorkThd//, public QObject
{
	//Q_OBJECT
public:

	WorkThdBaseImpl(const std::string& work_type);// , QObject *parent = nullptr);

	~WorkThdBaseImpl();

	void Start() override;

	void Stop() override;

	void AddTask(const BusinessTask& task) override;

	bool HasDevice(const std::string& devId) const override;

	bool RemoveDevice(const std::string&devId) override;

	void CancelTaskOnDevice(const std::string& devId, bool bStopped) override;

	void CancelAllTasks() override;

	std::string GetWorkType() const override;

	std::vector<DeviceInfo> GetDeviceStatus() const override;

	//void RegisterTaskStatusCallBack(std::function<void(const std::string&, const std::string&, const std::string&)> callback) override;
	void RegisterTaskStatusCallBack1(std::function<void(const SyncBusinessTask&)> callback) override;

	void RegisterDeviceStatusCallBack(std::function<void(const DeviceInfo &)> callback) override;


protected:

	// 🔧 模板方法模式 - 主要的运行方法，子类不应重写
	void Run() final;

	// 🔧 模板方法模式 - 钩子方法，子类可重写来自定义行为
	
	/**
	 * @brief 初始化钩子 - 在线程开始时调用
	 * 子类可重写此方法来执行特定的初始化逻辑
	 */
	virtual void OnThreadStart() {}
	
	/**
	 * @brief 线程循环前钩子 - 在每次循环开始时调用
	 * 子类可重写此方法来执行循环前的准备工作
	 * @return true继续循环，false退出线程
	 */
	virtual bool OnBeforeLoop() { return true; }
	
	/**
	 * @brief 任务处理前钩子 - 在处理任务队列前调用
	 * 子类可重写此方法来预处理任务队列
	 */
	virtual void OnBeforeProcessTasks() {}
	
	/**
	 * @brief 任务执行钩子 - 处理单个任务的核心逻辑
	 * 子类必须重写此方法来实现具体的任务处理逻辑
	 * @param task 要处理的业务任务
	 * @return true处理成功，false处理失败
	 */
	virtual bool ProcessTask(const BusinessTask& task) = 0;
	
	/**
	 * @brief 任务处理后钩子 - 在处理完一批任务后调用
	 * 子类可重写此方法来执行清理或统计工作
	 */
	virtual void OnAfterProcessTasks() {}
	
	/**
	 * @brief 线程退出前钩子 - 在线程退出前调用
	 * 子类可重写此方法来执行清理工作
	 */
	virtual void OnThreadExit() {}

	// 🔧 设备状态更新方法
	void OnDeviceStatusUpdate(const DeviceInfo& info);

	// 🔧 任务执行和管理方法 - 使用锁顺序管理器
	virtual void ExecuteTaskAsync(const BusinessTask& task);

	virtual void PerformTaskInThread(const BusinessTask& task);
	virtual void PerformSimulateTaskInThread(const BusinessTask& task);

	// 🔧 任务管理辅助方法
	void CleanupCompletedTasks();
	size_t GetRunningTaskCount();
	size_t GetMaxConcurrentTasks() const;
	void UpdateMaxConcurrentTasks();

	// 🔧 锁管理辅助方法
	/**
	 * @brief 安全获取任务队列锁
	 */
	std::unique_lock<std::mutex> AcquireTaskQueueLock() {
		return std::unique_lock<std::mutex>(m_taskMtx);
	}
	
	/**
	 * @brief 安全获取运行任务锁  
	 */
	std::unique_lock<std::mutex> AcquireRunningTasksLock() {
		return std::unique_lock<std::mutex>(m_runningTasksMtx);
	}


protected:

	std::string m_workType;
	std::atomic<bool> m_bRunning;
	std::thread m_thd;
	std::queue<BusinessTask> m_taskQueue;
	std::mutex m_taskMtx;
	std::condition_variable m_taskCV;
	std::map<std::string, std::shared_ptr<IODeviceBase>> m_devicesMap;


	//std::function<void(const std::string&, const std::string&, const std::string&)> m_taskStatusCallBack;
	std::function<void(const SyncBusinessTask&)> m_taskStatusCallBack1;

	//todo: 使用？
	std::function<void(const DeviceInfo&)> m_deviceStatusCallBack;

	// 1014_新增：并发任务管理
	std::map<std::string, std::shared_ptr<RunningTaskInfo>> m_runningTasks;
	std::mutex m_runningTasksMtx;
	size_t m_maxConcurrentTasks; // 最大并发任务数，等于绑定的设备数量
};

