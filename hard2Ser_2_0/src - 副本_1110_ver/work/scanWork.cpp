#include "scanWork.h"
#include "global.h"

#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonParseError>
#include <QMutexLocker>
#include <chrono>
#include <nlohmann/json.hpp>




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
	
	// 初始化统一通信管理器（扫描业务专用）
	InitializeUnifiedCommunication();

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

	LOG_INFO("扫描业务线程已连接相机TCP管理器和统一通信管理器");
}

ScanWorkThdImpl::~ScanWorkThdImpl()
{
	// 清理相机任务状态
	std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
	m_cameraRunningTasks.clear();
	
	// 清理缓存消息
	std::lock_guard<std::mutex> cacheLock(m_cacheMutex);
	std::queue<std::pair<std::string, std::string>> empty;
	m_cachedMessages.swap(empty);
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

			// ����豸�Ƿ�����ҿ���
			auto device_it = m_devicesMap.find(curTask.devId);
			if (device_it != m_devicesMap.end()) 
			{

				// ����豸�Ƿ����
				if (device_it->second->GetStatus() == DeviceStatus::IDLE) 
				{
					//LOG_INFO(QString("scan_work_thd processing task: %1 for device %2").arg(QString::fromStdString(curTask.proId)).arg(QString::fromStdString(curTask.devId)));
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
	try 
	{
		LOG_INFO(QString("ɨ��ҵ���̴߳�������: %1 for device %2")
			.arg(QString::fromStdString(task.proId))
			.arg(QString::fromStdString(task.devId)));

		// ����Ƿ�Ϊ����豸
		if (IsCameraDevice(task.devId)) 
		{
			LOG_INFO(QString("��⵽����豸����: Device=%1, Task=%2")
				.arg(QString::fromStdString(task.devId))
				.arg(QString::fromStdString(task.proId)));

			// ������������豸
			if (SendTaskToCamera(task)) 
			{
				LOG_INFO(QString("�����ѷ��͵�����豸: %1").arg(QString::fromStdString(task.devId)));
			}
			else 
			{
				LOG_INFO(QString("������������豸ʧ��: %1").arg(QString::fromStdString(task.devId)));

				// ������ʧ�ܣ��ص�����״̬
				if (m_taskStatusCallBack) {
					m_taskStatusCallBack(task.proId, "4", task.devId); // 4��ʾ��ֹ����
				}
			}
			return;
		}

		// ���û����ʵ�ִ��������豸
		WorkThdBaseImpl::PerformTaskInThread(task);

	}
	catch (const std::exception& e) {
		LOG_INFO(QString("ɨ������ִ���쳣: %1").arg(e.what()));
	}
}


// ���TCP�������¼�����
void ScanWorkThdImpl::OnCameraConnected(const std::string& deviceId)
{
	LOG_INFO(QString("相机设备连接: %1").arg(QString::fromStdString(deviceId)));

	// 更新设备状态为在线
	if (m_deviceStatusCallBack) 
	{
		DeviceInfo deviceInfo;
		deviceInfo.devId = deviceId;
		deviceInfo.devType = 1; // 扫描设备类型
		deviceInfo.devStatus = DeviceStatus::IDLE; // 空闲状态
		m_deviceStatusCallBack(deviceInfo);
	}
	
	// 相机重新连接时，处理缓存的消息
	ProcessCachedCameraMessages();
}


void ScanWorkThdImpl::OnCameraDisconnected(const std::string& deviceId)
{
	LOG_INFO(QString("����豸�Ͽ�: %1").arg(QString::fromStdString(deviceId)));

	// �������豸����������
	{
		std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
		auto it = m_cameraRunningTasks.find(deviceId);
		if (it != m_cameraRunningTasks.end()) {
			std::string taskId = it->second;
			m_cameraRunningTasks.erase(it);

			// �ص�����ʧ��״̬
			if (m_taskStatusCallBack) {
				m_taskStatusCallBack(taskId, "4", deviceId); // 4��ʾ��ֹ����
			}
		}
	}

	// �����豸״̬Ϊ����
	if (m_deviceStatusCallBack) {
		DeviceInfo deviceInfo;
		deviceInfo.devId = deviceId;
		deviceInfo.devType = 1; // ɨ���豸����
		deviceInfo.devStatus = DeviceStatus::OFFLINE; // ����״̬
		m_deviceStatusCallBack(deviceInfo);
	}
}


void ScanWorkThdImpl::OnCameraTaskFinished(const std::string& deviceId, const std::vector<CameraScanData>& scanData)
{
	LOG_INFO(QString("����������: Device=%1, ��������=%2")
		.arg(QString::fromStdString(deviceId)).arg(scanData.size()));

	// ��ȡ�������е�����ID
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
		// ����ɨ��������
		ProcessCameraScanData(BusinessTask{}, scanData);

		// �ص��������״̬
		if (m_taskStatusCallBack) {
			m_taskStatusCallBack(taskId, "3", deviceId); // 3��ʾ���
		}

		// �����豸״̬Ϊ����
		if (m_deviceStatusCallBack) {
			DeviceInfo deviceInfo;
			deviceInfo.devId = deviceId;
			deviceInfo.devType = 1; // ɨ���豸����
			deviceInfo.devStatus = DeviceStatus::IDLE; // ����״̬
			m_deviceStatusCallBack(deviceInfo);
		}
	}
}

void ScanWorkThdImpl::OnCameraTaskError(const std::string& deviceId, const std::string& errorMsg)
{
	LOG_INFO(QString("����������: Device=%1, Error=%2")
		.arg(QString::fromStdString(deviceId)).arg(QString::fromStdString(errorMsg)));

	// ��ȡ�������е�����ID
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
		// �ص�����ʧ��״̬
		if (m_taskStatusCallBack) {
			m_taskStatusCallBack(taskId, "4", deviceId); // 4��ʾ��ֹ����
		}

		// �����豸״̬Ϊ����
		if (m_deviceStatusCallBack) {
			DeviceInfo deviceInfo;
			deviceInfo.devId = deviceId;
			deviceInfo.devType = 1; // ɨ���豸����
			deviceInfo.devStatus = DeviceStatus::ERR; // ����״̬
			m_deviceStatusCallBack(deviceInfo);
		}
	}
}

// ����豸��������
bool ScanWorkThdImpl::IsCameraDevice(const std::string& deviceId) const
{
	return m_cameraDeviceIds.find(deviceId) != m_cameraDeviceIds.end();
}

bool ScanWorkThdImpl::SendTaskToCamera(const BusinessTask& task)
{
	CameraTcpManager& cameraMgr = CameraTcpManager::GetInstance();

	// �������Ƿ�����
	if (!cameraMgr.IsCameraOnline(task.devId)) {
		LOG_INFO(QString("����豸������: %1").arg(QString::fromStdString(task.devId)));
		return false;
	}

	// ����Ƿ���������������
	if (IsCameraTaskRunning(task.devId)) {
		LOG_INFO(QString("����豸����ִ����������: %1").arg(QString::fromStdString(task.devId)));
		return false;
	}

	// ��������ʼ����
	bool success = cameraMgr.SendTaskStartToCamera(task.devId);

	if (success) {
		// ��¼��������״̬
		SetCameraTaskRunning(task.devId, task.proId, true);

		// �����豸״̬Ϊæµ
		if (m_deviceStatusCallBack) {
			DeviceInfo deviceInfo;
			deviceInfo.devId = task.devId;
			deviceInfo.devType = 1; // ɨ���豸����
			deviceInfo.devStatus = DeviceStatus::BUSY; // æµ״̬
			m_deviceStatusCallBack(deviceInfo);
		}
	}

	return success;
}

void ScanWorkThdImpl::ProcessCameraScanData(const BusinessTask& task, const std::vector<CameraScanData>& scanData)
{
	// ���л�ɨ��������
	std::string serializedData = SerializeCameraScanResults(scanData);

	LOG_INFO(QString("���ɨ���������л���ɣ����ݴ�С: %1 bytes").arg(serializedData.size()));

	// ������Խ����л�������ݷ��͵�������
	// ����ͨ��HTTP��WebSocket���͵�������
	// ����ʵ�ָ�����Ŀ�������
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
	}
	else {
		m_cameraRunningTasks.erase(deviceId);
	}
}

bool ScanWorkThdImpl::IsCameraTaskRunning(const std::string& deviceId) const
{
	std::lock_guard<std::mutex> lock(m_cameraTasksMutex);
	return m_cameraRunningTasks.find(deviceId) != m_cameraRunningTasks.end();
}

// 初始化统一通信管理器
void ScanWorkThdImpl::InitializeUnifiedCommunication()
{
	// 初始化成员变量
	m_unifiedCommunicationEnabled = true;
	m_cacheProcessing = false;
	
	try {
		// 初始化扫描业务专用统一通信管理器
		if (!UnifiedCommunicationManagerInstance::IsInitialized()) {
			bool success = UnifiedCommunicationManagerInstance::InitializeScanBusiness();
			if (success) {
				LOG_INFO("扫描业务统一通信管理器初始化成功");
				
				// 连接统一通信管理器的信号
				UnifiedCommunicationMgr& commMgr = UnifiedCommunicationManagerInstance::GetInstance();
				connect(commMgr.GetSignals(), &UnifiedCommunicationMgrSignals::SigMessageReceived,
					this, [this](int commType, const QString& sourceId, const QString& data) {
					HandleUnifiedCommunicationMessage(commType, sourceId.toStdString(), data.toStdString());
				});
				
				// 启动所有适配器
				commMgr.StartAll();
			} else {
				LOG_INFO("扫描业务统一通信管理器初始化失败，回退到原有通信方式");
				m_unifiedCommunicationEnabled = false;
			}
		} else {
			LOG_INFO("统一通信管理器已初始化");
		}
	} catch (const std::exception& e) {
		LOG_INFO(QString("统一通信管理器初始化异常: %1").arg(e.what()));
		m_unifiedCommunicationEnabled = false;
	}
}

// 改进的发送任务到相机方法
bool ScanWorkThdImpl::SendTaskToCamera(const BusinessTask& task)
{
	// 优先使用统一通信管理器
	if (m_unifiedCommunicationEnabled) {
		if (SendTaskToCameraViaUnified(task)) {
			return true;
		}
		
		LOG_INFO(QString("统一通信管理器发送失败，回退到TCP方式: %1")
			.arg(QString::fromStdString(task.devId)));
	}
	
	// 回退到原有TCP方式
	return SendTaskToCameraViaTcp(task);
}

// 通过统一通信管理器发送任务
bool ScanWorkThdImpl::SendTaskToCameraViaUnified(const BusinessTask& task)
{
	try {
		// 创建任务开始消息
		CameraJsonMessage taskStartMsg = CameraJsonMessage::createTaskStartRequest(task.devId);
		std::string jsonData = taskStartMsg.toJson();
		
		// 使用统一通信管理器发送
		bool success = CommunicationHelper::SendMessageSmart(
			task.devId, 
			jsonData, 
			MessagePriority::HIGH
		);
		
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
			
			LOG_INFO(QString("通过统一通信管理器发送任务成功: Device=%1, Task=%2")
				.arg(QString::fromStdString(task.devId))
				.arg(QString::fromStdString(task.proId)));
			return true;
		} else {
			// 发送失败，缓存消息
			CacheMessageForCamera(task.devId, jsonData);
			LOG_INFO(QString("统一通信管理器发送失败，消息已缓存: %1")
				.arg(QString::fromStdString(task.devId)));
			return false;
		}
	} catch (const std::exception& e) {
		LOG_INFO(QString("统一通信管理器发送异常: %1").arg(e.what()));
		return false;
	}
}

// 通过TCP方式发送任务（原有方法）
bool ScanWorkThdImpl::SendTaskToCameraViaTcp(const BusinessTask& task)
{
	CameraTcpManager& cameraMgr = CameraTcpManager::GetInstance();

	// 检查相机是否在线
	if (!cameraMgr.IsCameraOnline(task.devId)) {
		LOG_INFO(QString("相机设备不在线: %1").arg(QString::fromStdString(task.devId)));
		
		// 设备不在线时缓存消息
		CameraJsonMessage taskStartMsg = CameraJsonMessage::createTaskStartRequest(task.devId);
		CacheMessageForCamera(task.devId, taskStartMsg.toJson());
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
		
		LOG_INFO(QString("通过TCP发送任务成功: Device=%1, Task=%2")
			.arg(QString::fromStdString(task.devId))
			.arg(QString::fromStdString(task.proId)));
	} else {
		// 发送失败时缓存消息
		CameraJsonMessage taskStartMsg = CameraJsonMessage::createTaskStartRequest(task.devId);
		CacheMessageForCamera(task.devId, taskStartMsg.toJson());
		LOG_INFO(QString("TCP发送失败，消息已缓存: %1").arg(QString::fromStdString(task.devId)));
	}

	return success;
}

// 缓存相机消息
void ScanWorkThdImpl::CacheMessageForCamera(const std::string& deviceId, const std::string& message)
{
	std::lock_guard<std::mutex> lock(m_cacheMutex);
	
	// 限制缓存大小，避免内存泄漏
	const size_t MAX_CACHE_SIZE = 100;
	
	if (m_cachedMessages.size() >= MAX_CACHE_SIZE) {
		m_cachedMessages.pop(); // 移除最早的消息
		LOG_INFO("相机消息缓存队列已满，移除最早的消息");
	}
	
	m_cachedMessages.emplace(deviceId, message);
	
	LOG_INFO(QString("相机消息已缓存: Device=%1, 队列大小=%2")
		.arg(QString::fromStdString(deviceId))
		.arg(m_cachedMessages.size()));
}

// 处理缓存的相机消息
void ScanWorkThdImpl::ProcessCachedCameraMessages()
{
	if (m_cacheProcessing.exchange(true)) {
		return; // 避免重复处理
	}
	
	std::lock_guard<std::mutex> lock(m_cacheMutex);
	
	int processedCount = 0;
	int successCount = 0;
	
	std::queue<std::pair<std::string, std::string>> retryQueue;
	
	while (!m_cachedMessages.empty()) {
		auto cachedMessage = m_cachedMessages.front();
		m_cachedMessages.pop();
		
		processedCount++;
		
		try {
			// 尝试重新发送消息
			bool success = false;
			
			if (m_unifiedCommunicationEnabled) {
				success = CommunicationHelper::SendMessageSmart(
					cachedMessage.first, 
					cachedMessage.second, 
					MessagePriority::NORMAL
				);
			}
			
			if (!success) {
				// 使用TCP方式重试
				CameraTcpManager& cameraMgr = CameraTcpManager::GetInstance();
				if (cameraMgr.IsCameraOnline(cachedMessage.first)) {
					success = cameraMgr.SendMessageToCamera(cachedMessage.first, 
						CameraJsonMessage::fromJson(cachedMessage.second));
				}
			}
			
			if (success) {
				successCount++;
				LOG_INFO(QString("缓存消息重发成功: Device=%1")
					.arg(QString::fromStdString(cachedMessage.first)));
			} else {
				// 重发失败，保留在队列中
				retryQueue.push(cachedMessage);
			}
			
		} catch (const std::exception& e) {
			LOG_INFO(QString("缓存消息处理异常: %1").arg(e.what()));
			retryQueue.push(cachedMessage); // 异常时保留消息
		}
	}
	
	// 将失败的消息重新加入队列
	while (!retryQueue.empty()) {
		m_cachedMessages.push(retryQueue.front());
		retryQueue.pop();
	}
	
	if (processedCount > 0) {
		LOG_INFO(QString("处理相机缓存消息: 总数=%1, 成功=%2, 剩余=%3")
			.arg(processedCount).arg(successCount).arg(m_cachedMessages.size()));
	}
	
	m_cacheProcessing = false;
}

// 处理统一通信管理器消息
void ScanWorkThdImpl::HandleUnifiedCommunicationMessage(int commType, const std::string& sourceId, const std::string& data)
{
	CommunicationType type = static_cast<CommunicationType>(commType);
	
	if (type == CommunicationType::TCP_SERVER) {
		// 处理来自TCP服务器的消息（相机响应）
		try {
			CameraJsonMessage cameraMsg = CameraJsonMessage::fromJson(data);
			
			if (cameraMsg.msg_type == "task_finish") {
				// 处理任务完成消息
				// 这里需要调用OnCameraTaskFinished，但需要转换数据格式
				LOG_INFO(QString("通过统一通信管理器收到任务完成消息: Device=%1")
					.arg(QString::fromStdString(sourceId)));
			}
			else if (cameraMsg.msg_type == "task_error") {
				// 处理任务错误消息
				OnCameraTaskError(sourceId, cameraMsg.result.msg);
			}
			
		} catch (const std::exception& e) {
			LOG_INFO(QString("统一通信消息解析异常: %1").arg(e.what()));
		}
	}
}
