#!/bin/bash
# Launch HBus AutoGen Tool from HBus root directory
#
# This script provides a unified entry point for running the HBus AutoGen Tool.
# It will use the packaged executable if available, otherwise fall back to script mode.
#
# Usage: ./run_autogen_tool.sh [options]
#
# Options:
#   --project-root PATH    Specify HBus project root directory
#   --gdbus-dir PATH       Specify GDBus Generate_gcode directory
#   --help                 Show help message

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Show help if requested
if [[ "$1" == "--help" ]] || [[ "$1" == "-h" ]]; then
    echo "HBus AutoGen Tool - Manage D-Bus service nodes"
    echo ""
    echo "Usage: ./run_autogen_tool.sh [options]"
    echo ""
    echo "Options:"
    echo "  --project-root PATH    HBus project root directory"
    echo "  --gdbus-dir PATH       GDBus Generate_gcode directory"
    echo "  --help, -h             Show this help message"
    echo ""
    exit 0
fi

# 如果可执行文件存在，直接运行
if [ -f "$SCRIPT_DIR/hbus_autogen" ]; then
    exec "$SCRIPT_DIR/hbus_autogen" "$@"
# 否则尝试脚本模式
elif [ -d "$SCRIPT_DIR/HBus_autoGen_tool" ]; then
    exec python3 "$SCRIPT_DIR/HBus_autoGen_tool/src/main.py" --project-root="$SCRIPT_DIR" "$@"
else
    echo "Error: HBus AutoGen Tool not found"
    echo ""
    echo "Please either:"
    echo "  1. Build the executable: cd HBus_autoGen_tool && ./build_package.sh"
    echo "  2. Ensure HBus_autoGen_tool directory exists"
    exit 1
fi
