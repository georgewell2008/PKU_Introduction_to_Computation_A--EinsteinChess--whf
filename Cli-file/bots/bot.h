#pragma once
#include "bot3_stanard.h"

// 保持 main.cpp / botzone.cpp 原来的调用方式不变。
inline Move botmove(std::vector<int> candidate, const int board[size][size], bool color)
{
	return botmove3_stanard(candidate, board, color);
}
