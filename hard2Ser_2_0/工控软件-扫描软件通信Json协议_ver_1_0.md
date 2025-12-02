### 工控软件-相机软件Json通信协议

#### 背景
	工控软件与相机扫描软件通过TCP进行网络通信，其中监听端口为6001。通过json报文数据完成心跳、设备状态更新、任务分发等功能。
	在请求报文中,result、data字段可为空。
	在回复报文中，针对相关字段进行填充回复，result字段中的status为0时，为正常接收数据，1时则任务执行错误，需根据msg信息进行判断。

#### Json报文

##### 设备
	设备模块中，通过设备状态同步报文，对工控软件中绑定设备进行状态，从而达到设备状态同步功能，设备状态报文每15秒进行发送一次，如果发送异常情况则立即推送设备报文至工控软件。设备状态报文可相当于心跳报文。
	
###### 设备状态同步
	通过该报文，完成设备状态同步信息;
```json
//request:
{
	"msg_type": "device_status",
	"device": {
		"dev_status": "online/offline/destory",
		"dev_id": "100001",
		"dev_type": "scan"
	},
	"data":[],
	"result": { }
}

//response:
{
	"msg_type": "device_status",
	"device": {
		"dev_status": "online/offline/destory",
		"dev_id": "100001",
		"dev_type": "scan"
	},
	"result":{
        "status": "0",
        "msg": "success"
		}
}
```


##### 任务模块
	任务模块中，可具体分为任务开始、任务结束、任务异常终止等报文数据。工控软件从服务端获取任务开始信号后，将任务开始信息推送至相机软件，开始进行扫描操作。完成扫描后，相机软件通过任务结束报文将扫描信息发送至工控软件。如果相机在任务执行中发送异常错误，则将设备置为故障态，并返回当前任务状态。
	
###### 任务开始
	工控软件接收服务端下发信息，推送数据至相机软件，执行相关操作。
	
```json
//request:
{
	"msg_type": "task_start",
	"device": {
		"dev_status": "online",
		"dev_id": "100001",
		"dev_type": "scan"
	},
	"data":[],
	"result":{}
}

//response:
{
	"msg_type": "task_start",
	"device": {
		"dev_status": "online/offline/destory",
		"dev_id": "100001",
		"dev_type": "scan"
	},
	"data":[],
	"result":{
        "status": "0",
        "msg": "success"
    }
}

```
###### 任务结束
	相机软件完成扫描任务，将扫描指甲id、扫描指甲数据绝对路径、扫描数据类型推送数据至工控软件，完成该任务执行。

```json
//request:
{
	"msg_type": "task_finish",
	"device": {
		"dev_status": "online",
		"dev_id": "100001",
		"dev_type": "scan"
	},
	"data":[
        {
            "data_id": 101,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 102,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 103,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 103,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 104,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 105,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 201,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 202,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 203,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 204,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        },
        {
            "data_id": 205,
            "data_path": "D:\exscanproject\Project2_frameMarker.obj",
			"data_format":"obj"
        }],
	"result":{}
}


//response
{
	"msg_type": "task_finish",
	"device": {
		"dev_status": "online",
		"dev_id": "100001",
		"dev_type": "scan"
	},
	"data":[],
	"result":{
        "status": "0",
        "msg": "success"
    }
}


```

###### 任务异常

```json
//request
{
	"msg_type": "task_error",
	"device": {
		"dev_status": "online",
		"dev_id": "100001",
		"dev_type": "scan"
	},
	"data":[],
	"result":{
        "status": "1",
        "msg": "error_info"
    }
}

//response
{
	"msg_type": "task_error",
	"device": {
		"dev_status": "online",
		"dev_id": "100001",
		"dev_type": "scan"
	},
	"data":[],
	"result":{
        "status": "0",
        "msg": "success"
    }
}

```
