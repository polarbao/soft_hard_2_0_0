#include "deviceManu.h"
#include "global.h"


DeviceManu::DeviceManu(const std::string& id)
	: IODeviceBase(id, 2)
{
	this->m_pImpl = std::make_unique<DeviceManuImpl>(id);
}

DeviceManuImpl::DeviceManuImpl(const std::string& id)
	: IODeviceBaseImpl(id, 2)
{
	LOG_INFO(QString("manu_device_id_is_%1, work_for_scan_event").arg(QString::fromStdString(id)));


}

bool DeviceManuImpl::PerformTask(const BusinessTask& task)
{
	LOG_INFO(QString("Manu Device %1 is printing: %2").arg(QString::fromStdString(m_devID)).arg(QString::fromStdString(task.op)));

	// 模拟打印任务的特定逻辑
	return IODeviceBaseImpl::PerformTask(task);
}

bool DeviceManuImpl::CancelTask(const BusinessTask& task)
{
	return IODeviceBaseImpl::CancelTask(task);

}
