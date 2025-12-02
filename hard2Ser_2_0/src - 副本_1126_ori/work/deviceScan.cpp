#include "deviceScan.h"
#include "global.h"


DeviceScan::DeviceScan(const std::string& device_id)
	// 调用基类构造函数
	: IODeviceBase(device_id, 1)
{
		this->m_pImpl = std::make_unique<DeviceScanImpl>(device_id); // 重新赋值为派生Impl
}


DeviceScanImpl::DeviceScanImpl(const std::string& id)
	: IODeviceBaseImpl(id, 1)
{
	LOG_INFO(QString("scan_device_id_is_%1, work_for_scan_event").arg(QString::fromStdString(id)));

}

bool DeviceScanImpl::PerformTask(const BusinessTask& task)
{
	LOG_INFO(QString("Printer Device %1 is printing: %2").arg(QString::fromStdString(m_devID)).arg(QString::fromStdString(task.op)));
	// 模拟打印任务的特定逻辑
	// 判断任务处理类型，1. 正常执行； 2. 取消认为
	bool ret = false;
	if(task.op != "2" && m_devStatus == DeviceStatus::BUSY)
	{
		ret = CancelTask(task);
	}
	else if(task.op == "1" && m_devStatus == DeviceStatus::IDLE)
	{
		ret = IODeviceBaseImpl::PerformTask(task);
		//下发任务开始指令
	}
	return ret;
}

//bool DeviceScanImpl::PerformSimulateTask(const BusinessTask& task)
//{
//	LOG_INFO(QString("Printer Device %1 is printing: %2").arg(QString::fromStdString(m_devID)).arg(QString::fromStdString(task.op)));
//	// 模拟打印任务的特定逻辑
//	// 判断任务处理类型，1. 正常执行； 2. 取消认为
//	bool ret = false;
//	if (task.op != "2" && m_devStatus == DeviceStatus::BUSY)
//	{
//		ret = CancelTask(task);
//	}
//	else if (task.op == "1" && m_devStatus == DeviceStatus::IDLE)
//	{
//		ret = IODeviceBaseImpl::PerformTask(task);
//		//下发任务开始指令
//	}
//	return ret;
//
//}

bool DeviceScanImpl::CancelTask(const BusinessTask& task)
{
	//取消任务的处理
	return IODeviceBaseImpl::CancelTask(task);
}

//bool DeviceScanImpl::CancelTask(const BusinessTask& task)
//{
//	bool ret = false;
//	auto devType = GetStatus();
//	if (GetStatus() != DeviceStatus::IDLE)
//	{
//		SetStatus(DeviceStatus::IDLE);
//		ret = true;
//	}
//	return ret;
//}
