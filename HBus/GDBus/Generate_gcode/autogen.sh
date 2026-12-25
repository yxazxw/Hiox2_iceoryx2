#!/bin/bash
#
# 重新生成所有 HSAEGDBus 代码：
#   1. 清掉旧生成文件
#   2. 扫描当前目录 xml，重新生成
# ----------------------------------------------------------

set -euo pipefail

# 1. 清理旧生成文件
echo ">> 清理旧的 HSAEGDBus-generated* 文件..."
rm -f HSAEGDBus-generated*.c HSAEGDBus-generated*.h

# 2. 扫描 xml
XML_LIST=(org.gtk.HSAEGDBus.xml org.gtk.HSAEGDBus.*.xml)
mapfile -t EXIST_XML < <(ls ${XML_LIST[@]} 2>/dev/null)

if [ ${#EXIST_XML[@]} -eq 0 ]; then
    echo "!! 当前目录未找到任何 org.gtk.HSAEGDBus*.xml，无需生成"
    exit 0
fi

# 3. 逐个生成
for xml in "${EXIST_XML[@]}"; do
    # 去掉后缀
    base=${xml%.xml}
    # 提取后缀部分（如 autocore / intercore / ...）
    suffix=${base#org.gtk.HSAEGDBus.}

    if [ "$suffix" = "org.gtk.HSAEGDBus" ]; then
        # 对应最基础的 org.gtk.HSAEGDBus.xml
        prefix="HSAEGDBus-generated"
    else
        prefix="HSAEGDBus-generated-$suffix"
    fi

    echo ">> 生成 $prefix.c/h  <--  $xml"
    gdbus-codegen --generate-c-code="$prefix" "$xml"
done

echo ">> 全部生成完成"

