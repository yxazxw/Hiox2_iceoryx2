#!/bin/bash

set -e
dbcFileName="FAW_E541_CGW_CGW_CANFDDBC_V4.4.dbc"
ldfFileName="FAW_E541_CGW&RLS&SSM&ORM_LDF_Network_LDF_V2.6.ldf"  #LIN2
ldfLIN3FileName="FAW_E541_CGW&EXV&ECV&EWP1&PTC&MC&LS_LDF_NetWork_LDF_V1.4-REEV.ldf"  #LIN3

pushWord="新增BCM信号的存储"

dbcFile="/home/work/ext/yiqi/can-dbcparser/can-dbcparser-masterv7.0/$dbcFileName"
confCppFileName="/home/work/ext/yiqi/confMMap/src/ConfMMapClass.cpp"
confHeadFileName="/home/work/ext/yiqi/confMMap/src/ConfMMapClass.h"
testconfFile="/home/work/ext/yiqi/confMMap/testConfMMap.cpp"
testotaFile="/home/work/ext/yiqi/confMMap/testOTAGetCanInfo.cpp"
canlinInfoTupleFile="/home/work/ext/yiqi/confMMap/src/CANLINInfoTuple.h"

ldfFile="/home/work/ext/yiqi/can-dbcparser/can-dbcparser-masterv7.0/$ldfFileName"
ldfLIN3File="/home/work/ext/yiqi/can-dbcparser/can-dbcparser-masterv7.0/$ldfLIN3FileName"


if [ "$1" != "y" ];then
echo "input != y"
  exit 1
fi

echo "input == y"

#a_env
remote_git_ops() {
sshcmd="ssh juxingkai@192.168.20.127"
sourcecodePath=/workspace/juxingkai/Project/S32G/Project/ConfMMap
remoteConfmmap=juxingkai@192.168.20.127:$sourcecodePath

    $sshcmd "rm -rf $sourcecodePath/doc/*"
    scp -r /home/work/ext/yiqi/a_env/ConfMMap/src/ConfMMapClass.h $remoteConfmmap/src/ConfMMapClass.h
    scp -r /home/work/ext/yiqi/a_env/ConfMMap/src/ConfMMapClass.cpp $remoteConfmmap/src/ConfMMapClass.cpp

    scp /home/work/ext/yiqi/a_env/ConfMMap/src/CANLINInfoTuple.h $remoteConfmmap/src/CANLINInfoTuple.h
    scp /home/work/ext/yiqi/a_env/ConfMMap/testConfMMap.cpp $remoteConfmmap/testConfMMap.cpp
    scp /home/work/ext/yiqi/a_env/ConfMMap/testOTAGetCanInfo.cpp $remoteConfmmap/testOTAGetCanInfo.cpp
    scp /home/work/ext/yiqi/a_env/ConfMMap/doc/* $remoteConfmmap/doc/
    

ssh juxingkai@192.168.20.127 "cd $sourcecodePath && \
    git pull && \
    git add src/ConfMMapClass.h src/ConfMMapClass.cpp src/CANLINInfoTuple.h doc/ testOTAGetCanInfo.cpp testConfMMap.cpp  && \
    git commit -m '[Feat][confmmap] $pushWord' && \
    git push origin HEAD:refs/for/E541 && \
    sudo ./bian2.sh a "
}

if true 
then
    remote_git_ops
fi