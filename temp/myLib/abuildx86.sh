#!/bin/bash
#unset LD_PRELOAD
rm -r 0buildx86
mkdir 0buildx86
cd 0buildx86

/usr/bin/cmake .. -DCMAKE_CXX_STANDARD=17 -DCMAKE_CXX_STANDARD_REQUIRED=ON -DCPU_TYPE=x86
# cmake ..
# make VERBOSE=1 | grep "include"
make -j$(nproc)
#make install
# md5sum testIceoryxClient && cp testIceoryxClient ~/share-to-pc/3vx-2026-3-20/iceoryx2/ && md5sum ~/share-to-pc/3vx-2026-3-20/iceoryx2/testIceoryxClient
# md5sum testIceoryxServer && cp testIceoryxServer ~/share-to-pc/3vx-2026-3-20/iceoryx2/ && md5sum ~/share-to-pc/3vx-2026-3-20/iceoryx2/testIceoryxServer





