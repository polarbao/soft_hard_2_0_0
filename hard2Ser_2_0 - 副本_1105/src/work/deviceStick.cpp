#include "deviceStick.h"
#include "global.h"

DeviceStick::DeviceStick(const std::string& id)
	: IODeviceBase(id, 3)
{
	this->m_pImpl = std::make_unique<DeviceStickImpl>(id);
}


DeviceStickImpl::DeviceStickImpl(const std::string& id)
	: IODeviceBaseImpl(id, 3)
{
	LOG_INFO(QString("stick_device_id_is_%1, work_for_stick_event").arg(id.c_str()));
}

bool DeviceStickImpl::PerformTask(const BusinessTask& task)
{
	LOG_INFO(QString("Stick Device %1 is printing: %2").arg(QString::fromStdString(m_devID)).arg(QString::fromStdString(task.op)));

	// 模拟贴合任务的特定逻辑
	return IODeviceBaseImpl::PerformTask(task);
}

bool DeviceStickImpl::CancelTask(const BusinessTask& task)
{
	return IODeviceBaseImpl::CancelTask(task);

}

