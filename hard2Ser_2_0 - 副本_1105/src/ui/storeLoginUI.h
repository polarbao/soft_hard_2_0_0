#pragma once

#include <QWidget>
#include <QPushButton>
#include <QButtonGroup>
#include <QLineEdit>
#include <QTextEdit>
#include <QLabel>
#include <QListWidget>

#include "MessageDefine.h"



class StoreLoginUI : public QWidget
{
    Q_OBJECT

public:
	StoreLoginUI(QWidget *parent = nullptr);

    ~StoreLoginUI();


	void Init();


	void PrintLogInfo(const QString& msg);


private:
	void InitUI();
	void InitConnect();
	void SetDefaultParam();

	// 1015_add
	void UpdateButtonStates(bool bConn);


public slots:
	// 按钮组触发操作
	void OnBtnClicked(int btnIdx);
	//同步WS长连接状态
	void OnConnStatucChange(bool bConn);

	// 1015_add_新增网络状态处理函数
	void OnNetworkStatusChanged(ConnectionType connType, NetworkStatus status, const QString& message = "");
	void OnReconnectAttempt(ConnectionType connType, int attemptCount, int maxAttempts);
	void OnReconnectFailed(ConnectionType connType, const QString& reason);


signals:
	void SigLoinSerOper(const LoginMsg& msg);
	void SigLogoutSerOper(const LoginMsg& msg);
	void SigStoreIdLogin();
	void SigLoginBindDev();

	//void SigLoinSerOper(const LoginMsg& msg);

private:
	//Data
	//std::unique_ptr<IWSClientMgr> m_connMgr;
	//std::unique_ptr<IWorkThdMgr> m_workMgr;
	
	//QTimer* m_devRegTimer;

	//QList<QLabel*> m_devLabList;
	//QMap<QString, QLabel*> m_LabMap;
	LoginMsg m_loginInfo;
	QButtonGroup* m_btnGroup;

	//UI
	QLabel* m_status;
	QLineEdit* m_storeId;
	QLineEdit* m_userName;
	QLineEdit* m_pwd;
	QLineEdit* m_wsUrl;
	QLineEdit* m_httpUrl;
	QLineEdit* m_httpPort;


	//QTextEdit* m_logDisplayEdit;
	//QListWidget* m_devStatusWidget;

	//QMap<QString, QPushButton*> m_workStartBtn;
	//QMap<QString, QPushButton*> m_workStopBtn;

	

	//QLineEdit* m_ipEdit;
	//QLineEdit* m_portEdit;
	//QLineEdit* m_userEdit;
	//QLineEdit* m_passwdEdit;

	//QPushButton* m_pConnBtn;
	//QPushButton* m_pDisconnBtn;


	//QLineEdit* m_urlPathEdit;
	//QComboBox* m_methodComboBox;
	//QLineEdit* m_paramEdit;
	//QPushButton* m_actionBtn;
	//QPushButton* m_getOssBtn;
	//QPushButton* m_queryListBtn;

	//QPushButton* m_getLoginBtn;
	//QPushButton* m_uploadFileBtn;
	//QPushButton* m_downFileBtn;
	//QPushButton* m_updateOderBtn;
	//QPushButton* m_orderDetailBtn;

	//QLineEdit* m_serialNum;	//订单流水号
	//QLineEdit* m_pURLEdit;	//URL数据
	//QTextEdit* m_logTextEdit;
	//QLabel * m_pConnStatusLab;
};
