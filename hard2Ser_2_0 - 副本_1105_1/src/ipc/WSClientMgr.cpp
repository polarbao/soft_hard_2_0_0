#include "WSClientMgr.h"
#include "global.h"
#include "MessageDefine.h"
#include "HttpRepParser.h"

//----------------------------WSClientMgr----------------------------------------------
//----------------------------WSClientMgr----------------------------------------------
//----------------------------WSClientMgr----------------------------------------------


WSClientMgr::WSClientMgr()
	: m_pImpl(std::make_unique<WSClientMgrImpl>())
{

}

WSClientMgr::~WSClientMgr() = default;


void WSClientMgr::Connect2Ser(const std::string& wsUrl, const std::string& httpbaseUrl)
{
	m_pImpl->Connect2Ser(wsUrl, httpbaseUrl);
}

void WSClientMgr::DisconnectFromSer(bool bBtnClick /*=false*/)
{
	m_pImpl->DisconnectFromSer(bBtnClick);
}


void WSClientMgr::SendHTTPMsg(const HttpMsgBase& msg)
{
	m_pImpl->SendHTTPMsg(msg);
}

void WSClientMgr::SendWSMsg(const WSMsgBase& msg)
{
	m_pImpl->SendWSMsg(msg);
}

void WSClientMgr::SendUnifiedMsg(const UnifiedMessage& msg)
{
	m_pImpl->SendUnifiedMsg(msg);
}

bool WSClientMgr::IsConnected() const
{
	return m_pImpl->IsConnected();
}

bool WSClientMgr::IsHttpCfg() const
{
	return m_pImpl->IsConnected();
}

WSClientSig* WSClientMgr::GetSignals()
{
	return m_pImpl->GetSignals();
}


HttpMsgBase WSClientMgr::CreateHttpMessage(MessageType type, const std::string& payload, const std::vector<DeviceInfo>& devVec/* ={}*/)
{
	return m_pImpl->CreateHttpMessage(type, payload, devVec);

	//if (devVec.size())
	//{
	//}
	//else
	//{
	//	return m_pImpl->CreateHttpMessage(type, payload, std::vector<DeviceInfo>());

	//}
}

//----------------------------WSClientMgrImpl----------------------------------------------
//----------------------------WSClientMgrImpl----------------------------------------------
//----------------------------WSClientMgrImpl----------------------------------------------

WSClientMgrImpl::WSClientMgrImpl()
	: m_wsClientWrap(std::make_unique<WSClientWrapper>())
	, m_httpClientWrap(std::make_unique<HttpClientWrapper>())
	, m_bConnect(false)
	, m_bHttpCfg(false)
	, m_sendThdRunning(false)
	, m_heartbeatThdRunning(false)
	, m_wsReconnectRunning(false)
	, m_wsReconnectCount(0)
	, m_needHttpReconnect(false)
	, m_wsStatus(NetworkStatus::DISCONNECTED)
	, m_httpStatus(NetworkStatus::DISCONNECTED)
{
	//auto self = shared_from_this();

	m_wsClientWrap->SetOnOpenCallback([this]()
	{
		OnWebSocketOpen();
	});

	m_wsClientWrap->SetOnMessageCallback([this](const std::string& msg)
	{
		OnWebSocketMessage(msg);
	});

	m_wsClientWrap->SetOnCloseCallback([this]()
	{
		OnWebSocketClose();
	});

	m_wsClientWrap->SetOnErrorCallback([this](int err, const std::string& msg)
	{
		OnWebSocketError(err, msg);
	});

	// ✅ 恢复HTTP错误处理，使用简化的错误处理逻辑
	m_httpClientWrap->SetOnErrCallback([this](int err, const std::string& msg) {
		LOG_INFO(QString("HTTP client error: %1, %2").arg(err).arg(msg.c_str()));
		m_httpStatus = NetworkStatus::FAILED;
		emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::HTTP, NetworkStatus::FAILED, 
			QString("HTTP错误: %1").arg(msg.c_str()));
		
		// 简化处理：尝试重新配置HTTP客户端
		if (!m_httpBaseUrl.empty()) {
			LOG_INFO(QString("尝试重新配置HTTP连接"));
			m_httpClientWrap->SetBaseUrl(m_httpBaseUrl);
			m_httpClientWrap->SetTimeout(10000);
			m_bHttpCfg = true;
			m_httpStatus = NetworkStatus::CONNECTED;
		}
	});

	m_sendThdRunning = true;
	m_sendThd = std::thread(&WSClientMgrImpl::SendThreadFunction, this);

	//Note:������������
	LOG_INFO(QString::fromLocal8Bit("net_mgr_moudle WSClientMgrImpl_fun �����������ͱ���"));
	StartHeartbeat();
}

WSClientMgrImpl::~WSClientMgrImpl()
{
	DisconnectFromSer();
	// ֹͣ�����߳�
	StopWSReconnect();
	//StopHTTPReconnect();
	// ֹͣ�����߳�
	m_sendThdRunning = false;
	m_sendCV.notify_one(); // ���ѷ����̣߳�ʹ���˳�
	if (m_sendThd.joinable()) 
	{
		m_sendThd.join();
	}
	// ֹͣ�����߳�
	StopHeartbeat();
}

void WSClientMgrImpl::Connect2Ser(const std::string& wsUrl, const std::string& httpBaseUrl)
{
	if (!m_bConnect)
	{
		m_wsSerUrl = wsUrl;
		m_httpBaseUrl = httpBaseUrl;

		if (!GetIsFriLoginStatus())
		{
			// ֹͣ�κ����ڽ��е�����
			StopWSReconnect();
		}

		// ��������״̬
		m_wsStatus = NetworkStatus::CONNECTING;
		emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::WEBSOCKET, NetworkStatus::CONNECTING, u8"��ʼ����WebSocket");


		//����HTTP
		if (!m_httpBaseUrl.empty())
		{
			m_httpClientWrap->SetBaseUrl(m_httpBaseUrl);
			m_httpClientWrap->SetTimeout(10000);
			m_httpClientWrap->AddHeader("Content-Type", "application.json");
			m_bHttpCfg = true;
			LOG_INFO(QString("ipc_moudle http_client_cfg_base_url: %1").arg(m_httpBaseUrl.c_str()));
		}
		// ����WebSocket
		m_wsClientWrap->Connect(m_wsSerUrl);
	}
	//�ж��Ƿ�Ϊ��һ������������ȡ�������򱣳�ԭ��
	g_friLogin = g_friLogin ? !g_friLogin : g_friLogin;
}

void WSClientMgrImpl::DisconnectFromSer(bool bBtnClick /*=false*/)
{
	//�ж��Ƿ�Ϊ��ť����CloseNet
	g_closeNetBtnClick = bBtnClick;
	if (m_bConnect)
	{
		m_wsClientWrap->Disconnect();
		m_bConnect = false;
		emit m_wsSignals.SigConnectStatusChanged(false);
	}
	m_bHttpCfg = false;
}

void WSClientMgrImpl::SendHTTPMsg(const HttpMsgBase& msg)
{
	std::lock_guard<std::mutex> lock(m_sendMtx);
	UnifiedMessage httpMsg(msg);
	m_sendQue.push(httpMsg);
	m_sendCV.notify_one();
}

void WSClientMgrImpl::SendWSMsg(const WSMsgBase& msg)
{
	std::lock_guard<std::mutex> lock(m_sendMtx);
	UnifiedMessage wsMsg(msg);
	m_sendQue.push(wsMsg);
	m_sendCV.notify_one();
}

void WSClientMgrImpl::SendUnifiedMsg(const UnifiedMessage& msg)
{
	std::lock_guard<std::mutex> lock(m_sendMtx);
	m_sendQue.push(msg);
	m_sendCV.notify_one();
}

bool WSClientMgrImpl::IsConnected() const
{
	return m_bConnect;
}

bool WSClientMgrImpl::IsHttpCfg() const
{
	return m_bHttpCfg;
}

void WSClientMgrImpl::StartHeartbeat()
{
	m_heartbeatThdRunning = true;
	m_heartbeatThd = std::thread([this]() 
	{
		while (m_heartbeatThdRunning) 
		{
			std::this_thread::sleep_for(std::chrono::seconds(5)); // ÿ5�뷢��һ������
			if (m_heartbeatThdRunning && m_bConnect &&  m_wsClientWrap->IsConnected())
			{
				try 
				{
					//WebSocketMessage heartbeat_msg;
					//heartbeat_msg.type = MessageType::CLIENT_HEARTBEAT;
					//heartbeat_msg.payload = "{}"; // �������Ŀ���Ϊ��payload
					//SendData(heartbeat_msg);

					WSMsgBase msg;
					msg.msgId = "123456";
					msg.msgType = "heartbeat";
					nlohmann::json j;
					j["data"] = "ping";
					msg.payload = j;
					SendWSMsg(msg);
					LOG_INFO("Sent heartbeat.");
				}
				catch (const std::exception& e) 
				{
					LOG_INFO(QString("Failed to send heartbeat: %1").arg(e.what()));
				}
			}
		}
	});
}

void WSClientMgrImpl::StopHeartbeat()
{
	m_heartbeatThdRunning = false;
	if (m_heartbeatThd.joinable()) 
	{
		m_heartbeatThd.join();
	}
}

void WSClientMgrImpl::SendThreadFunction()
{
	while (m_sendThdRunning) 
	{
		std::unique_lock<std::mutex> lock(m_sendMtx);
		m_sendCV.wait(lock, [this] { return !m_sendQue.empty() || !m_sendThdRunning; });

		if (!m_sendThdRunning && m_sendQue.empty()) 
		{
			break;
		}

		if (!m_sendQue.empty()) 
		{
			UnifiedMessage msg_to_send = m_sendQue.front();
			m_sendQue.pop();
			lock.unlock(); // ��ǰ���������� send ���������߳�


			//CommunicationMethod method = GetCommunicationMethod(msg_to_send.type);
			if (msg_to_send.method == CommunicationMethod::WEBSOCKET)
			{
				SendViaWS(msg_to_send.wsMsg);
			}
			else if (msg_to_send.method == CommunicationMethod::HTTP)
			{
				SnedViaHttp(msg_to_send.httpMsg);
			}
			else
			{
				LOG_INFO(QString("ipc_moudle unknown communication method for msg type:%d").arg(static_cast<int>(msg_to_send.method)));
			}
		}
	}
	LOG_INFO("Send thread stopped.");
}

void WSClientMgrImpl::SendViaWS(const WSMsgBase& msg)
{
	if (m_bConnect && m_wsClientWrap->IsConnected())
	{
		try
		{
			std::string jsonMsg = msg.toJson();
			//--
			if (msg.msgType == "sync_process")
			{
				int a = 1;
			}
			//--
			m_wsClientWrap->Send(jsonMsg);
			LOG_INFO(QString("ipc_moudle send_via_ws msg_info= %1").arg(jsonMsg.c_str()));
		}
		catch (const std::exception& e)
		{
			LOG_INFO(QString("ipc_moudle send_via_ws failed_2_send_ws_msg = %1").arg(e.what()));

		// ✅ 发送失败时缓存消息 - 明确指定WebSocket消息类型
		UnifiedMessage unifiedMsg;
		unifiedMsg.method = CommunicationMethod::WEBSOCKET;
		unifiedMsg.wsMsg = msg;
		CacheMessage(unifiedMsg);

			// ���ӿ����ѶϿ�������״̬
			m_bConnect = false;
			emit m_wsSignals.SigConnectStatusChanged(false);
		}
	}
	else
	{
		// ✅ 网络未连接时缓存消息 - 明确指定WebSocket消息类型
		UnifiedMessage unifiedMsg;
		unifiedMsg.method = CommunicationMethod::WEBSOCKET;
		unifiedMsg.wsMsg = msg;
		CacheMessage(unifiedMsg);
		LOG_INFO(QString("ipc_moudle send_via_ws ws_not_connected, msg_cached = %1").arg(msg.toJson().c_str()));
	}
}

void WSClientMgrImpl::SnedViaHttp(const HttpMsgBase& msg)
{
	if (!m_bHttpCfg)
	{
		// ✅ HTTP未配置时缓存消息 - 明确指定HTTP消息类型
		UnifiedMessage unifiedMsg;
		unifiedMsg.method = CommunicationMethod::HTTP;
		unifiedMsg.httpMsg = msg;
		CacheMessage(unifiedMsg);

		LOG_INFO(QString("ipc_moudle send_via_http_fun http_not_cfg, msg_cached"));
		return;
	}

	try
	{
		//ori
		//std::string path = GetHttpPath(msg.type);
		//std::string jsonMsg = msg.toJson();
		//new
		std::string path = msg.BuildFullUrl();
		std::string jsonMsg = msg.ToHttpBody();


		//����http headers
		auto headers = msg.GetHttpHeaders();
		if (!headers.empty())
		{
			m_httpClientWrap->SetHeaders(headers);
			LOG_INFO(QString("Set HTTP headers, count: %1").arg(headers.size()));
		}


		//post�Ļص�����
		//Note: 0915_test_http_fun sync_post����
		//Note: 0924 todo: this-> shared_from_this
		//auto a = m_httpClientWrap->Post(path, jsonMsg);
		m_httpClientWrap->PostAsync(path, jsonMsg, [this, msg](const HttpRep& rep) 
		{
			if (rep.statusCode >= 200 && rep.statusCode < 300)
			{
				LOG_INFO(QString("HTTP message sent successfully, status: %1").arg(rep.statusCode));
				// �����Ӧ�������ݣ�������Ӧ��Ϣ
				if (!rep.body.empty())
				{
					//TODO: ����msg��API�ӿڣ����������Ϣ��ȡ���������ļ��������к��ڴ���
					auto reqType = ParseHttpRep(msg);
					switch (reqType)
					{
						case MessageType::CLIENT_HTTP_CONN:
						{
							auto response = BaseSerResp::CreateResponse(rep.body);
							if (response->IsSuccess())
							{
								auto ret = true;
								//����login_token_info����
								UserResp* uResponse = dynamic_cast<UserResp*>(response.get());
								//m_loginParam = uResponse->userParam;
								m_logintoken = uResponse->token;
								////��ȡ��login_token�󣬽����豸���ݻ�ȡ����
								auto sendDevMsg = CreateHttpMessage(MessageType::CLIENT_GET_DEV_INFO, "http://shop.moonbii.net");
								SendHTTPMsg(sendDevMsg);


								//m_bLoginSer = true;
								//emit SigSendReplyInfo(QString::fromStdString(resp));
								//printLog(QString::fromLocal8Bit("��¼�ɹ�,���أ�") + QString::fromStdString(resp));
							}

							////json_body_parse
							//WSMsgBase msg = WSMsgBase::fromJson(rep.body);
							////�����źŷ�����Ӧ��Ϣ
							//emit m_wsSignals.SigMsgRecevied(QString::number(static_cast<int>(msg.type)), msg);
							LOG_INFO(QString("cur_http_ipc_recv_body, http_type = CLIENT_HTTP_CONN, body  = %1").arg(QString::fromStdString(rep.body)));


							//msg.payload = j.value("payload", nlohmann::json{});
							//return msg;
							break;
						}
						case MessageType::CLIENT_LOGIN_TOKEN:

							break;
						case MessageType::CLIENT_OSS_TOKEN:

							break;
						case MessageType::CLIENT_UPLOAD_OSS_FILE:

							break;
						case MessageType::CLIENT_DOWNLOAD_OSS_FILE:

							break;
						case MessageType::CLIENT_GET_ORDERS_INFO:

							break;
						case MessageType::CLIENT_GET_USER_INFO:

							break;
						case MessageType::CLIENT_GET_DEV_INFO:
						{
							auto response = BaseSerResp::CreateResponse(rep.body);
							if (response->IsSuccess())
							{
								auto ret = true;
								//����login_token_info����
								DevBindResp* uResponse = dynamic_cast<DevBindResp*>(response.get());
								//�豸ע�ᴦ��
								emit m_wsSignals.SigBindRegDev(*uResponse);

								//m_bLoginSer = true;
								//emit SigSendReplyInfo(QString::fromStdString(resp));
								//printLog(QString::fromLocal8Bit("��¼�ɹ�,���أ�") + QString::fromStdString(resp));
							}

							////json_body_parse
							//WSMsgBase msg = WSMsgBase::fromJson(rep.body);
							////�����źŷ�����Ӧ��Ϣ
							//emit m_wsSignals.SigMsgRecevied(QString::number(static_cast<int>(msg.type)), msg);
							LOG_INFO(QString("cur_http_ipc_recv_body, http_type = CLIENT_GET_DEV_INFO, body = %1").arg(QString::fromStdString(rep.body)));
							break;
						}
						case MessageType::CLIENT_GET_REG_RUN_DEV_INFO:
						{
							auto response = BaseSerResp::CreateResponse(rep.body);
							if (response->IsSuccess())
							{
								//�����źţ��������ݰ��룬���豸����Ϊ����״̬
								auto ret = true;
								//����login_token_info����
								DevSereMapResp* uResponse = dynamic_cast<DevSereMapResp*>(response.get());
								//�豸ע�ᴦ��
								emit m_wsSignals.SigRegDevTaskSync(*uResponse);
							}
							LOG_INFO(QString("cur_http_ipc_recv_body, http_type = CLIENT_GET_REG_RUN_DEV_INFO, body = %1").arg(QString::fromStdString(rep.body)));
							break;
						}
						case MessageType::UNKNOWN:
					default:
						break;
					}
					//auto a = rep.body;
					//try
					//{
					//	WSMsgBase msg = WSMsgBase::fromJson(rep.body);
					//	//�����źŷ�����Ӧ��Ϣ
					//	emit m_wsSignals.SigMsgRecevied(QString::number(static_cast<int>(msg.type)), msg);
					//	LOG_INFO(QString("%1").arg(QString::fromStdString(rep.body)));
					//}
					//catch (const std::exception& e)
					//{
					//	LOG_INFO(QString("ipc_moudule send_via_http failed_2_http_response_%1").arg(e.what()));
					//}
				}
				else
				{
				LOG_INFO(QString("ipc_moudule send_via_http http_request_failed, status_%1, body_%2").arg(rep.statusCode).arg(rep.body.c_str()));
				// ✅ HTTP发送失败时缓存消息 - 明确指定HTTP消息类型
				UnifiedMessage unifiedMsg;
				unifiedMsg.method = CommunicationMethod::HTTP;
				unifiedMsg.httpMsg = msg;
				CacheMessage(unifiedMsg);
				}
			}
		});
		LOG_INFO(QString("ipc_moudule send_via_http send_http_msg_%1, %2").arg(path.c_str()).arg(jsonMsg.c_str()));
	}
	catch (const std::exception& e)
	{
		// ✅ 发送异常时缓存消息 - 明确指定HTTP消息类型
		UnifiedMessage unifiedMsg;
		unifiedMsg.method = CommunicationMethod::HTTP;
		unifiedMsg.httpMsg = msg;
		CacheMessage(unifiedMsg);
		LOG_INFO(QString("ipc_moudule send_via_http failed_2_send_http_msg = %1").arg(e.what()));
	}
}



MessageType WSClientMgrImpl::ParseHttpRep(const HttpMsgBase& msg)
{
	auto ret = MessageType::UNKNOWN;
	auto apiPath = msg.urlData.find(EURLType::API_PATH);
	ret = GetHttpPathType(apiPath->second);
	return ret;
}

WSMsgBase WSClientMgrImpl::ConvertToWSMsg(const WebSocketMessage& old_msg)
{
	return WSMsgBase();
}


HttpMsgBase WSClientMgrImpl::CreateHttpMessage(MessageType type, const std::string& baseURL, const std::vector<DeviceInfo>& devVec /*={}*/)
{
	HttpMsgBase httpMsg;
	httpMsg.strUrl = m_httpBaseUrl;
	httpMsg.bAppendix = false;
	httpMsg.bSerialBody = false;

	// ����API·��
	httpMsg.urlData[EURLType::API_PATH] = GetHttpPath(type);

	//HTTP ������������
	switch (type)
	{

		case MessageType::CLIENT_HTTP_CONN:
		{
			httpMsg.headerInfo["Content-Type"] = "application/json";
			httpMsg.bodyInfo["phone_number"] = "15557102422";
			httpMsg.bodyInfo["phone_code"] = "123456";
			break;
		}
		case MessageType::CLIENT_LOGIN_TOKEN:
			break;
		case MessageType::CLIENT_OSS_TOKEN:
			break;
		case MessageType::CLIENT_UPLOAD_OSS_FILE:
			break;
		case MessageType::CLIENT_DOWNLOAD_OSS_FILE:
			break;
		case MessageType::CLIENT_GET_ORDERS_INFO:
			break;
		case MessageType::CLIENT_GET_USER_INFO:
			break;
		//��������ʱ����ȡ�����ڷ��������õ�Ӳ���豸
		case MessageType::CLIENT_GET_DEV_INFO:
		{
			if (!m_logintoken.empty())
			{
				httpMsg.headerInfo["Content-Type"] = "application/json";
				httpMsg.headerInfo["token"] = m_logintoken;
			}
			break;
		}
		//��������ʱ����ȡ�������д��������е�Ӳ���豸
		case MessageType::CLIENT_GET_REG_RUN_DEV_INFO:
		{
			//// ��������JSON
			//nlohmann::json reqBody;
			//nlohmann::json devArr = nlohmann::json::array();
			//for (const auto& dev : devVec) 
			//{
			//	devArr.push_back(dev.devId);
			//}
			//httpMsg.headerInfo["Content-Type"] = "application/json";
			//httpMsg.bodyInfo["device_ids"] = devArr.dump();
			std::string body;
			auto devData = devVec;
			for (const auto& dev : devData)
			{
				body.append(dev.devId + ",");
			}
			body.pop_back();
			httpMsg.bodyInfo["device_ids"] = body;

			break;
		}
		default:
			break;
	}
	return httpMsg;
}



void WSClientMgrImpl::OnWebSocketOpen()
{
	m_bConnect = true;
	//LOG_INFO("WebSocket connected to %s", m_wsSerUrl.c_str());
	// if (connection_status_callback_) {
	//     connection_status_callback_(true);
	// }
	m_wsStatus = NetworkStatus::CONNECTED;
	m_httpStatus = NetworkStatus::CONNECTED; // HTTPҲ���Ϊ������
	LOG_INFO(QString("WebSocket connected to %1").arg(m_wsSerUrl.c_str()));

	emit m_wsSignals.SigConnectStatusChanged(true);
	emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::WEBSOCKET, NetworkStatus::CONNECTED, u8"WebSocket���ӳɹ�");
	emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::HTTP, NetworkStatus::CONNECTED, u8"HTTP����׼������");


	//WebSocket���ӳɹ�����������Ϣ
	ProcessCachedMessages();

}

//WS_Recv
void WSClientMgrImpl::OnWebSocketMessage(const std::string& msg)
{
	//LOG_INFO("Received message: %s", msg.c_str());
	try 
	{
		WSMsgBase wsMsg = WSMsgBase::fromJson(msg);
		// auto it = message_callbacks_.find(wsMsg.type);
		// if (it != message_callbacks_.end()) {
		//     it->second(wsMsg);
		// }
		//WS_��������_rep
		if ( wsMsg.msgType == "heartbeat" || wsMsg.type == MessageType::CLIENT_HEARTBEAT)
		{
			auto str = wsMsg.payload.dump();
			//Todo: ����payload
			emit m_wsSignals.SigHeartBeatAckReceived();
		}
		//WS_���������·�_req
		else if(wsMsg.msgType == "device_task_op" && wsMsg.type == MessageType::SER_DISPATCH_TASK)
		{
			//Todo: ����payload
			auto str = wsMsg.payload.dump();
			emit m_wsSignals.SigMsgRecevied(QString::number(static_cast<int>(wsMsg.type)), wsMsg);
		}
		//WS_�豸״̬ͬ��_req
		else if(wsMsg.msgType == "sync_device" || wsMsg.type == MessageType::CLIENT_SYNC_DEV_STATUS)
		{
			//Todo: task_dispatch
			//parse_payload
			auto str = wsMsg.payload.dump();
			emit m_wsSignals.SigMsgRecevied(QString::number(static_cast<int>(wsMsg.type)), wsMsg);
		}
		//WS_����״̬ͬ������_rep
		else if(wsMsg.msgType == "sync_process" || wsMsg.type == MessageType::CLIENT_SYNC_TASK_STATUS)
		{
			//Todo: task_dispatch
			//parse_payload
			auto str = wsMsg.payload.dump();
			emit m_wsSignals.SigMsgRecevied(QString::number(static_cast<int>(wsMsg.type)), wsMsg);
		}
		else
		{
			//Todo: task_dispatch
			//parse_payload
			auto str = wsMsg.payload.dump();
			emit m_wsSignals.SigMsgRecevied(QString::number(static_cast<int>(wsMsg.type)), wsMsg);
		}
	}
	catch (const nlohmann::json::exception& e) 
	{
		LOG_INFO(QString("JSON parsing error: %1, message: %1").arg(e.what()).arg(msg.c_str()));
	}
	catch (const std::exception& e) 
	{
		LOG_INFO(QString("Error processing message: %1, message: %1").arg(e.what()).arg(msg.c_str()));
	}
}

void WSClientMgrImpl::OnWebSocketClose()
{
	m_bConnect = false;
	m_wsStatus = NetworkStatus::DISCONNECTED;
	LOG_INFO("WebSocket disconnected.");
	// if (connection_status_callback_) {
	//     connection_status_callback_(false);
	// }
	emit m_wsSignals.SigConnectStatusChanged(false);
	emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::WEBSOCKET, NetworkStatus::DISCONNECTED, u8"WebSocket���ӶϿ�");

	// ����WebSocket���������߼�
	if (ShouldAutoReconnect())
	{
		HandleWSDisconnection();
	}
	else
	{
		LOG_INFO(u8"WebSocket�����������û��ֶ��ر����������ԭ�������Զ�����");
	}

}

void WSClientMgrImpl::OnWebSocketError(int err, const std::string& msg)
{
	m_bConnect = false;
	m_wsStatus = NetworkStatus::DISCONNECTED;
	LOG_INFO(QString("WebSocket error: %1, %2").arg(err).arg(msg.c_str()));
	// if (connection_status_callback_) {
	//     connection_status_callback_(false);
	// }
	emit m_wsSignals.SigConnectStatusChanged(false);
	emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::WEBSOCKET, NetworkStatus::FAILED, QString(u8"WebSocket����: %1").arg(msg.c_str()));

	// ����WebSocket���������߼�
	if (ShouldAutoReconnect())
	{
		HandleWSDisconnection();
	}
	else
	{
		LOG_INFO(QString(u8"WebSocket����(%1)�������û��ֶ��ر����������ԭ�������Զ�����").arg(err));

	}
}

void WSClientMgrImpl::OnHttpError(int err, const std::string& msg)
{
	LOG_INFO(QString(u8"HTTP client error: %1, %2").arg(err).arg(msg.c_str()));
	// HTTP����Ӱ��WebSocket����״̬��������ͨ���ź�֪ͨUI
	// ���Կ�������ר�ŵ�HTTP�����ź�

	m_httpStatus = NetworkStatus::FAILED;
	emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::HTTP, NetworkStatus::FAILED, QString(u8"HTTP����: %1").arg(msg.c_str()));
}

void WSClientMgrImpl::StopWSReconnect()
{
	m_wsReconnectRunning = false;
	if (m_wsReconnectThd.joinable()) 
	{
		m_wsReconnectThd.join();
	}
	// �����̶߳���ΪĬ��״̬
	m_wsReconnectThd = std::thread();
}


void WSClientMgrImpl::AttemptWSReconnect()
{
	m_wsReconnectCount++;
	emit m_wsSignals.SigReconnectAttempt(ConnectionType::WEBSOCKET, m_wsReconnectCount, MAX_WS_RECONNECT_ATTEMPTS);

	LOG_INFO(QString(u8"����WebSocket����, �� %1/%2 ��").arg(m_wsReconnectCount).arg(MAX_WS_RECONNECT_ATTEMPTS));

	try
	{
		m_wsClientWrap->Connect(m_wsSerUrl);
		// �ȴ����ӽ�� (�򵥵���ʱ���)
		std::this_thread::sleep_for(std::chrono::milliseconds(2000));
		if (m_wsClientWrap->IsConnected())
		{
			OnWSReconnectSuccess();
		}
	}
	catch (const std::exception& e)
	{
		LOG_INFO(QString(u8"WebSocket����ʧ��: %1").arg(e.what()));
	}
}

void WSClientMgrImpl::OnWSReconnectSuccess()
{
	LOG_INFO(u8"WebSocket�����ɹ�");

	m_bConnect = true;
	m_wsStatus = NetworkStatus::CONNECTED;
	emit m_wsSignals.SigConnectStatusChanged(true);
	emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::WEBSOCKET, NetworkStatus::CONNECTED, u8"WebSocket�����ɹ�");

	// ��������ֹͣ��־���������߳���Ȼ����
	m_wsReconnectRunning = false;

	// WebSocket�����ɹ�����������HTTP
	if (m_needHttpReconnect)
	{
		m_httpClientWrap->SetBaseUrl(m_httpBaseUrl);
		m_httpClientWrap->SetTimeout(5000);
		m_httpClientWrap->AddHeader("Content-Type", "application/json");

		// ͨ��ping�ӿڲ���HTTP�����Ƿ�����
		if (TestHTTPConnectionWithPing())
		{
			m_bHttpCfg = true;
			m_httpStatus = NetworkStatus::CONNECTED;
			m_needHttpReconnect = false;
			emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::HTTP, NetworkStatus::CONNECTED, u8"HTTP�����ɹ�");
		}
	}
	//����ws�������߼�
	//StopWSReconnect();
}


void WSClientMgrImpl::HandleWSDisconnection()
{
	LOG_INFO(QString(u8"����WebSocket����"));

	// ��ֹ�ظ�����
	if (m_wsReconnectRunning) 
	{
		LOG_INFO(QString(u8"WebSocket�������ڽ����У������ظ�����"));
		return;
	}

	// 1. �ж�HTTP����״̬���򻯼�飬������������
	bool httpConnected = m_bHttpCfg && (m_httpStatus == NetworkStatus::CONNECTED);
	LOG_INFO(QString(u8"WebSocket����ʱHTTP����״̬: %1").arg(httpConnected ? u8"��������" : u8"���ӶϿ�"));

	// 2. ����HTTP����
	if (httpConnected) 
	{
		// HTTP�Դ�������״̬���ȶϿ�HTTP����
		LOG_INFO(QString(u8"HTTP���������������Ͽ�HTTP����"));
		m_bHttpCfg = false;
		m_httpStatus = NetworkStatus::DISCONNECTED;
		emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::HTTP, NetworkStatus::DISCONNECTED, u8"��WebSocket�����������Ͽ�HTTP");
	}

	// 3. ���HTTP��Ҫ����������WebSocket����
	m_needHttpReconnect = true;
	StartWSReconnectInternal();

}


void WSClientMgrImpl::StartWSReconnectInternal()
{
	LOG_INFO(QString("����WebSocket�ڲ�����������״̬��飩"));

	// ֹͣ�κ����ڽ��е������߳�
	if (m_wsReconnectRunning || m_wsReconnectThd.joinable())
	{
		StopWSReconnect();
	}

	m_wsReconnectCount = 0;
	m_wsReconnectRunning = true;
	m_wsStatus = NetworkStatus::RECONNECTING;
	//������������״̬Ϊ�棬Ĭ��Ϊ��
	g_netReconnectStatus = true;

	emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::WEBSOCKET, NetworkStatus::RECONNECTING, u8"��ʼWebSocket����");

	m_wsReconnectThd = std::thread([this]()
	{
		while (m_wsReconnectRunning && m_wsReconnectCount < MAX_WS_RECONNECT_ATTEMPTS)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(WS_RECONNECT_INTERVAL_MS));
			if (!m_wsReconnectRunning)
			{
				break;
			}
			AttemptWSReconnect();
		}

		if (m_wsReconnectCount >= MAX_WS_RECONNECT_ATTEMPTS)
		{
			m_wsStatus = NetworkStatus::FAILED;
			emit m_wsSignals.SigReconnectFailed(ConnectionType::WEBSOCKET, u8"���������������");
			emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::WEBSOCKET, NetworkStatus::FAILED, u8"WebSocket����ʧ��");
		}

		m_wsReconnectRunning = false;
	});
}

bool WSClientMgrImpl::TestHTTPConnectionWithPing()
{
	try 
	{
		LOG_INFO(QString(u8"��ʼHTTP ping���Ӳ���"));

		// ����GET����ping�ӿ�
		HttpRep response = m_httpClientWrap->Get("/ping");

		LOG_INFO(QString(u8"HTTP ping��Ӧ״̬��: %1").arg(response.statusCode));
		LOG_INFO(QString(u8"HTTP ping��Ӧ����: %1").arg(response.body.c_str()));

		// ���״̬��
		if (response.statusCode < 200 || response.statusCode >= 300) 
		{
			LOG_INFO(QString(u8"HTTP pingʧ�ܣ�״̬��: %1").arg(response.statusCode));
			return false;
		}

		// ������ӦJSON
		if (!response.body.empty() && response.statusCode == 200)
		{
			LOG_INFO(QString(u8"HTTP ping���Գɹ���������ȷ��pong��Ӧ"));
			return true;
		}
		else
		{
			LOG_INFO(QString(u8"HTTP ping��ӦΪ��"));
			return false;
		}

		//// ������ӦJSON
		//if (!response.body.empty())
		//{
		//	try 
		//	{
		//		nlohmann::json jsonResponse = nlohmann::json::parse(response.body);
		//		// ����Ƿ����message�ֶ���ֵΪ"pong"
		//		if (jsonResponse.contains("message") && jsonResponse["message"] == "pong") 
		//		{
		//			LOG_INFO("HTTP ping���Գɹ���������ȷ��pong��Ӧ");
		//			return true;
		//		}
		//		else 
		//		{
		//			LOG_INFO(QString("HTTP ping��Ӧ��ʽ����ȷ������{\"message\":\"pong\"}��ʵ��: %1").arg(response.body.c_str()));
		//			return false;
		//		}
		//	}
		//	catch (const nlohmann::json::exception& e) 
		//	{
		//		LOG_INFO(QString("HTTP ping��ӦJSON����ʧ��: %1, ��Ӧ����: %2").arg(e.what()).arg(response.body.c_str()));
		//		return false;
		//	}
		//}
		//else 
		//{
		//	LOG_INFO("HTTP ping��ӦΪ��");
		//	return false;
		//}
	}
	catch (const std::exception& e) 
	{
		LOG_INFO(QString(u8"HTTP ping���Ӳ����쳣: %1").arg(e.what()));
		return false;
	}
}

bool WSClientMgrImpl::CheckWebSocketConnection()
{
	try 
	{
		LOG_INFO("���WebSocket����״̬");

		// ����������״̬
		if (!m_bConnect || !m_wsClientWrap->IsConnected()) 
		{
			LOG_INFO("WebSocket����״̬��飺δ����");
			return false;
		}

		// ���Է���һ��������Ϣ����֤�����Ƿ�����
		// ���������ȼ򵥼������״̬
		LOG_INFO("WebSocket����״̬��飺����");
		return true;
	}
	catch (const std::exception& e) 
	{
		LOG_INFO(QString("WebSocket����״̬����쳣: %1").arg(e.what()));
		return false;
	}
}

bool WSClientMgrImpl::CheckHTTPConnection()
{
	try {
		LOG_INFO("���HTTP����״̬");

		// ����������״̬
		if (!m_bHttpCfg) {
			LOG_INFO("HTTP����״̬��飺δ����");
			return false;
		}

		// ͨ��ping�ӿڲ���HTTP����
		return TestHTTPConnectionWithPing();
	}
	catch (const std::exception& e) {
		LOG_INFO(QString("HTTP����״̬����쳣: %1").arg(e.what()));
		return false;
	}
}

void WSClientMgrImpl::DisconnectAllConnections()
{
	LOG_INFO(QString(u8"�����Ͽ�������������"));

	try 
	{
		// �Ͽ�WebSocket����
		if (m_bConnect && m_wsClientWrap->IsConnected()) 
		{
			LOG_INFO(QString(u8"�����Ͽ�WebSocket����"));
			m_wsClientWrap->Disconnect();
			m_bConnect = false;
			m_wsStatus = NetworkStatus::DISCONNECTED;
			emit m_wsSignals.SigConnectStatusChanged(false);
			emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::WEBSOCKET, NetworkStatus::DISCONNECTED, u8"�����Ͽ�WebSocket����");
		}

		//// �Ͽ�HTTP����
		//if (m_bHttpCfg) {
		//	LOG_INFO("�����Ͽ�HTTP����");
		//	m_bHttpCfg = false;
		//	m_httpStatus = NetworkStatus::DISCONNECTED;
		//	emit m_wsSignals.SigNetworkStatusChanged(ConnectionType::HTTP, NetworkStatus::DISCONNECTED, "�����Ͽ�HTTP����");
		//}

		// ���ݵȴ���ȷ���Ͽ��������
		std::this_thread::sleep_for(std::chrono::milliseconds(1000));

		LOG_INFO(QString(u8"�������������ѶϿ�"));
	}
	catch (const std::exception& e) 
	{
		LOG_INFO(QString(u8"�Ͽ����������쳣: %1").arg(e.what()));
	}
}

bool WSClientMgrImpl::ShouldAutoReconnect()
{
	// 1. ����û��Ƿ��ֶ��ر������簴ť
	if (GetIsCloseNetBtnStatus()) 
	{
		LOG_INFO(QString(u8"�û��ֶ��ر������簴ť�������Զ�����"));
		return false;
	}

	// 2. ��鵱ǰ�Ƿ��Ѿ���������
	if (m_wsReconnectRunning) 
	{
		LOG_INFO(QString(u8"WebSocket�������ڽ����У������ظ�����"));
		return false;
	}

	// 3. ����Ƿ���ҵ���߳��ڹ�����������Ը��ݾ���ҵ��������չ��
	// ���磺��鷢�Ͷ��С�����״̬��
	if (m_sendThdRunning || m_heartbeatThdRunning) 
	{
		LOG_INFO(QString(u8"��⵽ҵ���߳����ڹ����������Զ�����"));
		return true;
	}

	// ✅ 4. 检查HTTP健康状态
	if (m_bHttpCfg && !IsHTTPHealthy()) {
		LOG_INFO(QString("HTTP连接不健康，允许重连以恢复HTTP"));
		return true;
	}

	// 5. Ĭ���������������
	LOG_INFO(QString(u8"�������������������Զ�����"));
	return true;
}

// ✅ HTTP健康检查方法实现
bool WSClientMgrImpl::IsHTTPHealthy()
{
	if (!m_bHttpCfg) {
		LOG_INFO(QString("HTTP未配置，视为不健康"));
		return false;
	}
	
	try {
		// 使用ping测试检查HTTP连接健康状态
		bool healthy = TestHTTPConnectionWithPing();
		LOG_INFO(QString("HTTP健康检查结果: %1").arg(healthy ? "健康" : "不健康"));
		return healthy;
	}
	catch (const std::exception& e) {
		LOG_INFO(QString("HTTP健康检查异常: %1").arg(e.what()));
		return false;
	}
}

void WSClientMgrImpl::CacheMessage(const UnifiedMessage& msg)
{
	std::lock_guard<std::mutex> lock(m_cacheMtx);

	// ��黺������Ƿ�����
	if (m_cacheQue.size() >= MAX_CACHED_MESSAGES)
	{
		// �Ƴ��������Ϣ
		m_cacheQue.pop();
		LOG_INFO(QString(u8"��������������Ƴ��������Ϣ"));
	}

	// ��������Ϣ���������
	m_cacheQue.push(msg);
	LOG_INFO(QString(u8"��Ϣ�ѻ��棬���д�С: %1/%2����Ϣ����: %3")
		.arg(m_cacheQue.size())
		.arg(MAX_CACHED_MESSAGES)
		.arg(static_cast<int>(msg.method)));
}


void WSClientMgrImpl::ProcessCachedMessages()
{
	std::lock_guard<std::mutex> lock(m_cacheMtx);

	if (m_cacheQue.empty())
	{
		return;
	}

	LOG_INFO(QString(u8"��ʼ����������Ϣ�����д�С: %1").arg(m_cacheQue.size()));

	while (!m_cacheQue.empty())
	{
		UnifiedMessage cacheMsg = m_cacheQue.front();
		m_cacheQue.pop();
		
		//��������Ϣ���¼��絽���Ͷ���
		{
			std::lock_guard<std::mutex> sendLock(m_sendMtx);
			m_sendQue.push(cacheMsg);
		}
		//֪ͨ�����߳�
		m_sendCV.notify_one();
		LOG_INFO(QString(u8"������Ϣ�����¼��뷢�Ͷ��У�����: %1").arg(static_cast<int>(cacheMsg.method)));
	}
	LOG_INFO(QString(u8"���л�����Ϣ�����·���"));
}

void WSClientMgrImpl::ClearCacheMessages()
{
	std::lock_guard<std::mutex> lock(m_cacheMtx);
	size_t cnt = m_cacheQue.size();

	// ��ջ������
	std::queue<UnifiedMessage> emptyQue;
	m_cacheQue.swap(emptyQue);
	LOG_INFO(QString(u8"����ջ�����Ϣ���У������Ϣ��: %1").arg(cnt));
}

size_t WSClientMgrImpl::GetCachedMessages()
{
	std::lock_guard<std::mutex> lock(m_cacheMtx);
	return m_cacheQue.size();
}

