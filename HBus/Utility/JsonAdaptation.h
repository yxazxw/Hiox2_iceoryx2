#ifndef JSONADAPTATION_H
#define JSONADAPTATION_H
#include <string>
#include <pthread.h>
#include <map>
#include <iostream>
#include <string>
#include "cJSON.h"
#include "Utility.h"

using namespace std;

enum dbus_type
{
  DBUS_METHOD = 0,
  DBUS_SIGNAL = 1
};

class JsonAdaptation
{
protected:
  JsonAdaptation();
  ~JsonAdaptation();

public:
  static pthread_mutex_t mutex;
  static JsonAdaptation *instance();
  int parseJsonFromOut(const char *jsonStr);
  void parseObject2Json(const char *messageName, dbus_type type, map<string, string> params, char* &jsonRet);
  void parseJson2Object(const char *jsonStr,dbus_type type,map<string,map<string,string>> &mapObject);
  void parseObject2CommonJson(const char *sigName,map<string,string> params,char* &jsonRet);
};
#endif