#ifndef JSONADAPTATION
#define JSONADAPTATION
#include "JsonAdaptation.h"
#include <thread>
#include <string.h>
#include <fstream>
using namespace std;
pthread_mutex_t JsonAdaptation::mutex;

JsonAdaptation::JsonAdaptation()
{
    pthread_mutex_init(&mutex, NULL);
}

JsonAdaptation::~JsonAdaptation()
{
}

JsonAdaptation *JsonAdaptation::instance()
{
    pthread_mutex_lock(&mutex);
    static JsonAdaptation object;
    pthread_mutex_unlock(&mutex);
    return &object;
}

// Description: 解析client json字符串
int JsonAdaptation::parseJsonFromOut(const char *jsonStr)
{
    HS_LOG_INFO("JsonAdaptation::parseJsonFromOut");
    int result = 0;
    const char *str = jsonStr;
    cJSON *root, *item, *object;

    root = cJSON_Parse(str);
    item = cJSON_GetObjectItem(root, "MethodName");
    if (NULL == root || NULL == item)
        return 0;
    cJSON *params = cJSON_GetObjectItem(root, "args");

    // parse json format

    if (root != NULL) {
        cJSON_Delete(root);
    }
    return result;
}

/**
 * @brief 对象转json
 * @param messageName      Method/Signal的方法/信号名字
 * @param type             Method/Signal
 * @param params           Object
 * @param jsonRet          转换后的json串
 */
void JsonAdaptation::parseObject2Json(const char *messageName, dbus_type type, map<string, string> params, char *&jsonRet)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *item = cJSON_CreateObject();
    //接口名称
    if (DBUS_METHOD == type)
    {
        cJSON_AddItemToObject(root, "MethodName", cJSON_CreateString(messageName));
    }
    else
    {
        cJSON_AddItemToObject(root, "SignalName", cJSON_CreateString(messageName));
    }

    cJSON_AddItemToObject(root, "args", item); //root节点下添加item节点                            //root节点下添加item节点
    //先前遍历元素
    map<string, string>::iterator it;
    for (it = params.begin(); it != params.end(); it++)
    {
        //接口参数
        cJSON_AddItemToObject(item, (*it).first.c_str(), cJSON_CreateString((*it).second.c_str()));
    }
    //json result
    jsonRet = cJSON_PrintUnformatted(root);

    if (root != NULL)
    {
        cJSON_Delete(root);
    }
    return;
}


/**
 * @briefjson 转Object
 * @param jsonStr          json字符串
 * @param mapObject        Object
 */
void JsonAdaptation::parseJson2Object(const char *jsonStr,dbus_type type,map<string,map<string,string>> &mapObject)
{

    const char* str = jsonStr;
    cJSON * root = NULL;
    cJSON * item = NULL;
    root = cJSON_Parse(str);

    if(DBUS_METHOD == type)
    {
        item = cJSON_GetObjectItem(root, "MethodName");
    }
    else
    {
        item = cJSON_GetObjectItem(root, "SignalName");
    }
    if(NULL == root || NULL == item)
        return;

    string messageName = item->valuestring;
    map<string,string> mapArgs;
    cJSON * cjsonParentNode = cJSON_GetObjectItem(root,"args");
    if(cjsonParentNode != NULL)
    {
        cJSON * cjsonChild = cjsonParentNode->child;
        while (cjsonChild)
        {
            mapArgs.insert(pair<string,string>(cjsonChild->string,cjsonChild->valuestring));
            cjsonChild = cjsonChild->next;
        }
        cjsonChild = NULL;
    }

    mapObject.insert(pair<string,map<string,string>>(messageName,mapArgs));
    if(root!=NULL)
    {
        cJSON_Delete(root);
    }
}

/**
 * @brief 为了将多个其他进程不走json统一接口的消息，内部再次加工为统一接口，避免有多个信号 需要注册多次的场景!!!
 * @param sigName      信号名
 * @param params       参数列表
 * @param jsonRet      转换后的json串
 */
void  JsonAdaptation::parseObject2CommonJson(const char *sigName, map<string, string> params,char* &jsonRet)
{
    cJSON * root =  cJSON_CreateObject();
    cJSON * item =  cJSON_CreateObject();
    //接口名称
    cJSON_AddItemToObject(root, "SignalName", cJSON_CreateString(sigName));
    cJSON_AddItemToObject(root, "args", item);//root节点下添加item节点
    //先前遍历元素
    map<string,string> :: iterator it ;
    for(it = params.begin() ; it != params.end() ; it ++)
    {
        //接口参数
        cJSON_AddItemToObject(item, (*it).first.c_str(), cJSON_CreateString((*it).second.c_str()));
    }
    //json result
    jsonRet=cJSON_PrintUnformatted(root);
    //common::get_instance()->logManager->logInfo("tboxSignal,  funName is %s value is \n %s",funName,jsonResult);
    if(root!=NULL)
    {
        cJSON_Delete(root);
    }
    return;
}

#endif
