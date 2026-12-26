#pragma once
#include "bot1_random.h"
#include "bot4_advanced.h"

enum class BotLevel { Random, Bot3, Bot5 };

inline const char *botName(BotLevel level)
{
	if (level == BotLevel::Random)
		return "Bot1 Random";
	if (level == BotLevel::Bot5)
		return "Bot4 Advanced";
	return "Bot3 Standard";
}

inline Move botmove(BotLevel level, const std::vector<int> &candidate, const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	if (level == BotLevel::Random)
		return botmove1_random(candidate, board, color);
	// 原 Bot5 的五层搜索和残局求解已合并到 botmove4_advanced。
	if (level == BotLevel::Bot5)
		return botmove4_advanced(candidate, board, color);
	return botmove3_stanard(candidate, board, color);
}
