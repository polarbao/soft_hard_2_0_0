#pragma once

#include <atomic>
#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <functional>
#include <regex>

#include <QObject>
#include <QMetaType>
#include <QString>
#include <QDateTime>
#include <QMap>

#include "CLogManager.h"



//----------------------------enum-------------------------------------
//----------------------------enum-------------------------------------



//----------------------------UI_ENUM----------------------------
//----------------------------UI_ENUM----------------------------
//----------------------------UI_ENUM----------------------------
namespace EUI
{
	typedef enum DevOperType
	{
		EDOT_Begin,
		EDOT_Dispatch,
		EDOT_Stoppage,
		EDOT_Cancel,
		EDOT_Complete,
		EDOT_End
	}EDOT;
	Q_DECLARE_METATYPE(EDOT)


	typedef enum InitOperType
	{
		EIOT_Begin = EDOT_End + 1,
		EIOT_Conn,
		EIOT_Disconn,
		EIOT_Login,
		EIOT_LoginBindDev,
		EIOT_OSSToken,
		EIOT_HTTPConn,
		EIOT_HTTPDisconn,
		EIOT_WSChange,
		EIOT_HttpChange,
		EIOT_End
	}EIOT;
	Q_DECLARE_METATYPE(EIOT)



	typedef enum MoveUIBtnType
	{
		EMUIBT_Begin = EDOT_End + 1,
		//按钮分类
		EMUIBT_XAxis,
		EMUIBT_YAxis,
		EMUIBT_ZAxis,
		//具体btn类型
		EMUIBT_XAxisForward,
		EMUIBT_XAxisBackward,

		EMUIBT_YAxisForward,
		EMUIBT_YAxisBackword,

		EMUIBT_ZAxisForward,
		EMUIBT_ZAxisBackward,
		EMUIBT_Reset,
		EMUIBT_EmergencyStop,
		EMUIBT_Stop,
		EMUIBT_End
	}EMUIBT;
	Q_DECLARE_METATYPE(EMUIBT)
}

namespace ELOGIC
{
	typedef enum WorkType
	{
		EWT_Begin,
		EWT_ScanWork,
		EWT_ManuWork,
		EWT_StickWork,
		EWT_End
	}EWT;
	Q_DECLARE_METATYPE(EWT)


}


/*
手指枚举定义数据
const (
	LeftHand_Finger_1  = 101 //大拇指
	LeftHand_Finger_2  = 102 //食指
	LeftHand_Finger_3  = 103 //中指
	LeftHand_Finger_4  = 104 //无名指
	LeftHand_Finger_5  = 105 //小指
	RightHand_Finger_1 = 201 //大拇指
	RightHand_Finger_2 = 202 //食指
	RightHand_Finger_3 = 203 //中指
	RightHand_Finger_4 = 204 //无名指
	RightHand_Finger_5 = 205 //小指

	const (
	GetOrderErrCode           = 1001
	UploadNailModelErrCode    = 1002
	GetServicePlanErrCode     = 1003
	SetServiceProgressErrCode = 1004
)

const (
	OrderNotExistErrMsg       = "服务单不存在"
	FingerModelNotExistErrMsg = "服务单指甲模型未上传"
	PlanNotGenerateErrMsg     = "服务单方案未完成"
	StoreNotCompareErrMsg     = "服务单店铺未匹配"
)

0729 模拟完整流程
const (
	ChildService_CutNail   = 1 // 修剪本甲
	ChildService_NailPlan  = 2 // 美甲定制
	ChildService_MakeNail  = 3 // 智能美甲
	ChildService_NailClean = 4 // 保湿护理
)
*/

////服务器返回错误类型
//typedef enum SerResErrType
//{
//	ESRET_TokenExpire = 10002,
//	ESRET_GetOssParam,
//	ESRET_UploadMulti,
//	ESRET_UploadSingle,
//	ESRET_DownloadMulti,
//	ESRET_DownloadSingle,
//	ESRET_End
//
//}ESerResErrType;
//Q_DECLARE_METATYPE(ESerResErrType)
//
//
//typedef enum TestBtnType
//{
//	ETBT_Begin,
//	ETBT_Login,
//	ETBT_GetOssParam,
//	ETBT_UploadMulti,
//	ETBT_UploadSingle,
//	ETBT_DownloadMulti,
//	ETBT_DownloadSingle,
//	ETBT_QueryAllFile,
//	ETBT_GetLoginStatus,
//	ETBT_Upload2Ser,
//	ETBT_Down2Ser,
//	ETBT_UpdateOrderProcess,
//	ETBT_OrderDetail,
//	ETBT_CurProcess,
//	ETBT_End
//
//}ETestBtnType;
//Q_DECLARE_METATYPE(ETestBtnType)
//
//typedef enum UrlOperType
//{
//	EUrl_Begin = ETBT_End + 1,
//	EUrl_Login,
//	EUrl_LoginStatus,
//	EUrl_GetOssToken,
//	EUrl_UploadNailData,
//	EUrl_GetAlgNailData,
//	EUrl_UpdateSerStep,
//	EUrl_GetSerOrderDetail,
//	EUrl_End
//}EURLType;
//Q_DECLARE_METATYPE(EURLType)
//
//
//
//
////手指名称
//typedef enum HandleProcessType
//{
//	EHP_Begin = EUrl_End + 1,       // 卸除甲面    
//	EHP_RemoveNail,
//	EHP_ProducedNail,	  // 甲面制作
//	EHP_StickNail,		  // 甲面贴合
//	EHP_End
//}EHandleProcessType;
//Q_DECLARE_METATYPE(EHandleProcessType)
//
////手指名称
//typedef enum HandleProcessDetailType
//{
//	EHPD_Begin = EHP_End + 1,
//	EHPD_RemoveScan,			// 卸除甲面    
//	EHPD_RemoveOper,
//	EHPD_ProducedScan,			// 甲面制作
//	EHPD_StickScan,
//	EHPD_StickOper,
//	EHPD_StickScanF,			// 甲面贴合
//	EHPD_End
//
//}EHandleProcessDetailType;
//Q_DECLARE_METATYPE(EHandleProcessDetailType)

//
//
////----------------------------struct-------------------------------------
////----------------------------struct-------------------------------------
//
//typedef struct HttpCommBody
//{
//	QString strUrl;
//	bool bAppendix;
//	bool bSerialBody;
//	QMap<EURLType, QString> urlData;
//	QMap<QString, QString> heartInfo;
//	QMap<QString, QString> bodyInfo;
//	QString strBodyInfo;
//
//
//	HttpCommBody();
//	//HttpCommBody& operator = (const HttpCommBody& other);
//	void Clear();
//
//}SHttpCommBody;
//Q_DECLARE_METATYPE(SHttpCommBody)
//
//
//typedef struct SerConnParam
//{
//	QString ip;
//	QString port;
//	QString userName;
//	QString pwd;
//	bool bHttps;
//
//	SerConnParam();
//	//SerConnParam& operator = (const SerConnParam& other);
//
//	bool IsEmpty();
//	void Clear();
//
//}SSerConnParam;
//Q_DECLARE_METATYPE(SSerConnParam)
//
//
//typedef struct UserInfoParam
//{
//	long long userId;
//	std::string userStaffName;
//	long long userPhoneNum;
//	std::string usereEmail;
//	int userDepartment;
//	int userCity;
//	int userStatus;
//
//	UserInfoParam();
//	//UserInfoParam& operator = (const UserInfoParam& other);
//
//	bool IsEmpty();
//	void Clear();
//
//	// 从JSON对象解析Token
//	 void FromJson(const QJsonObject& jsonObj);
//}SUserInfoParam;
//Q_DECLARE_METATYPE(SUserInfoParam)
//
//typedef struct OSSTokenParam
//{
//	std::string ossId;
//	std::string ossSerct;
//	std::string ossToken;
//	std::string ossBucket;
//	std::string ossEndPoint;
//	std::string ossRegin;
//	std::string ossExpireTime;
//
//	OSSTokenParam();
//	//OSSTokenParam& operator = (const OSSTokenParam& other);
//
//	bool IsEmpty();
//	void Clear();
//	// 解析oss_token数据
//	void FromJson(const QJsonObject& jsonObj);
//	
//}SOSSTParam;
//Q_DECLARE_METATYPE(SOSSTParam)
//
//typedef struct SerOrderInfoParam
//{
//	std::string sopId;
//	int sopType;
//	int sopProId;
//	std::string sopSerId;
//	int64_t sopStoreId;
//	int64_t sopSkuId;
//	std::string sopSerialNum;
//	std::string sopName;
//	int sopStatus;
//	time_t sopCreateTime;
//	time_t sopOrderTime;
//	int64_t sopCostTtime;
//	std::string sopRemarks;
//	int sopSerStep;
//
//	SerOrderInfoParam();
//
//	bool IsEmpty();
//	void Clear();
//	void FromJson(const QJsonObject& json);
//
//}SSerOrderInfoParam;
//Q_DECLARE_METATYPE(SSerOrderInfoParam)
//
//typedef struct SerProcessParam
//{
//	std::string sppSerId;
//	int sppProgressNum;
//	std::vector<std::pair<int, std::string>> sppFileList;  // <finger_id, model_path>
//	// sppType = 1-> 上传扫描文件
//	// sppType = 2 -> 更新服务进程
//	int sppType;
//	
//	SerProcessParam();
//	void FromJson(const QJsonArray& json);
//
//	std::string CreateJsonReq();
//
//}SSerProcessParam;
//Q_DECLARE_METATYPE(SSerProcessParam)
//
//
//typedef struct ErrInfo
//{
//	int err_code;
//	std::string err_msg;
//	bool bValid;
//
//	ErrInfo();
//	void ParseFormatMsg(const std::string& msg);
//}SErrInfo;
//Q_DECLARE_METATYPE(SErrInfo)
//
//
//typedef struct BaseSerRes
//{
//	int status_code;
//	std::string status_msg;
//	ErrInfo err;
//
//	BaseSerRes(int code = -1, const std::string& msg="");
//	
//	virtual ~BaseSerRes() = default;
//
//	virtual void FromJosn(const QJsonObject& json);
//
//	virtual bool IsSuccess() const;
//
//	virtual std::string GetMsg() const;
//
//	ErrInfo GetErr() const;
//
//	static std::unique_ptr<BaseSerRes> CreateResponse(const QByteArray& jsonData);
//
//}SBaseSerResp;
//Q_DECLARE_METATYPE(SBaseSerResp)
//
//
//typedef struct OssTokenRes : public SBaseSerResp
//{
//	OSSTokenParam ossParam;
//
//	void FromJosn(const QJsonObject& json) override;
//
//	std::string GetMsg() const override
//	{
//		return std::string("err_msg_");
//		//return std::string("err_msg_%s_%s", ossParam.ossId, ossParam.ossEndPoint);
//	}
//	
//}SOssTokenResp;
//Q_DECLARE_METATYPE(SOssTokenResp)
//
//
//typedef struct UserRes : public SBaseSerResp
//{
//	std::string token;
//	UserInfoParam userParam;
//
//	void FromJosn(const QJsonObject& json) override;
//
//	std::string GetMsg() const override
//	{
//		return std::string("err_msg_");
//		//return std::string("err_msg_%s_%s", ossParam.ossId, ossParam.ossEndPoint);
//	}
//
//}SUserResp;
//Q_DECLARE_METATYPE(SUserResp)
//
//typedef struct ErrResp : public SBaseSerResp
//{
//	ErrResp(int code = 0, const std::string& msg = "");
//
//	void FromJosn(const QJsonObject& json) override;
//
//}SErrResp;
//Q_DECLARE_METATYPE(SErrResp)
//
//typedef struct SerOrderRes : public SBaseSerResp
//{
//	SerOrderInfoParam serOrderParam;
//
//	void FromJosn(const QJsonObject& json) override;
//
//}SSerOrderResp;
//Q_DECLARE_METATYPE(SSerOrderResp)
//
//
//
//
//
//typedef struct AlgDisposeRes : public SBaseSerResp
//{
//
//	SSerProcessParam serData;
//	//std::vector<std::pair<int, std::string>> plan_list;  // <finger_id, cnc_file_path>
//
//	void FromJosn(const QJsonObject& json) override;
//
//}SAlgDisposeResp;
//Q_DECLARE_METATYPE(SAlgDisposeResp)
//
//
//
//
////class ModelReq : public SBaseSerResp
////{
////public:
////	SerDataBase serData;
////	std::string service_id;
////	std::vector<std::pair<int, std::string>> model_list;  // <finger_id, model_path>
////
////	// 从JSON解析
////	void FromJosn(const QJsonObject& json) override;
////
////	// 生成JSON（用于创建申请报文）
////	QJsonObject ToJson() const;
////};
////
////class StatusChangeReq : public SBaseSerResp
////{
////public:
////	std::string service_id;
////	int progress;
////
////	// 从JSON解析
////	void FromJosn(const QJsonObject& json) override;
////};
//
//
////----------------------------data-------------------------------------
////----------------------------data-------------------------------------
////constexpr int g_reconnectDeviceTime = 10000;
////constexpr int g_reqAckOffsetVal = 6;
////const char *const g_paramHeader = "filePath";
////const char *const g_fingerOuputName = "path_0.asc";
//extern std::map<EURLType, std::string> g_eURL2Str;
