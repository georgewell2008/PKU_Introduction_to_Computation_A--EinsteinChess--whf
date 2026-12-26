#!/bin/sh
cd "$(dirname "$0")" || exit 1
if [ ! -x ./einstein ]; then
    echo "未找到游戏程序，正在编译……"
    if ! make -j4; then
        echo "编译失败，请查看上方错误。按回车退出。"
        read -r reply
        exit 1
    fi
fi
exec ./einstein
