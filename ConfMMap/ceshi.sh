#!/bin/bash

./build/testConfMMap 0x122 255 255 255 255 255 255 255 255 255 255 255 

./build/testConfMMap 0x122

./build/testConfMMap 290 0 7

./build/testConfMMap writeActiveinfo

./build/testConfMMap readActiveinfo

./build/testConfMMap HighBeamSwitch 4