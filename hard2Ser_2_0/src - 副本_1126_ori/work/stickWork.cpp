#include "stickWork.h"
#include "global.h"
#include "SingleOSSToken.h"
#include "CommFun.h"


#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonParseError>
#include <QMutexLocker>


//----------------------------StickWorkThd----------------------------------------------
//----------------------------StickWorkThd----------------------------------------------
//----------------------------StickWorkThd----------------------------------------------


StickWorkThd::StickWorkThd()
	: WorkThdBase("scan")
{
	//m_pImpl 是 unique_ptr<IBusinessThread> 类型，可以直接派生Impl
	this->m_pImpl = std::make_unique<StickWorkThdImpl>();
}

void StickWorkThd::AddDevice(const std::shared_ptr<DeviceStick>& dev)
{
	if (auto pImpl = dynamic_cast<StickWorkThdImpl*>(this->m_pImpl.get()))
	{
		pImpl->AddDevice(dev);
	}
	else
	{
		//dev_type_err;
		LOG_INFO("scan_work_thd::addDevice: p_impl_ is not of type scan_work_thd_dImpl. This indicates a logic error.");
	}
}


//----------------------------StickWorkThdImpl----------------------------------------------
//----------------------------StickWorkThdImpl----------------------------------------------
//----------------------------StickWorkThdImpl----------------------------------------------


StickWorkThdImpl::StickWorkThdImpl()
	: WorkThdBaseImpl("scan")
{

}

StickWorkThdImpl::~StickWorkThdImpl()
{

}

void StickWorkThdImpl::AddDevice(const std::shared_ptr<DeviceStick>& dev)
{
	m_devicesMap[dev->GetDeviceID()] = dev;
	dev->RegStatusUpdateCallback([this](const DeviceInfo& info)
	{
		OnDeviceStatusUpdate(info);
	});
	// 更新最大并发任务数
	UpdateMaxConcurrentTasks();
	LOG_INFO(QString("scan_work_thd: Added device %1").arg(dev->GetDeviceID().c_str()));

}

void StickWorkThdImpl::Run()
{
	while (m_bRunning)
	{
		// 清理已完成的任务
		CleanupCompletedTasks();

		std::unique_lock<std::mutex> lock(m_taskMtx);
		m_taskCV.wait_for(lock, std::chrono::milliseconds(100), [this]
		{
			return !m_taskQueue.empty() || !m_bRunning;
		});

		if (!m_bRunning)
		{
			break;
		}


		// 处理队列中的任务，且不超过最大并发数（TODO：后续根据设备数进行修改
		while (!m_taskQueue.empty() && GetRunningTaskCount() < GetMaxConcurrentTasks())
		{
			BusinessTask curTask = m_taskQueue.front();
			m_taskQueue.pop();
			lock.unlock();

			// 检查设备是否存在且可用
			auto device_it = m_devicesMap.find(curTask.devId);
			if (device_it != m_devicesMap.end())
			{
				//LOG_INFO(QString("scan_work_thd processing task: %1 for device %2").arg(QString::fromStdString(curTask.proId)).arg(QString::fromStdString(curTask.devId)));
				// 检查设备是否空闲
				if (device_it->second->GetStatus() == DeviceStatus::IDLE)
				{
					//LOG_INFO(QString("stick_work_thd processing task: %1 for device %2").arg(QString::fromStdString(curTask.proId)).arg(QString::fromStdString(curTask.devId)));
					//准备开始执行任务，同步发生开始任务报文
					auto startOp = "1";
					// 异步执行任务
					SyncBusinessTask taskState;
					taskState.proId = curTask.proId;
					taskState.op = startOp;
					taskState.devId = curTask.devId;
					m_taskStatusCallBack1(taskState);
					ExecuteTaskAsync(curTask);
				}
				else
				{
					// 设备忙碌，重新放入队列
					lock.lock();
					m_taskQueue.push(curTask);
					lock.unlock();
					break; // 等待下次循环
				}
			}
			else
			{
				LOG_INFO(QString("scan_work_thd: Device %1 not found for task %2").arg(QString::fromStdString(curTask.devId)).arg(QString::fromStdString(curTask.proId)));
				if (m_taskStatusCallBack1)
				{
					SyncBusinessTask taskState;
					taskState.proId = curTask.proId;
					taskState.op = curTask.op;
					taskState.devId = curTask.devId;
					m_taskStatusCallBack1(taskState);
				}
			}
			lock.lock();
		}
	}
	// 停止时等待所有任务完成
	while (GetRunningTaskCount() > 0)
	{
		CleanupCompletedTasks();
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}

void StickWorkThdImpl::ExecuteTaskAsync(const BusinessTask& task)
{
	std::lock_guard<std::mutex> lock(m_runningTasksMtx);
	// 创建任务执行信息
	auto task_info = std::make_shared<RunningTaskInfo>(task);
	// 创建并启动任务执行线程
	// 针对任务进行处理，判断是模拟数据处理还是真实数据处理
	if (!g_simulateReturnData)
	{	//真实数据
		task_info->task_thread = std::make_shared<std::thread>(&StickWorkThdImpl::PerformTaskInThread, this, task);
	}
	else
	{	//模拟数据
		task_info->task_thread = std::make_shared<std::thread>(&StickWorkThdImpl::PerformSimulateTaskInThread, this, task);
	}
	// 添加到正在运行的任务列表
	m_runningTasks[task.proId] = task_info;

	LOG_INFO(QString("Started async task %1 for device %2 in %3 thread")
		.arg(QString::fromStdString(task.proId))
		.arg(QString::fromStdString(task.devId))
		.arg(QString::fromStdString(m_workType)));
}



void StickWorkThdImpl::PerformTaskInThread(const BusinessTask& task)
{
	LOG_INFO(QString(u8"贴合业务线程处理任务: %1 for device %2")
		.arg(QString::fromStdString(task.proId))
		.arg(QString::fromStdString(task.devId)));

	PerformSimulateTaskInThread(task);

	LOG_INFO(QString(u8"贴合业务线程处理任务: %1 for device %2，完成任务操作，返回服务器信息。")
		.arg(QString::fromStdString(task.proId))
		.arg(QString::fromStdString(task.devId)));
}

void StickWorkThdImpl::PerformSimulateTaskInThread(const BusinessTask& task)
{
	// 其中包含开始任务处理报文，将任务信息发送至相机软件进行后续处理
	try
	{
		LOG_INFO(QString(u8"贴合业务线程处理任务_模拟数据: %1 for device %2")
			.arg(QString::fromStdString(task.proId))
			.arg(QString::fromStdString(task.devId)));

		// 假数据处理逻辑 
		HandleSimulateData(task);
	}
	catch (const std::exception& e)
	{
		LOG_INFO(QString(u8"贴合任务执行异常: %1").arg(e.what()));
	}
}

void StickWorkThdImpl::HandleSimulateData(const BusinessTask& task)
{
	/*
	1. 复制当前文件夹
	2. 将当前文件夹重命名
	3. 提取当前文件夹中数据
	4. 调用文件夹
	*/
	auto curTimerStr = QString::fromStdString(CommFun::GetInstance().GetCurrentTimeStr()) + "_" + QString::fromStdString(task.proId);
	auto downFolderPath = QCoreApplication::applicationDirPath() + QDir::separator() + QString("simulate_scan_data") + QDir::separator() + \
		QString("down_file") + QDir::separator() + curTimerStr;
	std::vector<std::string> vURLData;
	std::string retInfo;
	// 获取源文件夹中所有条目（文件和子文件夹）
	auto ret = SingleOSSToken::GetInstance().DownloadSingleFile(task.data, retInfo, downFolderPath.toStdString());

	// 设置一次性定时器：延迟 20000ms（20秒）后执行操作
	int delayMs = 20000;
	QTimer::singleShot(delayMs, [ret]()
	{
		LOG_INFO(QString(u8"制作业务线程定时器到期，已完成下载文件操作，操作结果为%1").arg(ret));
	});
	OnManuTaskFinished();
	LOG_INFO(QString(u8"制作业务线程处理任务_模拟数据:: %1 for device %2，完成任务操作，返回服务器信息。")
		.arg(QString::fromStdString(task.proId))
		.arg(QString::fromStdString(task.devId)));
}

void StickWorkThdImpl::OnManuTaskFinished()
{

}

void StickWorkThdImpl::UpdateDeviceMapStatus(const std::string& deviceId, DeviceStatus status)
{
	//使用基类的m_taskMtx保护m_devicesMap的访问，避免并发访问问题
	std::lock_guard<std::mutex> lock(m_taskMtx);
	auto it = m_devicesMap.find(deviceId);
	if (it != m_devicesMap.end())
	{
		it->second->SetStatus(status);
	}
}
