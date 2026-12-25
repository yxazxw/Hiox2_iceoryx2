#!/bin/bash
#unset LD_PRELOAD
rm -r 0buildArm
mkdir 0buildArm
cd 0buildArm
source /home/work/work/sdk/2gn_sdk_2024_3/minimal-rootfs/2.5.3/environment-setup-aarch64-sdrv-linux
/usr/bin/cmake .. -DSYSROOT_DIR=/home/work/work/sdk/2gn_sdk_2024_3/minimal-rootfs/2.5.3/sysroots/aarch64-sdrv-linux -DCPU_TYPE=arm
# cmake ..
# make VERBOSE=1 | grep "include"
make -j$(nproc)
#make install
md5sum testIceoryx && cp testIceoryx ~/share-to-pc/3vx-2026-3-20/iceoryx2/ && md5sum ~/share-to-pc/3vx-2026-3-20/iceoryx2/testIceoryx





