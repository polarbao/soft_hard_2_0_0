#include "hard2Ser_2_0.h"
#include "CLogManager.h"
#include "ipc/CameraTcpManager.h"

#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QUuid>
#include <QMetaType>



//#include "hv\WebSocketClient.h"
//using namespace hv;


hard2Ser_2_0::hard2Ser_2_0(QWidget *parent)
    : QWidget(parent)
	, m_connMgr(std::make_unique<WSClientMgr>())
	, m_workMgr(std::make_unique<WorkThdMgr>())
	, m_workUI(new ScanUI())
	, m_manuWorkUI(new ManuUI())
	, m_stickWorkUI(new StickUI())
	, m_loginUI(new StoreLoginUI())
{
	qRegisterMetaType<WSMsgBase>("WSMsgBase");
	qRegisterMetaType<HttpMsgBase>("HttpMsgBase");
	qRegisterMetaType<DeviceInfo>("DeviceInfo");
	qRegisterMetaType<DevBindResp>("DevBindResp");
	qRegisterMetaType<SBaseSerResp>("SBaseSerResp");


	//qRegisterMetaType<CountListItem>("CountListItem");
	qRegisterMetaType<SkuParam>("SkuParam");
	qRegisterMetaType<SerInfo>("SerInfo");
	qRegisterMetaType<UserDetailInfo>("UserDetailInfo");
	qRegisterMetaType<DevSerItem>("DevSerItem");
	qRegisterMetaType<DevSereMapResp>("DevSereMapResp");

	qRegisterMetaType<ConnectionType>("ConnectionType");
	qRegisterMetaType<NetworkStatus>("NetworkStatus");

	
	Init();
}

hard2Ser_2_0::~hard2Ser_2_0()
{
	m_workMgr->StopAllWorkThds();
	m_connMgr->DisconnectFromSer();

	// ֹͣ��ʱ��
	if (m_devRegTimer && m_devRegTimer->isActive())
	{
		OnSendDevReg();
		m_devRegTimer->stop();
	}

}

void hard2Ser_2_0::Init()
{
	InitUI();
	InitConnect();

	m_workMgr->StartAllWorkThds();

	// 初始化相机TCP管理器
	InitCameraTcpManager();

	m_devRegTimer = new QTimer(this);
	connect(m_devRegTimer, &QTimer::timeout, this, &hard2Ser_2_0::OnSendDevReg);
	//ȷ�����ظ���ʱ��
	m_devRegTimer->setSingleShot(false);
}

void hard2Ser_2_0::InitConnect()
{

	//btn_connect
	connect(m_workStartBtn["scan"], &QPushButton::clicked, this, &hard2Ser_2_0::OnStartScanWorkBtnClicked);
	connect(m_workStopBtn["scan"], &QPushButton::clicked, this, &hard2Ser_2_0::OnStopScanWorkBtnClicked);

	//logic_connect
	//ws
	connect(m_connMgr->GetSignals(), &WSClientSig::SigConnectStatusChanged, this, &hard2Ser_2_0::OnUpdateConnStatus);
	connect(m_connMgr->GetSignals(), &WSClientSig::SigNetworkStatusChanged, this, &hard2Ser_2_0::OnUpdateNetConnStatus);
	connect(m_connMgr->GetSignals(), &WSClientSig::SigMsgRecevied, this, &hard2Ser_2_0::OnHandleRecvMsg);
	connect(m_connMgr->GetSignals(), &WSClientSig::SigHeartBeatAckReceived, this, &hard2Ser_2_0::OnHandleHeartBeatAck);
	connect(m_connMgr->GetSignals(), &WSClientSig::SigBindRegDev, this, &hard2Ser_2_0::OnDevBind);
	connect(m_connMgr->GetSignals(), &WSClientSig::SigRegDevTaskSync, this, &hard2Ser_2_0::OnRegDevTaskHandle, Qt::QueuedConnection);

	//connect(m_connMgr.get(), &WSClientMgr::SigWSTest, this,&hard2Ser_2_0::OnDevBind, Qt::QueuedConnection);
	
	//work
	connect(m_workMgr->GetSignals(), &WorkThdSig::SigTaskStatusUpdate, this, &hard2Ser_2_0::OnHandleTaskStatusUpdate);
	connect(m_workMgr->GetSignals(), &WorkThdSig::SigDeviceStatusUpdate, this, &hard2Ser_2_0::OnHandleDevStatusUpdate);
	connect(m_workMgr->GetSignals(), &WorkThdSig::SigUpdateDevStatus2UI, this, &hard2Ser_2_0::OnWorkDevStatusUpdate);
	connect(m_workMgr->GetSignals(), &WorkThdSig::SigDevRegFinished, this, &hard2Ser_2_0::TestTaskRun);


	//connect(m_workMgr, &WorkThdMgr::SigTaskStatusUpdate, this, &hard2Ser_2_0::OnHandleTaskStatusUpdate);
	//connect(m_workMgr, &WorkThdMgr::SigDeviceStatusUpdate, this, &hard2Ser_2_0::OnHandleDevStatusUpdate);

	//UI 
	//store_id__WS
	connect(&m_loginUI, &StoreLoginUI::SigLoinSerOper, this, &hard2Ser_2_0::OnConnSerOper);
	connect(&m_loginUI, &StoreLoginUI::SigLogoutSerOper, this, &hard2Ser_2_0::OnDisConnSerOper);
	connect(&m_loginUI, &StoreLoginUI::SigStoreIdLogin, this, &hard2Ser_2_0::OnHandleStoreLogin);
	connect(&m_loginUI, &StoreLoginUI::SigLoginBindDev, this, &hard2Ser_2_0::OnUIGetRegDevSync);

	//scan_work_
	connect(&m_workUI, &ScanUI::SigDevDestory, this, &hard2Ser_2_0::OnUIDevStoppedUpdate);
	connect(&m_manuWorkUI, &ManuUI::SigDevDestory, this, &hard2Ser_2_0::OnUIDevStoppedUpdate);
	connect(&m_stickWorkUI, &StickUI::SigDevDestory, this, &hard2Ser_2_0::OnUIDevStoppedUpdate);

}


void hard2Ser_2_0::InitUI()
{
	//main_layout
	QVBoxLayout* pv = new QVBoxLayout(this);
	this->setLayout(pv);


	pv->addWidget(&m_loginUI);


	QHBoxLayout* pH = new QHBoxLayout();
	{
		QVBoxLayout* pv_scan = new QVBoxLayout(this);
		{
			pv_scan->addWidget(&m_workUI);
		}
		pH->addLayout(pv_scan);

		QVBoxLayout* pv_manu = new QVBoxLayout(this);
		{
			pv_manu->addWidget(&m_manuWorkUI);
		}
		pH->addLayout(pv_manu);

		QVBoxLayout* pv_stick = new QVBoxLayout(this);
		{
			pv_stick->addWidget(&m_stickWorkUI);
		}
		pH->addLayout(pv_stick);

		QVBoxLayout* pv_main = new QVBoxLayout(this);
		pH->addLayout(pv_main);

		m_connStatusLab = new QLabel("Disconn", this);
		m_connStatusLab->setStyleSheet("QLabel { color : red; font-weight: bold; }");
		pv_main->addWidget(m_connStatusLab);


		//log
		QGroupBox* logGroup = new QGroupBox("Logs", this);
		{
			QVBoxLayout* pv_log = new QVBoxLayout(logGroup);
			m_logDisplayEdit = new QTextEdit(this);
			m_logDisplayEdit->setReadOnly(true);
			pv_log->addWidget(m_logDisplayEdit);
			logGroup->setLayout(pv_log);
		}
		pv_main->addWidget(logGroup);

		//dev_status_unit
		QGroupBox* devStatusGroup = new QGroupBox("dev Status", this);
		{
			QVBoxLayout* pv_dev = new QVBoxLayout(devStatusGroup);
			m_devStatusWidget = new QListWidget(this);
			pv_dev->addWidget(m_devStatusWidget);
			devStatusGroup->setLayout(pv_dev);
		}
		pv_main->addWidget(devStatusGroup);
	}
	pv->addLayout(pH);

	//���³�ʼ״̬
	OnUpdateConnStatus(false);
}


void hard2Ser_2_0::PrintLogInfo(const QString& msg)
{
	LOG_INFO(QString(msg));
	std::cout << msg.toStdString().c_str() << std::endl;
	m_logDisplayEdit->append(msg);
	//todo: log_ouptu
	//PrintLogInfo(QString("Connection status: %1").arg(status_text));
}

void hard2Ser_2_0::SendAllDeviceReg()
{
	if (m_connMgr->IsConnected())
	{
		try
		{
			std::vector<DeviceInfo> allDev = m_workMgr->GetAllDeviceStatus();
			if (!allDev.empty())
			{
				WSMsgBase msg;
				msg.msgId = "000001";
				msg.msgType = "sync_device";
				msg.type = MessageType::CLIENT_SYNC_DEV_STATUS;
				nlohmann::json jsonStr;
				auto payload = nlohmann::json::array();

				for (const auto& it : allDev)
				{
					try
					{
						payload.push_back(nlohmann::json::parse(it.toJson()));
					}
					catch (const std::exception& e)
					{
						PrintLogInfo(QString("Error serializing device %1: %2").arg(QString::fromStdString(it.devId)).arg(e.what()));
						continue;
					}
				}

				if (!payload.empty())
				{
					msg.payload = payload;
					m_connMgr->SendWSMsg(msg);
					PrintLogInfo(QString("Sent device registration to server. Total devices: %1").arg(jsonStr["devices"].size()));
				}
				else
				{
					PrintLogInfo("No valid devices to register");
				}

				//ÿ10�뷢��һ���豸ע����Ϣ
				m_devRegTimer->start(10000);
			}
			else
			{
				PrintLogInfo("No devices available for registration");
			}
		}
		catch (const std::exception& e)
		{
			PrintLogInfo(QString("Error during device registration: %1").arg(e.what()));
		}
	}
	else
	{
		PrintLogInfo(QString::fromLocal8Bit("δ���ӷ��������޷������豸ע��"));
	}
}

void hard2Ser_2_0::OnDisConnSerOper()
{
	PrintLogInfo(QString::fromLocal8Bit("���ԶϿ�����������"));
	m_connMgr->DisconnectFromSer(true);
}

void hard2Ser_2_0::OnStartScanWorkBtnClicked()
{
	if (m_connMgr->IsConnected())
	{
		BusinessTask task;
		task.proId = QUuid::createUuid().toString().toStdString();
		task.op = "scan";

		//��ȡ�����豸���в�ѯ�� --->  ҵ���߳����豸����ɸѡ
		std::vector<DeviceInfo> allDev = m_workMgr->GetAllDeviceStatus();
		std::string targetDevID;
		for (const auto& it : allDev)
		{
			if (it.devType == 1 && it.devStatus == DeviceStatus::IDLE)
			{
				targetDevID = it.devId;
				break;
			}
		}

		if (!targetDevID.empty())
		{
			task.devId = targetDevID;
			task.op = "scan" + task.proId;

			//���崦���߼�
			WSMsgBase msg;
			msg.type = MessageType::SERVER_PUSH_TASK;
			msg.payload = task.toJson();
			m_connMgr->SendWSMsg(msg);
			PrintLogInfo(QString("Sent task to Printer Business: %1 (Device: %2)").arg(QString::fromStdString(task.proId)).arg(QString::fromStdString(task.devId)));
		}
		else
		{
			PrintLogInfo(QString::fromLocal8Bit("�޿����豸����."));
		}
	}
	else
	{
		PrintLogInfo(QString::fromLocal8Bit("δ���ӷ��������޷������豸�ַ�"));
	}
}

void hard2Ser_2_0::OnStopScanWorkBtnClicked()
{
	PrintLogInfo(QString::fromLocal8Bit("ֹͣɨ��ҵ���߼�����"));
	//��ȡ�����豸״̬�������豸����������ַ��������еȴ����н���
	BusinessTask task;
	task.ordersId = QUuid::createUuid().toString().toStdString();
	task.proId = QUuid::createUuid().toString().toStdString();
	//task.devId = 2;
	//task.devId
	task.op = "2";



	WSMsgBase msg;
	msg.type = MessageType::SERVER_PUSH_TASK;
	//todo: payloadת��json
	msg.payload = task.toJson();
	m_connMgr->SendWSMsg(msg);
}


void hard2Ser_2_0::OnUpdateConnStatus(bool bConn)
{
	QString statusStr = bConn ? "Connect" : "Disconnect";
	QColor statusColor = bConn ? Qt::darkGreen : Qt::red;
	m_connStatusLab->setText(statusStr);
	m_connStatusLab->setStyleSheet(QString("QLabel { color : %1; font-weight: bold; }").arg(statusColor.name()));
	PrintLogInfo(QString("Connection status: %1").arg(statusStr));

	// ���ӳɹ������豸ע����Ϣ
	if (bConn)
	{
		//SendAllDeviceReg();
		//PrintLogInfo(QString::fromLocal8Bit("���Է���������"));
		//m_connMgr->Connect2Ser(msg.wsUrl, msg.httpUrlBase);
	}
	m_loginUI.OnConnStatucChange(bConn);
}


void hard2Ser_2_0::OnUpdateNetConnStatus(ConnectionType netType, NetworkStatus status, const QString& message /*= ""*/)
{
	//QColor statusColor = bConn ? Qt::darkGreen : Qt::red;
	//m_connStatusLab->setText(statusStr);
	//m_connStatusLab->setStyleSheet(QString("QLabel { color : %1; font-weight: bold; }").arg(statusColor.name()));
	PrintLogInfo(QString("lrz_net_moudle cur_change_net_type: %1, net_status: %2, msg:%3")
		.arg(QString::number(int(netType)))
		.arg(QString::number(int(status)))
		.arg(message));

	// �����ɹ��󣬻�ȡ�豸״̬��ɸѡ��ǰ�豸������Ϣ
	if (ConnectionType::HTTP == netType && 
		NetworkStatus::CONNECTED == status && 
		message.contains(u8"HTTP�����ɹ�"))
	{
		//HTTP��ȡ�豸��Ϣ
		auto sendMsg = m_connMgr->CreateHttpMessage(MessageType::CLIENT_HTTP_CONN, "http://shop.moonbii.net", {});
		m_connMgr->SendHTTPMsg(sendMsg);

		//HTTP��ȡ������Ϣ

	}
}

//����������
void hard2Ser_2_0::OnHandleRecvMsg(const QString& msgTypeStr, const WSMsgBase& msgData)
{
	PrintLogInfo(QString("Received message Type: %1, Payload: %2").arg(msgTypeStr).arg(QString::fromStdString(msgData.payload.dump())));
	
	//qstring -> messageType
	//qstring -> payload
	MessageType msgType = static_cast<MessageType>(msgTypeStr.toInt());
	//���payload���ݽ��д���
	std::string payloadStdStr = msgData.payload.dump();
	//�������ַ�����
	if (MessageType::SER_DISPATCH_TASK == msgType || msgData.type == MessageType::SER_DISPATCH_TASK)
	{
		try
		{
			//parse json
			//BusinessTask task = BusinessTask::fromJson(payloadStdStr);
			BusinessTask task = BusinessTask::fromJson(msgData.payload.dump());
			PrintLogInfo(QString("Server pushed task: %1 for business %2, device %3").arg(QString::fromStdString(task.proId)).arg(QString::fromStdString(task.op)).arg(QString::fromStdString(task.devId)));

			// ��֤�Ƿ���Էַ������ҵ���߳��Ƿ���ڶ�Ӧ�豸��
			std::vector<DeviceInfo> allDevs = m_workMgr->GetAllDeviceStatus();
			bool bFindDev = false;
			for (const auto& dev : allDevs)
			{
				if (dev.devId == task.devId)
				{
					bFindDev = true;
					break;
				}
			}
			if (bFindDev)
			{
				if (task.op == "2")
				{
					m_workMgr->CancelTask(task.devId);
				}
				else if (task.op == "1")
				{
					//�ַ�ҵ��thd
					m_workMgr->DispatchTask(task);
				}
			}
			else
			{
				PrintLogInfo(QString("Error: Device %1 not found for task %2").arg(QString::fromStdString(task.devId)).arg(QString::fromStdString(task.proId)));
			}

		}
		catch (const nlohmann::json::exception& e)
		{
			PrintLogInfo(QString("Error parsing BusinessTask from server: %1").arg(e.what()));
		}
	}
}

//����������
void hard2Ser_2_0::TestTaskRun()
{
	
	//BusinessTask task;
	//task.devId = "100001";
	//task.op = "1";
	//task.proId = "123456";
	//PrintLogInfo(QString("Server pushed task: %1 for business %2, device %3").arg(QString::fromStdString(task.proId)).arg(QString::fromStdString(task.op)).arg(QString::fromStdString(task.devId)));

	//// ��֤�Ƿ���Էַ������ҵ���߳��Ƿ���ڶ�Ӧ�豸��
	//std::vector<DeviceInfo> allDevs = m_workMgr->GetAllDeviceStatus();
	//for (int i = 1; i <= 3; ++i)
	//{
	//	if (i = 1)
	//	{
	//		task.devId = "100001";
	//	}
	//	else if(i = 2)
	//	{
	//		task.devId = "100002";
	//	}
	//	else if (i = 3)
	//	{
	//		task.devId = "100003";
	//	}
	//	for (const auto& dev : allDevs)
	//	{
	//		if (dev.devId == task.devId)
	//		{
	//			//�ַ�ҵ��thd
	//			//m_workMgr->DispatchTask(task);
	//			break;
	//		}
	//	}
	//}
}



void hard2Ser_2_0::OnHandleHeartBeatAck()
{
	PrintLogInfo(QString("Received server heartbeat acknowledgment."));
	//todo send_ack
	// dismiss ack num
}

//ͬ��_��������
void hard2Ser_2_0::OnHandleTaskStatusUpdate(const QString& taskId, int op, const QString& devId)
{
	PrintLogInfo(QString("Task %1 on Device %2 op: %3").arg(taskId).arg(devId).arg(op));

	// ���������ʱ���������ͬ������״̬���豸״̬
	// ����������ɡ�����ȡ��
	//if (static_cast<TaskStatus>(op) == TaskStatus::COMPLETED || static_cast<TaskStatus>(op) == TaskStatus::CANCELLED)
	{
		WSMsgBase msg;
		msg.type = MessageType::CLIENT_SYNC_TASK_STATUS;
		msg.msgType = WSMsgBase::convertEnum2Str(msg.type);
		msg.msgId = QUuid::createUuid().toString().toStdString();
		SyncBusinessTask syncTask;
		syncTask.devId = devId.toStdString();
		syncTask.proId = taskId.toStdString();
		syncTask.op = std::to_string(op);
		msg.payload = syncTask.toJson();


		//��ȡ�����豸״̬
		//std::vector<DeviceInfo> curDevStatus = m_workMgr->GetAllDeviceStatus();
		//for (const auto& devIt : curDevStatus)
		//{
		//	if (devIt.deviceId == devId.toStdString())
		//	{
		//		jPayload["deviceStatus"] = nlohmann::json::parse(devIt.toJson());
		//		break;
		//	}
		//}
		m_connMgr->SendWSMsg(msg);
		PrintLogInfo(QString("Sent task op update to server for task %1 (device %2): %3").arg(taskId).arg(devId).arg(op));
	}
}

void hard2Ser_2_0::OnHandleDevStatusUpdate(const QString& devId, int devType, int status)
{
	//todo: ����豸״̬����ͬ��������ͬ����UI���ײ㣬�ȴ�����ͬ������


	DeviceInfo devInfo;
	devInfo.devId = devId.toStdString();
	devInfo.devType = devType;
	devInfo.devStatus = static_cast<DeviceStatus>(status);
	OnUpdateDevStatusUI(devInfo);

	auto a = m_workMgr->GetAllDeviceStatus();
	////dev����״̬ʱ����ser����״̬��Ϣ
	//// todo ����ֱ��ͬ��״̬
	//if (m_connMgr->IsConnected())
	//{
	//	WSMsgBase msg;
	//	msg.type = MessageType::CLIENT_REGISTER_DEVICE_STATUS;
	//	nlohmann::json jPayload;
	//	jPayload["devices"] = nlohmann::json::array();
	//	jPayload["devices"].push_back(nlohmann::json::parse(devInfo.deviceId));
	//	msg.payload = jPayload.dump();
	//	m_connMgr->SendData(msg);
	//	PrintLogInfo(QString("Sent single device status update to server for device %1: %2").arg(devId).arg(status));
	//}
}

void hard2Ser_2_0::OnUpdateLogs(const QString& logStr)
{
	//m_logDisplayEdit->append(logStr);
}

void hard2Ser_2_0::OnUpdateDevStatusUI(const DeviceInfo& info)
{
	QString devEntry = QString("dev_Id_%1, type;_%2, status_%3")
						.arg(QString::fromStdString(info.devId))
						.arg(info.devType)
						.arg(static_cast<int>(info.devStatus));

	bool bFind = false;
	for (int i = 0; i < m_devStatusWidget->count(); ++i)
	{
		QListWidgetItem* item = m_devStatusWidget->item(i);
		if (item->text().startsWith(QString("Device_ID: %1").arg(QString::fromStdString(info.devId))))
		{
			item->setText(devEntry);
			bFind = true;
			break;
		}
	}
	if (!bFind)
	{
		m_devStatusWidget->addItem(devEntry);
	}

}

void hard2Ser_2_0::OnSendDevReg()
{
	if (m_connMgr->IsConnected())
	{
		try
		{
			std::vector<DeviceInfo> allDev = m_workMgr->GetAllDeviceStatus();
			if (!allDev.empty())
			{
				WSMsgBase msg;
				msg.msgId = "000 001";
				msg.msgType = "sync_device";
				msg.type = MessageType::CLIENT_SYNC_DEV_STATUS;
				nlohmann::json jPayload = nlohmann::json::array();

				for (const auto& devInfo : allDev)
				{
					try
					{
						jPayload.push_back(nlohmann::json::parse(devInfo.toJson()));
					}
					catch (const std::exception& e)
					{
						PrintLogInfo(QString("Error serializing device %1: %2").arg(QString::fromStdString(devInfo.devId)).arg(e.what()));						
						continue; // ������������豸���������������豸
					}
				}
				if (!jPayload.empty())
				{
					msg.payload = jPayload;
					m_connMgr->SendWSMsg(msg);
					//PrintLogInfo(QString("Sent device registration to server. Total devices: %1").arg(jPayload["devices"].size()));
				}
				else
				{
					PrintLogInfo("No valid devices to register");
				}
			}
			else
			{
				PrintLogInfo("No devices available for registration");
			}
		}
		catch (const std::exception& e)
		{
			PrintLogInfo(QString("Error during device registration: %1").arg(e.what()));

		}
	}
	else
	{
		PrintLogInfo("Cannot send device registration: not connected to server");

	}
}

void hard2Ser_2_0::OnDevBind(const DevBindResp& data)
{
	//�豸ע��
	auto a = data;
	//for (auto& it : a.devData.devVec)
	//{
	//	it.devStatus = DeviceStatus::IDLE;
	//}
	m_workMgr->AddRegDevInfo(a.devData.devVec);
	m_workUI.SyncRegDevStatus(a.devData.devVec);
	m_manuWorkUI.SyncRegDevStatus(a.devData.devVec);
	m_stickWorkUI.SyncRegDevStatus(a.devData.devVec);

}


void hard2Ser_2_0::OnConnSerOper(const LoginMsg& msg)
{
	PrintLogInfo(QString::fromLocal8Bit("���Է���������"));
	m_connMgr->Connect2Ser(msg.wsUrl, msg.httpUrlBase);
}

void hard2Ser_2_0::OnHandleStoreLogin()
{
	auto sendMsg = m_connMgr->CreateHttpMessage(MessageType::CLIENT_HTTP_CONN, "http://shop.moonbii.net", {});
	m_connMgr->SendHTTPMsg(sendMsg);

}

//Note: �豸�ϱ����ϴ���
void hard2Ser_2_0::OnUIDevStoppedUpdate(bool bStopped, const DeviceInfo& dev)
{
	auto updateDev = dev;
	m_workMgr->HandleStopeedDev(dev);
	//UI��ı��豸״̬
	//switch (dev.devType)
	//{
	//	//scan
	//case 1:
	//{
	//	updateDev.devStatus = DeviceStatus::ERR;
	//	m_workUI.SyncWorkDevStatus(updateDev);
	//	break;
	//}
	//case 2:
	//{
	//	updateDev.devStatus = DeviceStatus::ERR;
	//	m_manuWorkUI.SyncWorkDevStatus(updateDev);
	//	break;
	//}
	//case 3:
	//{
	//	updateDev.devStatus = DeviceStatus::ERR;
	//	m_stickWorkUI.SyncWorkDevStatus(updateDev);
	//	break;
	//}
	//default:
	//	break;
	//
	//}
	//ͬ���豸��Ϣ��������
	OnSendDevReg();

}

void hard2Ser_2_0::OnUIGetRegDevSync()
{
	//auto sendMsg = m_connMgr->CreateHttpMessage(MessageType::CLIENT_GET_DEV_INFO, "http://shop.moonbii.net");
	//m_connMgr->SendHTTPMsg(sendMsg);

	//test_add
	auto allDev = m_workMgr->GetAllDeviceStatus();
	auto sendMsg = m_connMgr->CreateHttpMessage(MessageType::CLIENT_GET_REG_RUN_DEV_INFO, "http://shop.moonbii.net", allDev);
	m_connMgr->SendHTTPMsg(sendMsg);
	
	//���������豸״̬Ϊ����״̬


}

//δʹ��Fun
void hard2Ser_2_0::OnUIGetDevTaskSync()
{
	auto allDev = m_workMgr->GetAllDeviceStatus();
	auto sendMsg = m_connMgr->CreateHttpMessage(MessageType::CLIENT_GET_REG_RUN_DEV_INFO, "http://shop.moonbii.net", allDev);
	m_connMgr->SendHTTPMsg(sendMsg);
	
}

void hard2Ser_2_0::OnRegDevTaskHandle(const DevSereMapResp& data)
{
	auto mapData = data;
	auto allDev = m_workMgr->GetAllDeviceStatus();


	//����æµ״̬�豸��������
	for (const auto& taskIt : data.devSerMap)
	{
		for (auto& proIt : taskIt.second.service.proVec)
		{
			if (proIt.status == 3)
			{
				OnHandleTaskStatusUpdate(QString::fromStdString(proIt.serProId), 4, QString::fromStdString(taskIt.first));
			}
		}

		//ͬ���豸״̬��UI
		// Note: 0926 ͬ���豸״̬�Թ��ض�Ϊ׼
		//for (auto& it : a.devData.devVec)
		//{
		//	it.devStatus = DeviceStatus::IDLE;
		//}
		for (auto& dev : allDev)
		{
			if (dev.devId == taskIt.first)
			{
				switch (dev.devType)
				{
					//scan
					case 1:
					{
						dev.devStatus = DeviceStatus::IDLE;
						m_workUI.SyncRegDevStatus(allDev);
						break;
					}
					case 2:
					{
						if (g_netReconnectStatus)
						{
							//��������״̬�£�ҵ���߳�2������񲻽��п��лָ�����
							dev.devStatus = DeviceStatus::BUSY;
						}
						else
						{
							//����������״̬�£�ҵ���߳�2���������п��лָ�����
							dev.devStatus = DeviceStatus::IDLE;
						}
						m_manuWorkUI.SyncRegDevStatus(allDev);
						break;
					}
					case 3:
					{
						dev.devStatus = DeviceStatus::IDLE;
						m_stickWorkUI.SyncRegDevStatus(allDev);
						break;
					}
				default:
					break;
				}
			}
		}
	}
	//�Դ��ڷ�æµ״̬�豸������Ϊ����״̬
	if (!data.devSerMap.size())
	{
		m_workUI.SyncRegDevStatus(allDev);
		m_manuWorkUI.SyncRegDevStatus(allDev);
		m_stickWorkUI.SyncRegDevStatus(allDev);
	}
	SendAllDeviceReg();

	//�������������������
	if (g_netReconnectStatus)
	{
		g_netReconnectStatus = g_netReconnectStatus ? !g_netReconnectStatus : g_netReconnectStatus;
	}
}

void hard2Ser_2_0::OnWorkDevStatusUpdate(const QString& devId)
{
	auto allDev = m_workMgr->GetAllDeviceStatus();
	for (auto& dev : allDev)
	{
		if (dev.devId == devId.toStdString())
		{
			switch (dev.devType)
			{
				//scan
			case 1:
			{
				m_workUI.SyncWorkDevStatus(dev);
				break;
			}
			case 2:
			{
				m_manuWorkUI.SyncWorkDevStatus(dev);
				break;
			}
			case 3:
			{
				m_stickWorkUI.SyncWorkDevStatus(dev);
				break;
			}
			default:
				break;
			}
		}
	}
}

void hard2Ser_2_0::InitCameraTcpManager()
{
	// 启动相机TCP管理器服务器
	CameraTcpManager& cameraMgr = CameraTcpManager::GetInstance();
	
	// 连接相机TCP管理器信号
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraConnected,
	        this, [this](const std::string& deviceId) {
		LOG_INFO(QString("相机设备连接: %1").arg(QString::fromStdString(deviceId)));
		// 更新UI显示相机设备已连接
		UpdateCameraDeviceUI(deviceId, true);
	});
	
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraDisconnected,
	        this, [this](const std::string& deviceId) {
		LOG_INFO(QString("相机设备断开: %1").arg(QString::fromStdString(deviceId)));
		// 更新UI显示相机设备已断开
		UpdateCameraDeviceUI(deviceId, false);
	});
	
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraDeviceStatus,
	        this, [this](const std::string& deviceId, const std::string& status) {
		LOG_INFO(QString("相机设备状态更新: %1 -> %2")
		    .arg(QString::fromStdString(deviceId)).arg(QString::fromStdString(status)));
	});
	
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraTaskFinished,
	        this, [this](const std::string& deviceId, const std::vector<CameraScanData>& scanData) {
		LOG_INFO(QString("相机任务完成: Device=%1, 扫描数据条数=%2")
		    .arg(QString::fromStdString(deviceId)).arg(scanData.size()));
		
		// 处理扫描数据，可以将其序列化后发送到服务器
		ProcessCameraScanResults(deviceId, scanData);
	});
	
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigCameraTaskError,
	        this, [this](const std::string& deviceId, const std::string& errorMsg) {
		LOG_INFO(QString("相机任务错误: Device=%1, Error=%2")
		    .arg(QString::fromStdString(deviceId)).arg(QString::fromStdString(errorMsg)));
	});
	
	connect(cameraMgr.GetSignals(), &CameraTcpManagerSignals::SigManagerError,
	        this, [this](int errorCode, const std::string& errorMessage) {
		LOG_INFO(QString("相机TCP管理器错误 [%1]: %2")
		    .arg(errorCode).arg(QString::fromStdString(errorMessage)));
	});
	
	// 启动相机TCP服务器（端口6001）
	if (cameraMgr.StartServer(6001)) {
		LOG_INFO("相机TCP管理器启动成功，端口：6001");
	} else {
		LOG_INFO("相机TCP管理器启动失败");
	}
}

void hard2Ser_2_0::UpdateCameraDeviceUI(const std::string& deviceId, bool connected)
{
	// 更新设备状态UI显示
	// 这里可以根据具体的UI需求实现
	if (connected) {
		// 相机设备连接时的UI更新
		// 例如在设备列表中显示该设备为在线状态
	} else {
		// 相机设备断开时的UI更新
		// 例如在设备列表中显示该设备为离线状态
	}
}

void hard2Ser_2_0::ProcessCameraScanResults(const std::string& deviceId, const std::vector<CameraScanData>& scanData)
{
	// 序列化扫描结果数据
	nlohmann::json resultJson;
	resultJson["device_id"] = deviceId;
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
	
	std::string serializedData = resultJson.dump();
	
	LOG_INFO(QString("相机扫描结果序列化完成，数据大小: %1 bytes").arg(serializedData.size()));
	
	// 这里可以将序列化后的数据发送到服务器
	// 例如通过现有的WebSocket或HTTP连接发送到服务器
	// m_connMgr->SendScanResults(serializedData);
}
