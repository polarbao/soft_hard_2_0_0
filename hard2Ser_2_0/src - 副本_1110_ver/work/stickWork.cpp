#include "stickWork.h"
#include "global.h"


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
					m_taskStatusCallBack(curTask.proId, startOp, curTask.devId);
					// 异步执行任务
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
				if (m_taskStatusCallBack)
				{
					m_taskStatusCallBack(curTask.proId, curTask.op, curTask.devId);
				}
			}
			lock.lock();


			//// 1014-—之前逻辑
			//LOG_INFO(QString("scan_work_thd processing task: %1 for device %2").arg(QString::fromStdString(curTask.proId)).arg(QString::fromStdString(curTask.devId)));
			//if (m_taskStatusCallBack)
			//{
			//	m_taskStatusCallBack(curTask.proId, curTask.op, curTask.devId);
			//}
			//auto it = m_devicesMap.find(curTask.devId);
			//if (it != m_devicesMap.end())
			//{
			//	try
			//	{	
			//		//执行任务
			//		bool taskSuccess = it->second->PerformTask(curTask);
			//		if (m_taskStatusCallBack)
			//		{
			//			TaskStatus finalStatus = taskSuccess ? TaskStatus::COMPLETED : TaskStatus::CANCELLED;
			//			//设备完成状态改变->空闲态
			//			if (it->second->GetStatus() != DeviceStatus::ERR)
			//			{
			//				it->second->SetStatus(DeviceStatus::IDLE);
			//			}
			//			else
			//			{
			//				DeviceInfo dev;
			//				dev.devId = it->second->GetDeviceID();
			//				dev.devType = it->second->GetDeviceType();
			//				dev.devStatus = it->second->GetStatus();
			//				m_deviceStatusCallBack(dev);
			//			}
			//			//0911 finalStatus -> op(任务操作类型 1开始 2结束 3取消认为，进程重新排队 4终止任务
			//			//完成任务执行
			//			std::string opRes;
			//			if (curTask.op == "2" || it->second->GetIsTaskCancel())
			//			{
			//				opRes = "5";
			//			}
			//			else if (curTask.op == "1")
			//			{
			//				opRes = "3";
			//			}
			//			m_taskStatusCallBack(curTask.proId, opRes, curTask.devId);
			//		}
			//	}
			//	catch (const std::exception& e)
			//	{
			//		LOG_INFO(QString("scan_work_thd: Exception during task execution for task %1: %2").arg(QString::fromStdString(curTask.proId)).arg(QString::fromStdString(e.what())));

			//		if (m_taskStatusCallBack)
			//		{
			//			m_taskStatusCallBack(curTask.proId, curTask.op, curTask.devId);
			//		}
			//	}
			//}
			//else
			//{
			//	LOG_INFO(QString("scan_work_thd: Device %1 not found for task %2").arg(QString::fromStdString(curTask.devId)).arg(QString::fromStdString(curTask.proId)));

			//	if (m_taskStatusCallBack)
			//	{
			//		m_taskStatusCallBack(curTask.proId, curTask.op, curTask.devId);
			//	}
			//}
		}
	}
	// 停止时等待所有任务完成
	while (GetRunningTaskCount() > 0)
	{
		CleanupCompletedTasks();
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}
