#!/bin/bash

#!/bin/bash
YELLOW="\033[33m"
NC="\033[0m"

echo -e ${YELLOW}
echo "      _________________"
echo "     /                  \\"
echo "    /   ------ ... ------  \\"
echo "    |                      |"

echo "    |  如果你需要编译 nad 程序，请运行："
echo "    |    ./bian.sh n"
echo "    |  然后在 bian.sh 文件中修改 QL_TOOLCHAIN_DIR 为你的环境路径"

echo "    |  如果你需要编译 A 核程序，请运行："
echo "    |    ./bian.sh a"
echo "    |  然后在 bian.sh 文件中修改 A_ENV_SOURCE_PATH 为你的环境路径"

echo "    |  如果你需要编译 Ubuntu 程序，请运行："
echo "    |    ./bian.sh"

echo "    |  你已经成功修改了吗？修改后请在 bian.sh 文件中将 read 那一行注释掉，或者直接按回车。"

echo "    \\___________________/"
echo -e ${NC}
#read user_input

#~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
# 设置变量 QL_TOOLCHAIN_DIR 的值
QL_TOOLCHAIN_DIR="/home/work/ext/opt/ql_crosstools/ql-ag35-1806e-gcc-8.4.0-glibc-v1-toolchain"
#~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
#~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
# 设置变量 A_ENV_SOURCE_PATH 的值
A_ENV_SOURCE_PATH="/home/yx/SDK/E541/environment-setup-cortexa53-crypto-fsl-linux"
# 设置 A核 头文件、库文件安装路径  示例是**/usr/include **/usr/lib
A_ENV_INSTALL_PATH="/home/yx/SDK/E541/sysroots/cortexa53-crypto-fsl-linux"
#~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~


# 设置变量 S_STAGING_DIR 的值--SDK没有
S_STAGING_DIR="/home/work/ext/opt/ql_crosstools/ql-ol-extsdkag35cetdar01a05m4g_ocpu/ql-sysroots/staging_dir"

set -e

if [ "$1" == "n" ];then
  #NAD核
  export STAGING_DIR=$S_STAGING_DIR
elif [ "$1" == "a" ];then
  #A核
  source $A_ENV_SOURCE_PATH
  export LD_PRELOAD=""
else
  echo "by ubuntu env"
fi
#检验目录是否存在
if [ -d "./build" ]; then
  echo "./build exists"
else
  echo "./build does not exist"
  mkdir "./build"
fi

#清理垃圾
rm ./build/* -rf

#开始编译
cd build


if [ "$1" == "n" ];then
  #NAD核
  echo "QL_TOOLCHAIN_DIR:$QL_TOOLCHAIN_DIR"
  echo "STAGING_DIR:$STAGING_DIR"
  cmake -D USE_CONFMMAP_LIB=ON -D A_ENV=OFF -D LOCAL=ON -D QL_TOOLCHAIN_DIR=$QL_TOOLCHAIN_DIR ..

elif [ "$1" == "a" ];then
  #A核
  echo "A_ENV_SOURCE_PATH:$A_ENV_SOURCE_PATH"
  cmake -D USE_CONFMMAP_LIB=ON -D A_ENV=ON -D LOCAL=ON  -D A_ENV_INSTALL_PATH=$A_ENV_INSTALL_PATH ..

else
  cmake -D USE_CONFMMAP_LIB=ON -D A_ENV=OFF -D LOCAL=ON -D U_ENV=ON ..
fi

# LOCAL 区分是 ubuntu 环境 还是 集成环境
# U_ENV A_ENV NAD_ENV 区分运行环境：ubuntu  A核 Nad核

make -j8

#./bian.sh ; cd build; make install;cd ..; ./bian.sh a; cd build; make install;cd ..; ./bian.sh n; cd build; make install;cd ..;

if [ "$1" == "n" ];then
  echo -e  "${YELLOW}-- 是否需要安装库文件以及头文件到 $QL_TOOLCHAIN_DIR 路径中(y/n)${NC}" 
elif [ "$1" == "a" ];then
  echo -e  "${YELLOW}-- 是否需要安装库文件以及头文件到 $A_ENV_INSTALL_PATH 路径中(y/n)${NC}" 
else
  echo -e  "${YELLOW}-- 是否需要安装库文件以及头文件到 $PWD/lib 路径中(y/n)${NC}"
fi

read user_input
if echo "$user_input" | grep -q '[yY]'; then
  make install
fi
