#include "scanWork.h"
#include "global.h"


#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonParseError>
#include <QMutexLocker>




ScanWorkThd::ScanWorkThd()
	: WorkThdBase("scan")
{
	//m_pImpl �� unique_ptr<IBusinessThread> ���ͣ�����ֱ������Impl
	this->m_pImpl = std::make_unique<ScanWorkThdImpl>();
}

void ScanWorkThd::AddDevice(const std::shared_ptr<DeviceScan>& dev)
{
	if (auto pImpl = dynamic_cast<ScanWorkThdImpl*>(this->m_pImpl.get()))
	{
		pImpl->AddDevice(dev);
	}
	else
	{
		//dev_type_err;
		LOG_INFO(QString("scan_work_thd::addDevice: p_impl_ is not of type scan_work_thd_dImpl. This indicates a logic error."));
	}
}


//----------------------------ScanWorkThdImpl----------------------------------------------
//----------------------------ScanWorkThdImpl----------------------------------------------
//----------------------------ScanWorkThdImpl----------------------------------------------

ScanWorkThdImpl::ScanWorkThdImpl()
	: WorkThdBaseImpl("scan")
{
	// 初始化相机设备ID集合（可根据配置文件或数据库配置）
	m_cameraDeviceIds.insert("100001"); // 相机设备ID
	
	// 连接相机TCP管理器信号
	CameraTcpManager& cameraMgr = CameraTcpManager::GetInstance();
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraConnected,
	        this, &ScanWorkThdImpl::OnCameraConnected);
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraDisconnected,
	        this, &ScanWorkThdImpl::OnCameraDisconnected);
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraTaskFinished,
	        this, &ScanWorkThdImpl::OnCameraTaskFinished);
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraTaskError,
	        this, &ScanWorkThdImpl::OnCameraTaskError);
	
	LOG_INFO("扫描业务线程已连接相机TCP管理器");
}

ScanWorkThdImpl::~ScanWorkThdImpl()
{
	// 清理相机任务状态
	std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
	m_cameraRunningTasks.clear();
}

void ScanWorkThdImpl::AddDevice(const std::shared_ptr<DeviceScan>& dev)
{
	m_devicesMap[dev->GetDeviceID()] = dev;
	dev->RegStatusUpdateCallback([this](const DeviceInfo& info)
	{
		OnDeviceStatusUpdate(info);
	});
	auto a = dev->GetDeviceID();
	auto size = m_devicesMap.size();
	// ������󲢷�������
	UpdateMaxConcurrentTasks();
	LOG_INFO(QString("scan_work_thd: Added device %1").arg(dev->GetDeviceID().c_str()));
}

void ScanWorkThdImpl::Run()
{
	while (m_bRunning)
	{
		// ��������ɵ�����
		CleanupCompletedTasks();

		std::unique_lock<std::mutex> lock(m_taskMtx);
		m_taskCV.wait_for(lock, std::chrono::milliseconds(100),	[this]
		{
			return !m_taskQueue.empty() || !m_bRunning;
		});

		if (!m_bRunning)
		{
			break;
		}

		// ���������е������Ҳ�������󲢷�����TODO�����������豸�������޸�
		while (!m_taskQueue.empty() && GetRunningTaskCount() < GetMaxConcurrentTasks()) 
		{
			BusinessTask curTask = m_taskQueue.front();
			m_taskQueue.pop();
			lock.unlock();

			LOG_INFO(QString("scan_work_thd processing task: %1 for device %2").arg(QString::fromStdString(curTask.proId)).arg(QString::fromStdString(curTask.devId)));
			// ����豸�Ƿ�����ҿ���
			auto device_it = m_devicesMap.find(curTask.devId);
			if (device_it != m_devicesMap.end()) 
			{
				// ����豸�Ƿ����
				if (device_it->second->GetStatus() == DeviceStatus::IDLE) 
				{
					//׼����ʼִ������ͬ��������ʼ������
					auto startOp = "1";
					m_taskStatusCallBack(curTask.proId, startOp, curTask.devId);
					// �첽ִ������
					ExecuteTaskAsync(curTask);
				}
				else 
				{
					// �豸æµ�����·������
					lock.lock();
					m_taskQueue.push(curTask);
					lock.unlock();
					break; // �ȴ��´�ѭ��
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

			//// 1014-��֮ǰ�߼�
			//LOG_INFO(QString("scan_work_thd processing task: %1 for device %2").arg(QString::fromStdString(curTask.proId)).arg(QString::fromStdString(curTask.devId)));
			//if (m_taskStatusCallBack)
			//{
			//	//׼����ʼִ������ͬ��������ʼ������
			//	auto startOp = "1";
			//	m_taskStatusCallBack(curTask.proId, startOp, curTask.devId);
			//}
			//auto it = m_devicesMap.find(curTask.devId);
			//if (it != m_devicesMap.end())
			//{
			//	try
			//	{	
			//		//ִ������
			//		bool taskSuccess = it->second->PerformTask(curTask);
			//		if (m_taskStatusCallBack)
			//		{
			//			TaskStatus finalStatus = taskSuccess ? TaskStatus::COMPLETED : TaskStatus::CANCELLED;
			//			//�豸���״̬�ı�->����̬
			//			//0926: ȡ������ʱ���ж��豸�Ƿ�Ϊ����״̬����������豸״̬ͬ�������������豸����״̬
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
			//			//0911 finalStatus -> op(����������� 1��ʼ 2���� 3ȡ����Ϊ�����������Ŷ� 4��ֹ����
			//			//�������ִ��
			//			std::string opRes;
			//			if (curTask.op == "2" && it->second->GetIsTaskCancel())
			//			{
			//				opRes = "5";
			//			}
			//			else if (curTask.op == "1")
			//			{
			//				//opΪ1ʱ����������������opRes�ϱ�Ϊ3
			//				//opΪ1ʱ���豸���ϣ�opRes�ϱ�Ϊ4
			//				if (it->second->GetIsTaskCancel())
			//				{
			//					opRes = "4";
			//				}
			//				else
			//				{
			//					opRes = "3";
			//				}
			//				//opRes = it->second->GetIsTaskCancel() ��"4": "3";
			//			}
			//			//������ɣ����ͻظ�����
			//			m_taskStatusCallBack(curTask.proId, opRes, curTask.devId);
			//		}
			//	}
			//	catch (const std::exception& e)
			//	{
			//		LOG_INFO(QString("scan_work_thd: Exception during task execution for task %1: %2").arg(curTask.proId.c_str()).arg(e.what()));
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

	// ֹͣʱ�ȴ������������
	while (GetRunningTaskCount() > 0) 
	{
		CleanupCompletedTasks();
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}

void ScanWorkThdImpl::PerformTaskInThread(const BusinessTask& task)
{
	try {
		LOG_INFO(QString("扫描业务线程处理任务: %1 for device %2")
		    .arg(QString::fromStdString(task.proId))
		    .arg(QString::fromStdString(task.devId)));
		
		// 检查是否为相机设备
		if (IsCameraDevice(task.devId)) {
			LOG_INFO(QString("检测到相机设备任务: Device=%1, Task=%2")
			    .arg(QString::fromStdString(task.devId))
			    .arg(QString::fromStdString(task.proId)));
			
			// 发送任务到相机设备
			if (SendTaskToCamera(task)) {
				LOG_INFO(QString("任务已发送到相机设备: %1").arg(QString::fromStdString(task.devId)));
			} else {
				LOG_INFO(QString("发送任务到相机设备失败: %1").arg(QString::fromStdString(task.devId)));
				
				// 任务发送失败，回调任务状态
				if (m_taskStatusCallBack) {
					m_taskStatusCallBack(task.proId, "4", task.devId); // 4表示终止服务
				}
			}
			return;
		}
		
		// 调用基类的实现处理本地设备
		WorkThdBaseImpl::PerformTaskInThread(task);
		
	} catch (const std::exception& e) {
		LOG_INFO(QString("扫描任务执行异常: %1").arg(e.what()));
	}
}

// 相机TCP管理器事件处理
void ScanWorkThdImpl::OnCameraConnected(const std::string& deviceId)
{
	LOG_INFO(QString("相机设备连接: %1").arg(QString::fromStdString(deviceId)));
	
	// 更新设备状态为在线
	if (m_deviceStatusCallBack) {
		DeviceInfo deviceInfo;
		deviceInfo.devId = deviceId;
		deviceInfo.devType = 1; // 扫描设备类型
		deviceInfo.devStatus = DeviceStatus::IDLE; // 空闲状态
		m_deviceStatusCallBack(deviceInfo);
	}
}

void ScanWorkThdImpl::OnCameraDisconnected(const std::string& deviceId)
{
	LOG_INFO(QString("相机设备断开: %1").arg(QString::fromStdString(deviceId)));
	
	// 清理该设备的运行任务
	{
		std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
		auto it = m_cameraRunningTasks.find(deviceId);
		if (it != m_cameraRunningTasks.end()) {
			std::string taskId = it->second;
			m_cameraRunningTasks.erase(it);
			
			// 回调任务失败状态
			if (m_taskStatusCallBack) {
				m_taskStatusCallBack(taskId, "4", deviceId); // 4表示终止服务
			}
		}
	}
	
	// 更新设备状态为离线
	if (m_deviceStatusCallBack) {
		DeviceInfo deviceInfo;
		deviceInfo.devId = deviceId;
		deviceInfo.devType = 1; // 扫描设备类型
		deviceInfo.devStatus = DeviceStatus::OFFLINE; // 离线状态
		m_deviceStatusCallBack(deviceInfo);
	}
}

void ScanWorkThdImpl::OnCameraTaskFinished(const std::string& deviceId, const std::vector<CameraScanData>& scanData)
{
	LOG_INFO(QString("相机任务完成: Device=%1, 数据条数=%2")
	    .arg(QString::fromStdString(deviceId)).arg(scanData.size()));
	
	// 获取正在运行的任务ID
	std::string taskId;
	{
		std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
		auto it = m_cameraRunningTasks.find(deviceId);
		if (it != m_cameraRunningTasks.end()) {
			taskId = it->second;
			m_cameraRunningTasks.erase(it);
		}
	}
	
	if (!taskId.empty()) {
		// 处理扫描结果数据
		ProcessCameraScanData(BusinessTask{}, scanData);
		
		// 回调任务完成状态
		if (m_taskStatusCallBack) {
			m_taskStatusCallBack(taskId, "3", deviceId); // 3表示完成
		}
		
		// 更新设备状态为空闲
		if (m_deviceStatusCallBack) {
			DeviceInfo deviceInfo;
			deviceInfo.devId = deviceId;
			deviceInfo.devType = 1; // 扫描设备类型
			deviceInfo.devStatus = DeviceStatus::IDLE; // 空闲状态
			m_deviceStatusCallBack(deviceInfo);
		}
	}
}

void ScanWorkThdImpl::OnCameraTaskError(const std::string& deviceId, const std::string& errorMsg)
{
	LOG_INFO(QString("相机任务错误: Device=%1, Error=%2")
	    .arg(QString::fromStdString(deviceId)).arg(QString::fromStdString(errorMsg)));
	
	// 获取正在运行的任务ID
	std::string taskId;
	{
		std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
		auto it = m_cameraRunningTasks.find(deviceId);
		if (it != m_cameraRunningTasks.end()) {
			taskId = it->second;
			m_cameraRunningTasks.erase(it);
		}
	}
	
	if (!taskId.empty()) {
		// 回调任务失败状态
		if (m_taskStatusCallBack) {
			m_taskStatusCallBack(taskId, "4", deviceId); // 4表示终止服务
		}
		
		// 更新设备状态为错误
		if (m_deviceStatusCallBack) {
			DeviceInfo deviceInfo;
			deviceInfo.devId = deviceId;
			deviceInfo.devType = 1; // 扫描设备类型
			deviceInfo.devStatus = DeviceStatus::ERR; // 错误状态
			m_deviceStatusCallBack(deviceInfo);
		}
	}
}

// 相机设备处理方法
bool ScanWorkThdImpl::IsCameraDevice(const std::string& deviceId) const
{
	return m_cameraDeviceIds.find(deviceId) != m_cameraDeviceIds.end();
}

bool ScanWorkThdImpl::SendTaskToCamera(const BusinessTask& task)
{
	CameraTcpManager& cameraMgr = CameraTcpManager::GetInstance();
	
	// 检查相机是否在线
	if (!cameraMgr.IsCameraOnline(task.devId)) {
		LOG_INFO(QString("相机设备不在线: %1").arg(QString::fromStdString(task.devId)));
		return false;
	}
	
	// 检查是否已有任务在运行
	if (IsCameraTaskRunning(task.devId)) {
		LOG_INFO(QString("相机设备正在执行其他任务: %1").arg(QString::fromStdString(task.devId)));
		return false;
	}
	
	// 发送任务开始报文
	bool success = cameraMgr.SendTaskStartToCamera(task.devId);
	
	if (success) {
		// 记录任务运行状态
		SetCameraTaskRunning(task.devId, task.proId, true);
		
		// 更新设备状态为忙碌
		if (m_deviceStatusCallBack) {
			DeviceInfo deviceInfo;
			deviceInfo.devId = task.devId;
			deviceInfo.devType = 1; // 扫描设备类型
			deviceInfo.devStatus = DeviceStatus::BUSY; // 忙碌状态
			m_deviceStatusCallBack(deviceInfo);
		}
	}
	
	return success;
}

void ScanWorkThdImpl::ProcessCameraScanData(const BusinessTask& task, const std::vector<CameraScanData>& scanData)
{
	// 序列化扫描结果数据
	std::string serializedData = SerializeCameraScanResults(scanData);
	
	LOG_INFO(QString("相机扫描数据序列化完成，数据大小: %1 bytes").arg(serializedData.size()));
	
	// 这里可以将序列化后的数据发送到服务器
	// 例如通过HTTP或WebSocket发送到服务器
	// 具体实现根据项目需求调整
}

std::string ScanWorkThdImpl::SerializeCameraScanResults(const std::vector<CameraScanData>& scanData)
{
	nlohmann::json resultJson;
	resultJson["scan_count"] = scanData.size();
	resultJson["scan_data"] = nlohmann::json::array();
	
	for (const auto& data : scanData) {
		nlohmann::json dataItem;
		dataItem["data_id"] = data.data_id;
		dataItem["data_path"] = data.data_path;
		dataItem["data_format"] = data.data_format;
		resultJson["scan_data"].push_back(dataItem);
	}
	
	resultJson["timestamp"] = std::chrono::duration_cast<std::chrono::milliseconds>(
	    std::chrono::system_clock::now().time_since_epoch()).count();
	
	return resultJson.dump();
}

void ScanWorkThdImpl::SetCameraTaskRunning(const std::string& deviceId, const std::string& taskId, bool running)
{
	std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
	
	if (running) {
		m_cameraRunningTasks[deviceId] = taskId;
	} else {
		m_cameraRunningTasks.erase(deviceId);
	}
}

bool ScanWorkThdImpl::IsCameraTaskRunning(const std::string& deviceId) const
{
	std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
	return m_cameraRunningTasks.find(deviceId) != m_cameraRunningTasks.end();
}
