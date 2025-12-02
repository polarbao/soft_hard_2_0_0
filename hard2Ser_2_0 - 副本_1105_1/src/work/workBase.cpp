#include "workBase.h"

#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonParseError>
#include <QMutexLocker>

#include "global.h"
#include <stdexcept>
#include <future>
#include <chrono>


WorkThdBase::WorkThdBase(const std::string& work_type)
	: m_pImpl(nullptr)
{

}

void WorkThdBase::Start()
{
	if (m_pImpl)
	{
		m_pImpl->Start();
	}
}

void WorkThdBase::Stop()
{
	if (m_pImpl)
	{
		m_pImpl->Stop();
	}

}

void WorkThdBase::AddTask(const BusinessTask& task)
{
	if (m_pImpl)
	{
		m_pImpl->AddTask(task);
	}
}

bool WorkThdBase::HasDevice(const std::string& devId) const
{
	return m_pImpl ? m_pImpl->HasDevice(devId) : false;
}

bool WorkThdBase::RemoveDevice(const std::string&devId)
{
	return m_pImpl ? m_pImpl->RemoveDevice(devId) : false;
}

void WorkThdBase::CancelTaskOnDevice(const std::string& devId, bool bStopped/*=false*/)
{
	if (m_pImpl)
	{
		m_pImpl->CancelTaskOnDevice(devId, bStopped);
	}
}

void WorkThdBase::CancelAllTasks()
{
	if (m_pImpl)
	{
		m_pImpl->CancelAllTasks();
	}
}

std::string WorkThdBase::GetWorkType() const
{
	if (m_pImpl)
	{
		return m_pImpl->GetWorkType();
	}
	return "";
}

std::vector <DeviceInfo> WorkThdBase::GetDeviceStatus() const
{
	if (m_pImpl)
	{
		return m_pImpl->GetDeviceStatus();
	}
	return {};
}

void WorkThdBase::RegisterTaskStatusCallBack(std::function<void(const std::string&, const std::string&, const std::string&)> callback)
{
	if (m_pImpl)
	{
		m_pImpl->RegisterTaskStatusCallBack(std::move(callback));
	}
}

void WorkThdBase::RegisterDeviceStatusCallBack(std::function<void(const DeviceInfo&)> callback)
{
	if (m_pImpl)
	{
		m_pImpl->RegisterDeviceStatusCallBack(std::move(callback));
	}
}



//----------------------------WorkThdBaseImpl----------------------------------------------
//----------------------------WorkThdBaseImpl----------------------------------------------
//----------------------------WorkThdBaseImpl----------------------------------------------


WorkThdBaseImpl::WorkThdBaseImpl(const std::string& work_type)
	: m_workType(work_type)
	, m_bRunning(false)
	, m_maxConcurrentTasks(1)
{
	
}

WorkThdBaseImpl::~WorkThdBaseImpl()
{
	Stop();

	// ȷ�����������̶߳������
	std::lock_guard<std::mutex> lock(m_runningTasksMtx);
	for (auto& pair : m_runningTasks) 
	{
		if (pair.second->task_thread && pair.second->task_thread->joinable()) 
		{
			pair.second->task_thread->join();
		}
	}
	m_runningTasks.clear();
}

void WorkThdBaseImpl::Start()
{
	if (!m_bRunning)
	{
		//m_bRunning.store(true);
		m_bRunning = true;
		m_thd = std::thread(&WorkThdBaseImpl::Run, this);
		LOG_INFO(QString("Business thread %1 started.").arg(m_workType.c_str()));

	}
}

void WorkThdBaseImpl::Stop()
{
	if (m_bRunning)
	{
		m_bRunning = false;
		m_taskCV.notify_one();
		if (m_thd.joinable())
		{
			m_thd.join();
		}
		LOG_INFO(QString("Business thread %1 stopped.").arg(QString::fromStdString(m_workType)));

	}
}

void WorkThdBaseImpl::AddTask(const BusinessTask& task)
{
	std::lock_guard<std::mutex> locker(m_taskMtx);
	m_taskQueue.push(task);
	m_taskCV.notify_one();   
	LOG_INFO(QString("Added task %1 to %2 business thread.")
		.arg(QString::fromStdString(task.proId))
		.arg(QString::fromStdString(m_workType)));

}



bool WorkThdBaseImpl::HasDevice(const std::string& devId) const
{
	auto ret = m_devicesMap.find(devId) != m_devicesMap.end();
	return ret;
}

bool WorkThdBaseImpl::RemoveDevice(const std::string&devId)
{
	std::lock_guard<std::mutex> lock(m_taskMtx);
	auto it = m_devicesMap.find(devId);
	if (it != m_devicesMap.end())
	{
		//Note���жϵ�ǰ�豸�Ƿ����У�ȡ����ǰ����
		it->second->CancelCurrentTask(false);
		m_devicesMap.erase(it);
		LOG_INFO(QString("work_thd_moudle thd_base_unit, remoce_cur_dev, dev_id = %1").arg(QString::fromStdString(devId)));
		return true;
	}
	return false;
}

void WorkThdBaseImpl::CancelTaskOnDevice(const std::string& devId, bool bStopped/*=false*/)
{
	auto it = m_devicesMap.find(devId);
	if (it != m_devicesMap.end()) 
	{
		it->second->CancelCurrentTask(bStopped);
		LOG_INFO(QString("Cancelled task on device %1 in %2 business thread.")
			.arg(QString::fromStdString(devId))
			.arg(QString::fromStdString(m_workType)));
	}
	else 
	{
		LOG_INFO(QString("Device %1 not found in %2 business thread.")
			.arg(devId.c_str())
			.arg(m_workType.c_str()));

	}
}

void WorkThdBaseImpl::CancelAllTasks() 
{
	for (const auto& pair : m_devicesMap) 
	{
		pair.second->CancelCurrentTask(false);
	}
	LOG_INFO(QString("Cancelled all tasks in %1 business thread.").arg(QString::fromStdString(m_workType)));

}

std::string WorkThdBaseImpl::GetWorkType() const
{
	return m_workType;
}

std::vector<DeviceInfo> WorkThdBaseImpl::GetDeviceStatus() const
{
	std::vector<DeviceInfo> devVec;
	for (auto& itDev : m_devicesMap)
	{
		DeviceInfo info;
		info.devId = itDev.second->GetDeviceID();
		info.devType = itDev.second->GetDeviceType();
		info.devStatus = itDev.second->GetStatus();
		devVec.push_back(info);
	}
	return devVec;
}

void WorkThdBaseImpl::RegisterTaskStatusCallBack(std::function<void(const std::string&, const std::string&, const std::string&)> callback)
{
	m_taskStatusCallBack = std::move(callback);
}

void WorkThdBaseImpl::RegisterDeviceStatusCallBack(std::function<void(const DeviceInfo &)> callback)
{
	m_deviceStatusCallBack = std::move(callback);
}

void WorkThdBaseImpl::Run()
{
	while (m_bRunning)
	{


	}
}

void WorkThdBaseImpl::OnDeviceStatusUpdate(const DeviceInfo& info)
{
	if (m_deviceStatusCallBack)
	{
		m_deviceStatusCallBack(info);
	}
}

void WorkThdBaseImpl::ExecuteTaskAsync(const BusinessTask& task)
{
	std::lock_guard<std::mutex> lock(m_runningTasksMtx);
	
	// ✅ 检查是否超过最大并发任务数
	if (m_runningTasks.size() >= m_maxConcurrentTasks) {
		LOG_INFO(QString("Maximum concurrent tasks reached (%1), cannot start new task %2")
			.arg(m_maxConcurrentTasks)
			.arg(QString::fromStdString(task.proId)));
		return;
	}
	
	// ✅ 检查任务是否已存在
	if (m_runningTasks.find(task.proId) != m_runningTasks.end()) {
		LOG_INFO(QString("Task %1 already running, skipping duplicate")
			.arg(QString::fromStdString(task.proId)));
		return;
	}
	
	try {
		// ✅ 创建任务执行信息
		auto task_info = std::make_shared<RunningTaskInfo>(task);
		
		// ✅ 安全地创建线程
		task_info->task_thread = std::make_shared<std::thread>(
			&WorkThdBaseImpl::PerformTaskInThread, this, task);
			
		// ✅ 验证线程创建成功
		if (!task_info->task_thread || !task_info->task_thread->joinable()) {
			LOG_INFO(QString("Failed to create thread for task %1")
				.arg(QString::fromStdString(task.proId)));
			return;
		}
		
		// ✅ 添加到运行任务列表
		m_runningTasks[task.proId] = task_info;
		
		LOG_INFO(QString("Started async task %1 for device %2 in %3 thread (running: %4/%5)")
			.arg(QString::fromStdString(task.proId))
			.arg(QString::fromStdString(task.devId))
			.arg(QString::fromStdString(m_workType))
			.arg(m_runningTasks.size())
			.arg(m_maxConcurrentTasks));
			
	} catch (const std::exception& e) {
		LOG_INFO(QString("Exception creating task thread for %1: %2")
			.arg(QString::fromStdString(task.proId))
			.arg(e.what()));
	}
}

void WorkThdBaseImpl::PerformTaskInThread(const BusinessTask& task)
{
	try {
		LOG_INFO(QString("%1 thread processing task: %2 for device %3")
			.arg(QString::fromStdString(m_workType))
			.arg(QString::fromStdString(task.proId))
			.arg(QString::fromStdString(task.devId)));

		// ✅ 验证任务在运行列表中
		{
			std::lock_guard<std::mutex> lock(m_runningTasksMtx);
			auto task_it = m_runningTasks.find(task.proId);
			if (task_it == m_runningTasks.end()) {
				LOG_INFO(QString("Task %1 not found in running tasks, aborting")
					.arg(QString::fromStdString(task.proId)));
				return;
			}
		}

	/*
		//opΪ1ʱ����������������opRes�ϱ�Ϊ3
		//opΪ1ʱ���豸���ϣ�opRes�ϱ�Ϊ4

		//opΪ2ʱ��ȡ������opRes�ϱ�Ϊ5
	*/
	if (m_taskStatusCallBack) 
	{
		//m_taskStatusCallBack(task.proId, TaskStatus::IN_PROGRESS, task.devId);
		m_taskStatusCallBack(task.proId, task.op, task.devId);

	}
	std::string opRes;
	auto it = m_devicesMap.find(task.devId);
	if (it != m_devicesMap.end())
	{
		bool taskSuccess = it->second->PerformTask(task); // ִ������
		if (m_taskStatusCallBack) 
		{

			TaskStatus finalStatus = taskSuccess ? TaskStatus::COMPLETED : TaskStatus::CANCELLED;
			//�豸���״̬�ı�->����̬
			//0926: ȡ������ʱ���ж��豸�Ƿ�Ϊ����״̬����������豸״̬ͬ�������������豸����״̬
			if (it->second->GetStatus() != DeviceStatus::ERR)
			{
				it->second->SetStatus(DeviceStatus::IDLE);
			}
			else
			{
				DeviceInfo dev;
				dev.devId = it->second->GetDeviceID();
				dev.devType = it->second->GetDeviceType();
				dev.devStatus = it->second->GetStatus();
				m_deviceStatusCallBack(dev);
			}
			//0911 finalStatus -> op(����������� 1��ʼ 2���� 3ȡ����Ϊ�����������Ŷ� 4��ֹ����
			//�������ִ��
			if (task.op == "2" && it->second->GetIsTaskCancel())
			{
				opRes = "5";
			}
			else if (task.op == "1")
			{
				//opΪ1ʱ����������������opRes�ϱ�Ϊ3
				//opΪ1ʱ���豸���ϣ�opRes�ϱ�Ϊ4
				if (it->second->GetIsTaskCancel())
				{
					opRes = "4";
				}
				else
				{
					opRes = "3";
				}
				//opRes = it->second->GetIsTaskCancel() ��"4": "3";
			}
			//������ɣ����ͻظ�����
			//m_taskStatusCallBack(task.proId, TaskStatus::COMPLETED, task.devId);
			m_taskStatusCallBack(task.proId, opRes, task.devId);
		}
	}
	else 
	{
		//hloge("%s thread: Device %s not found for task %s",	business_type_.c_str(), task.deviceId.c_str(), task.taskId.c_str());
		if (m_taskStatusCallBack) 
		{
			opRes = "4";
			//m_taskStatusCallBack(task.proId, TaskStatus::CANCELLED, task.devId);
			m_taskStatusCallBack(task.proId, opRes, task.devId);
		}
	}

		// ✅ 任务处理完成后的清理工作
	} catch (const std::exception& e) {
		LOG_INFO(QString("Exception in task thread %1: %2")
			.arg(QString::fromStdString(task.proId))
			.arg(e.what()));
	}

	// ✅ 安全地标记任务完成
	try {
		std::lock_guard<std::mutex> lock(m_runningTasksMtx);
		auto task_it = m_runningTasks.find(task.proId);
		if (task_it != m_runningTasks.end()) {
			task_it->second->is_running = false;
			LOG_INFO(QString("Task %1 marked as completed")
				.arg(QString::fromStdString(task.proId)));
		}
	} catch (const std::exception& e) {
		LOG_INFO(QString("Exception marking task %1 as completed: %2")
			.arg(QString::fromStdString(task.proId))
			.arg(e.what()));
	}
}

void WorkThdBaseImpl::CleanupCompletedTasks()
{
	std::lock_guard<std::mutex> lock(m_runningTasksMtx);
	
	auto it = m_runningTasks.begin();
	while (it != m_runningTasks.end()) 
	{
		try {
			// ✅ 安全检查任务状态和线程有效性
			if (!it->second->is_running && 
				it->second->task_thread && 
				it->second->task_thread->joinable()) 
			{
				it->second->task_thread->join();
				LOG_INFO(QString("Cleaned up completed task: %1")
					.arg(QString::fromStdString(it->first)));
				it = m_runningTasks.erase(it);
			}
			else if (!it->second->is_running && 
					 (!it->second->task_thread || !it->second->task_thread->joinable())) 
			{
				// ✅ 处理无效线程的情况
				LOG_INFO(QString("Removing invalid task thread: %1")
					.arg(QString::fromStdString(it->first)));
				it = m_runningTasks.erase(it);
			}
			else 
			{
				++it;
			}
		} catch (const std::exception& e) {
			LOG_INFO(QString("Exception during task cleanup for %1: %2")
				.arg(QString::fromStdString(it->first))
				.arg(e.what()));
			// ✅ 异常时也要清理任务
			it = m_runningTasks.erase(it);
		}
	}
}

size_t WorkThdBaseImpl::GetRunningTaskCount()
{
	std::lock_guard<std::mutex> lock(m_runningTasksMtx);
	return m_runningTasks.size();
}

size_t WorkThdBaseImpl::GetMaxConcurrentTasks() const
{
	return m_maxConcurrentTasks;
}

void WorkThdBaseImpl::UpdateMaxConcurrentTasks()
{
	m_maxConcurrentTasks = m_devicesMap.size();

	LOG_INFO(QString("%1 thread: Updated max concurrent tasks to %2 (based on %3 devices)")
		.arg(QString::fromStdString(m_workType))
		.arg(QString::number(m_maxConcurrentTasks))
		.arg(QString::number(m_devicesMap.size())));
}
